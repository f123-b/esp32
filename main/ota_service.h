#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "protocol.h"

typedef struct {
    char url[256];
    char version[APP_OTA_VERSION_MAX];
    char sha256[APP_OTA_SHA256_HEX_LEN + 1];
    uint32_t size;
} ota_request_params_t;

typedef struct {
    bool available;
    uint32_t command_id;
    char status[24];
    char detail[64];
    char version[APP_OTA_VERSION_MAX];
    int progress;
} ota_boot_result_t;

typedef esp_err_t (*ota_status_callback_t)(uint32_t command_id,
                                           const char *status,
                                           const char *detail,
                                           int progress,
                                           const char *version);

esp_err_t ota_service_start(ota_status_callback_t status_cb);
esp_err_t ota_service_request(const ota_request_params_t *params, uint32_t command_id);
bool ota_service_is_pending_verify(void);
esp_err_t ota_service_confirm_running_image(void);
esp_err_t ota_service_rollback_running_image(const char *reason);
bool ota_service_get_boot_result(ota_boot_result_t *out);
esp_err_t ota_service_clear_boot_result(void);
