#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum {
    HEALTH_SENSOR = 0,
    HEALTH_MAIN,
    HEALTH_COUNT
} health_channel_t;

esp_err_t health_monitor_start(void);
void health_heartbeat(health_channel_t channel);
bool health_monitor_all_fresh(uint32_t max_age_ms);
