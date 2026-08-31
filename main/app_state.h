#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    float temperature_c;
    float humidity_pct;
    bool sensor_valid;
    bool wifi_connected;
    bool mqtt_connected;
    uint8_t led_r;
    uint8_t led_g;
    uint8_t led_b;
    uint8_t led_brightness;
    uint32_t last_command_id;
    int64_t last_sensor_update_us;
} app_state_snapshot_t;

esp_err_t app_state_init(void);
void app_state_set_wifi(bool connected);
void app_state_set_mqtt(bool connected);
void app_state_set_sensor(float temperature_c, float humidity_pct, bool valid, int64_t update_us);
void app_state_set_sensor_invalid(void);
void app_state_set_led(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
void app_state_set_last_command_id(uint32_t command_id);
uint32_t app_state_get_last_command_id(void);
void app_state_get_snapshot(app_state_snapshot_t *out);
