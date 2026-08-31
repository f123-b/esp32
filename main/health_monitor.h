#pragma once

#include <stdint.h>
#include "esp_err.h"

typedef enum {
    HEALTH_SENSOR = 0,
    HEALTH_MQTT,
    HEALTH_MAIN,
    HEALTH_COUNT
} health_channel_t;

esp_err_t health_monitor_start(void);
void health_heartbeat(health_channel_t channel);
