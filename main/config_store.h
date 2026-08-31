#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "app_config.h"

typedef struct {
    char wifi_ssid[APP_WIFI_SSID_MAX];
    char wifi_password[APP_WIFI_PASS_MAX];
    char mqtt_uri[APP_CONFIG_STR_MAX];
    char mqtt_username[APP_CONFIG_STR_MAX];
    char mqtt_password[APP_CONFIG_STR_MAX];
    char mqtt_base_topic[APP_MQTT_TOPIC_MAX];
} device_config_t;

esp_err_t config_store_init(void);
esp_err_t config_store_load(device_config_t *out);
esp_err_t config_store_save(const device_config_t *cfg);
void config_store_defaults(device_config_t *out);
bool config_store_is_wifi_configured(const device_config_t *cfg);
