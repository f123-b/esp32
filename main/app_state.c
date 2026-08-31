#include "app_state.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static SemaphoreHandle_t s_lock;
static app_state_snapshot_t s_state;

esp_err_t app_state_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return ESP_ERR_NO_MEM;
    memset(&s_state, 0, sizeof(s_state));
    s_state.led_brightness = 255;
    return ESP_OK;
}

static void lock(void)   { xSemaphoreTake(s_lock, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(s_lock); }

void app_state_set_wifi(bool connected)
{
    lock();
    s_state.wifi_connected = connected;
    unlock();
}

void app_state_set_mqtt(bool connected)
{
    lock();
    s_state.mqtt_connected = connected;
    unlock();
}

void app_state_set_sensor(float temperature_c, float humidity_pct, bool valid, int64_t update_us)
{
    lock();
    s_state.temperature_c = temperature_c;
    s_state.humidity_pct = humidity_pct;
    s_state.sensor_valid = valid;
    s_state.last_sensor_update_us = update_us;
    unlock();
}

void app_state_set_sensor_invalid(void)
{
    lock();
    s_state.sensor_valid = false;
    unlock();
}

void app_state_set_led(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    lock();
    s_state.led_r = r;
    s_state.led_g = g;
    s_state.led_b = b;
    s_state.led_brightness = brightness;
    unlock();
}

void app_state_set_last_command_id(uint32_t command_id)
{
    lock();
    s_state.last_command_id = command_id;
    unlock();
}

uint32_t app_state_get_last_command_id(void)
{
    uint32_t id;
    lock();
    id = s_state.last_command_id;
    unlock();
    return id;
}

void app_state_get_snapshot(app_state_snapshot_t *out)
{
    if (!out) return;
    lock();
    *out = s_state;
    unlock();
}
