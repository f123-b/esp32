#include "ota_service.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "mbedtls/sha256.h"
#include "nvs.h"

#define OTA_NVS_NS "ota_state"

typedef struct {
    ota_request_params_t params;
    uint32_t command_id;
} ota_request_t;

typedef struct {
    uint32_t command_id;
    char version[APP_OTA_VERSION_MAX];
} ota_pending_t;

static const char *TAG = "ota";
static QueueHandle_t s_queue;
static ota_status_callback_t s_status_cb;
static bool s_pending_verify;

static esp_err_t emit_status(uint32_t id, const char *status, const char *detail,
                             int progress, const char *version)
{
    if (!s_status_cb) return ESP_ERR_INVALID_STATE;
    return s_status_cb(id, status, detail, progress, version);
}

static bool parse_semver(const char *s, uint32_t out[3])
{
    if (!s || !*s || !out) return false;
    unsigned long a, b, c;
    char tail;
    if (sscanf(s, "%lu.%lu.%lu%c", &a, &b, &c, &tail) != 3) return false;
    if (a > UINT32_MAX || b > UINT32_MAX || c > UINT32_MAX) return false;
    out[0] = (uint32_t)a;
    out[1] = (uint32_t)b;
    out[2] = (uint32_t)c;
    return true;
}

static int semver_compare(const char *a, const char *b)
{
    uint32_t av[3], bv[3];
    if (!parse_semver(a, av) || !parse_semver(b, bv)) return 0;
    for (int i = 0; i < 3; ++i) {
        if (av[i] > bv[i]) return 1;
        if (av[i] < bv[i]) return -1;
    }
    return 0;
}

static bool sha256_hex_to_bytes(const char *hex, uint8_t out[32])
{
    if (!hex || strlen(hex) != APP_OTA_SHA256_HEX_LEN || !out) return false;
    for (size_t i = 0; i < 32; ++i) {
        int hi = hex[i * 2];
        int lo = hex[i * 2 + 1];
        if (!isxdigit(hi) || !isxdigit(lo)) return false;
        hi = isdigit(hi) ? hi - '0' : (tolower(hi) - 'a' + 10);
        lo = isdigit(lo) ? lo - '0' : (tolower(lo) - 'a' + 10);
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}

static esp_err_t sha256_partition_prefix(const esp_partition_t *partition,
                                         size_t image_size,
                                         uint8_t digest[32])
{
    if (!partition || !digest || image_size == 0 || image_size > partition->size) {
        return ESP_ERR_INVALID_ARG;
    }

    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    if (mbedtls_sha256_starts(&ctx, 0) != 0) {
        mbedtls_sha256_free(&ctx);
        return ESP_FAIL;
    }

    uint8_t buf[1024];
    size_t offset = 0;
    esp_err_t err = ESP_OK;
    while (offset < image_size) {
        size_t n = image_size - offset;
        if (n > sizeof(buf)) n = sizeof(buf);

        err = esp_partition_read(partition, offset, buf, n);
        if (err != ESP_OK) break;
        if (mbedtls_sha256_update(&ctx, buf, n) != 0) {
            err = ESP_FAIL;
            break;
        }
        offset += n;
    }

    if (err == ESP_OK && mbedtls_sha256_finish(&ctx, digest) != 0) {
        err = ESP_FAIL;
    }
    mbedtls_sha256_free(&ctx);
    return err;
}

static esp_err_t save_pending(const ota_request_t *req)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(OTA_NVS_NS, NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;

    err = nvs_set_u32(nvs, "pend_id", req->command_id);
    if (err == ESP_OK) err = nvs_set_str(nvs, "pend_ver", req->params.version);
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
    return err;
}

static bool load_pending(ota_pending_t *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));

    nvs_handle_t nvs;
    if (nvs_open(OTA_NVS_NS, NVS_READONLY, &nvs) != ESP_OK) return false;

    size_t len = sizeof(out->version);
    esp_err_t a = nvs_get_u32(nvs, "pend_id", &out->command_id);
    esp_err_t b = nvs_get_str(nvs, "pend_ver", out->version, &len);
    nvs_close(nvs);
    return a == ESP_OK && b == ESP_OK && out->version[0];
}

static esp_err_t clear_pending(void)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(OTA_NVS_NS, NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;
    (void)nvs_erase_key(nvs, "pend_id");
    (void)nvs_erase_key(nvs, "pend_ver");
    err = nvs_commit(nvs);
    nvs_close(nvs);
    return err;
}

static esp_err_t save_result(uint32_t id, const char *status, const char *detail,
                             const char *version, int progress)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(OTA_NVS_NS, NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;

    err = nvs_set_u32(nvs, "res_id", id);
    if (err == ESP_OK) err = nvs_set_str(nvs, "res_stat", status ? status : "");
    if (err == ESP_OK) err = nvs_set_str(nvs, "res_det", detail ? detail : "");
    if (err == ESP_OK) err = nvs_set_str(nvs, "res_ver", version ? version : "");
    if (err == ESP_OK) err = nvs_set_i32(nvs, "res_prog", progress);
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
    return err;
}

bool ota_service_get_boot_result(ota_boot_result_t *out)
{
    if (!out) return false;
    memset(out, 0, sizeof(*out));

    nvs_handle_t nvs;
    if (nvs_open(OTA_NVS_NS, NVS_READONLY, &nvs) != ESP_OK) return false;

    size_t status_len = sizeof(out->status);
    size_t detail_len = sizeof(out->detail);
    size_t version_len = sizeof(out->version);
    int32_t progress = -1;

    esp_err_t a = nvs_get_u32(nvs, "res_id", &out->command_id);
    esp_err_t b = nvs_get_str(nvs, "res_stat", out->status, &status_len);
    esp_err_t c = nvs_get_str(nvs, "res_det", out->detail, &detail_len);
    esp_err_t d = nvs_get_str(nvs, "res_ver", out->version, &version_len);
    esp_err_t e = nvs_get_i32(nvs, "res_prog", &progress);
    nvs_close(nvs);

    if (a != ESP_OK || b != ESP_OK || c != ESP_OK || d != ESP_OK) return false;
    out->progress = e == ESP_OK ? (int)progress : -1;
    out->available = true;
    return true;
}

esp_err_t ota_service_clear_boot_result(void)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(OTA_NVS_NS, NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;

    (void)nvs_erase_key(nvs, "res_id");
    (void)nvs_erase_key(nvs, "res_stat");
    (void)nvs_erase_key(nvs, "res_det");
    (void)nvs_erase_key(nvs, "res_ver");
    (void)nvs_erase_key(nvs, "res_prog");
    err = nvs_commit(nvs);
    nvs_close(nvs);
    return err;
}

static void persist_final_if_offline(uint32_t id, const char *status, const char *detail,
                                     int progress, const char *version)
{
    if (emit_status(id, status, detail, progress, version) != ESP_OK) {
        (void)save_result(id, status, detail, version, progress);
    }
}

static void ota_fail(esp_https_ota_handle_t handle, uint32_t id,
                     const char *status, const char *detail, const char *version)
{
    if (handle) (void)esp_https_ota_abort(handle);
    ESP_LOGE(TAG, "OTA failed: %s (%s)", status, detail);
    persist_final_if_offline(id, status, detail, 0, version);
}

static void ota_task(void *arg)
{
    (void)arg;
    ota_request_t req;

    for (;;) {
        if (xQueueReceive(s_queue, &req, portMAX_DELAY) != pdTRUE) continue;

        const esp_partition_t *running = esp_ota_get_running_partition();
        const esp_partition_t *update = esp_ota_get_next_update_partition(NULL);
        if (!running || !update || req.params.size > update->size) {
            persist_final_if_offline(req.command_id, "error", "partition_too_small",
                                     0, req.params.version);
            continue;
        }

        (void)emit_status(req.command_id, "downloading", "connecting",
                          0, req.params.version);

        esp_http_client_config_t http_cfg = {
            .url = req.params.url,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .timeout_ms = 15000,
            .keep_alive_enable = true,
        };
        esp_https_ota_config_t ota_cfg = {
            .http_config = &http_cfg,
        };

        esp_https_ota_handle_t handle = NULL;
        esp_err_t err = esp_https_ota_begin(&ota_cfg, &handle);
        if (err != ESP_OK) {
            ota_fail(handle, req.command_id, "error", "https_begin_failed", req.params.version);
            continue;
        }

        esp_app_desc_t new_desc;
        memset(&new_desc, 0, sizeof(new_desc));
        err = esp_https_ota_get_img_desc(handle, &new_desc);
        if (err != ESP_OK) {
            ota_fail(handle, req.command_id, "error", "image_desc_failed", req.params.version);
            continue;
        }

        if (strcmp(new_desc.version, req.params.version) != 0) {
            ota_fail(handle, req.command_id, "error", "version_manifest_mismatch", req.params.version);
            continue;
        }

        const char *current_version = esp_app_get_description()->version;
        if (semver_compare(new_desc.version, current_version) <= 0) {
            ota_fail(handle, req.command_id, "error", "downgrade_or_same_version_rejected",
                     req.params.version);
            continue;
        }

        int server_size = esp_https_ota_get_image_size(handle);
        if (server_size > 0 && (uint32_t)server_size != req.params.size) {
            ota_fail(handle, req.command_id, "error", "content_length_mismatch", req.params.version);
            continue;
        }

        int last_progress = -10;
        do {
            err = esp_https_ota_perform(handle);
            int bytes = esp_https_ota_get_image_len_read(handle);
            if (bytes >= 0 && req.params.size > 0) {
                int progress = (int)(((uint64_t)bytes * 100ULL) / req.params.size);
                if (progress > 99) progress = 99;
                if (progress >= last_progress + 10) {
                    last_progress = progress;
                    (void)emit_status(req.command_id, "downloading", "writing_flash",
                                      progress, req.params.version);
                }
            }
        } while (err == ESP_ERR_HTTPS_OTA_IN_PROGRESS);

        if (err != ESP_OK || !esp_https_ota_is_complete_data_received(handle)) {
            ota_fail(handle, req.command_id, "error", "download_incomplete", req.params.version);
            continue;
        }

        int bytes_read = esp_https_ota_get_image_len_read(handle);
        if (bytes_read < 0 || (uint32_t)bytes_read != req.params.size) {
            ota_fail(handle, req.command_id, "error", "image_size_mismatch", req.params.version);
            continue;
        }

        (void)emit_status(req.command_id, "verifying", "sha256",
                          99, req.params.version);

        uint8_t expected[32];
        uint8_t actual[32];
        if (!sha256_hex_to_bytes(req.params.sha256, expected)) {
            ota_fail(handle, req.command_id, "error", "invalid_sha256", req.params.version);
            continue;
        }

        err = sha256_partition_prefix(update, req.params.size, actual);
        if (err != ESP_OK || memcmp(expected, actual, sizeof(actual)) != 0) {
            ota_fail(handle, req.command_id, "error", "sha256_mismatch", req.params.version);
            continue;
        }

        err = esp_https_ota_finish(handle);
        handle = NULL;
        if (err != ESP_OK) {
            persist_final_if_offline(req.command_id, "error", "image_validation_failed",
                                     0, req.params.version);
            continue;
        }

        err = save_pending(&req);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot persist OTA pending state: %s", esp_err_to_name(err));
            (void)esp_ota_set_boot_partition(running);
            persist_final_if_offline(req.command_id, "error", "pending_state_persist_failed",
                                     0, req.params.version);
            continue;
        }

        (void)emit_status(req.command_id, "rebooting", "image_verified",
                          100, req.params.version);
        ESP_LOGI(TAG, "OTA image %s verified; restarting", req.params.version);
        vTaskDelay(pdMS_TO_TICKS(250));
        esp_restart();
    }
}

esp_err_t ota_service_start(ota_status_callback_t status_cb)
{
    s_status_cb = status_cb;

    const esp_partition_t *running = esp_ota_get_running_partition();
    if (!running) return ESP_ERR_NOT_FOUND;

    esp_ota_img_states_t state;
    esp_err_t state_err = esp_ota_get_state_partition(running, &state);
    s_pending_verify = (state_err == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY);

    ota_pending_t pending;
    if (load_pending(&pending)) {
        const char *current_version = esp_app_get_description()->version;
        if (strcmp(current_version, pending.version) != 0) {
            ESP_LOGW(TAG, "Pending OTA %s did not remain active; rollback detected", pending.version);
            (void)save_result(pending.command_id, "rolled_back", "boot_validation_failed",
                              pending.version, 0);
            (void)clear_pending();
        } else if (!s_pending_verify) {
            (void)save_result(pending.command_id, "success", "image_already_valid",
                              pending.version, 100);
            (void)clear_pending();
        } else {
            ESP_LOGW(TAG, "Running OTA image %s is pending verification", current_version);
        }
    } else if (s_pending_verify) {
        ESP_LOGW(TAG, "Running image is pending verification without stored command metadata");
    }

    s_queue = xQueueCreate(2, sizeof(ota_request_t));
    if (!s_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(ota_task, "ota_task", 10240, NULL, 4, NULL) != pdPASS) {
        vQueueDelete(s_queue);
        s_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t ota_service_request(const ota_request_params_t *params, uint32_t command_id)
{
    if (!s_queue || !params || strncmp(params->url, "https://", 8) != 0 ||
        !params->version[0] || !params->sha256[0] || params->size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    const char *current_version = esp_app_get_description()->version;
    uint32_t tmp[3];
    if (!parse_semver(params->version, tmp) || !parse_semver(current_version, tmp)) {
        return ESP_ERR_INVALID_VERSION;
    }
    if (semver_compare(params->version, current_version) <= 0) {
        return ESP_ERR_INVALID_VERSION;
    }

    const esp_partition_t *update = esp_ota_get_next_update_partition(NULL);
    if (!update || params->size > update->size) return ESP_ERR_INVALID_SIZE;

    uint8_t expected[32];
    if (!sha256_hex_to_bytes(params->sha256, expected)) return ESP_ERR_INVALID_ARG;

    ota_request_t req = {
        .command_id = command_id,
        .params = *params,
    };

    if (xQueueSend(s_queue, &req, 0) != pdTRUE) return ESP_ERR_TIMEOUT;
    (void)emit_status(command_id, "queued", "accepted", 0, params->version);
    return ESP_OK;
}

bool ota_service_is_pending_verify(void)
{
    return s_pending_verify;
}

esp_err_t ota_service_confirm_running_image(void)
{
    if (!s_pending_verify) return ESP_OK;

    esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err != ESP_OK) return err;

    s_pending_verify = false;
    ota_pending_t pending;
    if (load_pending(&pending)) {
        (void)save_result(pending.command_id, "success", "boot_validated",
                          pending.version, 100);
        (void)clear_pending();

        if (emit_status(pending.command_id, "success", "boot_validated",
                        100, pending.version) == ESP_OK) {
            (void)ota_service_clear_boot_result();
        }
    }
    ESP_LOGI(TAG, "Running OTA image marked valid");
    return ESP_OK;
}

esp_err_t ota_service_rollback_running_image(const char *reason)
{
    if (!s_pending_verify) return ESP_ERR_INVALID_STATE;

    ota_pending_t pending;
    if (load_pending(&pending)) {
        (void)emit_status(pending.command_id, "rollback", reason ? reason : "self_test_failed",
                          0, pending.version);
    }

    ESP_LOGE(TAG, "OTA self-test failed; rolling back: %s",
             reason ? reason : "unknown");
    return esp_ota_mark_app_invalid_rollback_and_reboot();
}
