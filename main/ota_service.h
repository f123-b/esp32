#pragma once

#include <stdint.h>
#include "esp_err.h"

esp_err_t ota_service_start(void);
esp_err_t ota_service_request(const char *https_url, uint32_t command_id);
