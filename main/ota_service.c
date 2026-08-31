#include "ota_service.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_crt_bundle.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"

typedef struct {
    char url[256];
    uint32_t command_id;
} ota_request_t;

static const char *TAG = "ota";
static QueueHandle_t s_queue;

static void ota_task(void *arg)
{
    (void)arg;
    ota_request_t req;
    for (;;) {
        if (xQueueReceive(s_queue, &req, portMAX_DELAY) != pdTRUE) continue;

        ESP_LOGI(TAG, "Starting OTA for command %lu", (unsigned long)req.command_id);
        esp_http_client_config_t http_cfg = {
            .url = req.url,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .timeout_ms = 15000,
            .keep_alive_enable = true,
        };
        esp_https_ota_config_t ota_cfg = {
            .http_config = &http_cfg,
        };

        esp_err_t err = esp_https_ota(&ota_cfg);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "OTA complete; restarting");
            esp_restart();
        }
        ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(err));
    }
}

esp_err_t ota_service_start(void)
{
    s_queue = xQueueCreate(2, sizeof(ota_request_t));
    if (!s_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(ota_task, "ota_task", 8192, NULL, 4, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}

esp_err_t ota_service_request(const char *https_url, uint32_t command_id)
{
    if (!s_queue || !https_url || strncmp(https_url, "https://", 8) != 0) return ESP_ERR_INVALID_ARG;
    ota_request_t req = {.command_id = command_id};
    if (strlcpy(req.url, https_url, sizeof(req.url)) >= sizeof(req.url)) return ESP_ERR_INVALID_SIZE;
    return xQueueSend(s_queue, &req, 0) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}
