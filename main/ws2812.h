#pragma once

#include <stdint.h>
#include "esp_err.h"

esp_err_t ws2812_init(int gpio_num);
esp_err_t ws2812_set_rgb(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
