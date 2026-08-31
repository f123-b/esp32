#pragma once

#include "esp_err.h"

typedef struct {
    float temperature_c;
    float humidity_pct;
} dht22_sample_t;

esp_err_t dht22_init(int gpio_num);
esp_err_t dht22_read(dht22_sample_t *out);
