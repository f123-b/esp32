#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "app_state.h"

#define APP_OTA_VERSION_MAX 32
#define APP_OTA_SHA256_HEX_LEN 64

typedef enum {
    APP_CMD_NONE = 0,
    APP_CMD_SET_LED,
    APP_CMD_SET_POWER,
    APP_CMD_OTA
} app_command_type_t;

typedef struct {
    uint32_t id;
    app_command_type_t type;
    union {
        struct {
            uint8_t r, g, b, brightness;
        } led;
        struct {
            bool on;
        } power;
        struct {
            char url[256];
            char version[APP_OTA_VERSION_MAX];
            char sha256[APP_OTA_SHA256_HEX_LEN + 1];
            uint32_t size;
        } ota;
    } data;
} app_command_t;

esp_err_t protocol_parse_command(const char *json, size_t len, app_command_t *out);
esp_err_t protocol_make_ack(char *buf, size_t size, uint32_t id, const char *status, const char *detail);
esp_err_t protocol_make_state(char *buf, size_t size, const app_state_snapshot_t *s);
esp_err_t protocol_make_telemetry(char *buf, size_t size, const app_state_snapshot_t *s, int64_t now_us);
esp_err_t protocol_make_ota_status(char *buf, size_t size, uint32_t id,
                                   const char *status, const char *detail,
                                   int progress, const char *version);
