#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "config_store.h"

esp_err_t wifi_manager_start(const device_config_t *cfg);
bool wifi_manager_is_connected(void);
