#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "config_store.h"

esp_err_t mqtt_service_start(const device_config_t *cfg);
bool mqtt_service_is_connected(void);
esp_err_t mqtt_service_publish_state(void);
esp_err_t mqtt_service_publish_telemetry(void);
