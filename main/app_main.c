#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_config.h"
#include "app_state.h"
#include "config_store.h"
#include "console_service.h"
#include "dht22.h"
#include "health_monitor.h"
#include "mqtt_service.h"
#include "ota_service.h"
#include "wifi_manager.h"
#include "ws2812.h"

static const char *TAG = "app";
static device_config_t s_cfg;

static void sensor_sleep_ms(uint32_t total_ms)
{
    while (total_ms > 0) {
        uint32_t slice = total_ms > 1000 ? 1000 : total_ms;
        vTaskDelay(pdMS_TO_TICKS(slice));
        health_heartbeat(HEALTH_SENSOR);
        total_ms -= slice;
    }
}

static void sensor_task(void *arg)
{
    (void)arg;
    unsigned failures = 0;
    bool offline = false;

    sensor_sleep_ms(2000);

    for (;;) {
        health_heartbeat(HEALTH_SENSOR);

        dht22_sample_t sample;
        esp_err_t err = dht22_read(&sample);
        if (err == ESP_OK) {
            failures = 0;
            offline = false;
            app_state_set_sensor(sample.temperature_c, sample.humidity_pct, true, esp_timer_get_time());
            if (mqtt_service_is_connected()) mqtt_service_publish_telemetry();
            ESP_LOGI(TAG, "DHT22 %.2f C %.2f %%", sample.temperature_c, sample.humidity_pct);
            sensor_sleep_ms(APP_SENSOR_INTERVAL_MS);
            continue;
        }

        failures++;
        ESP_LOGW(TAG, "DHT22 read failed (%s), count=%u", esp_err_to_name(err), failures);

        if (failures >= APP_SENSOR_MAX_FAILURES) {
            offline = true;
            app_state_set_sensor_invalid();
            if (mqtt_service_is_connected()) mqtt_service_publish_telemetry();
        }

        sensor_sleep_ms(offline ? APP_SENSOR_RETRY_MS : 2000);
    }
}

static void main_heartbeat_task(void *arg)
{
    (void)arg;
    for (;;) {
        health_heartbeat(HEALTH_MAIN);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "%s firmware %s", APP_DEVICE_MODEL, APP_FIRMWARE_VERSION);

    ESP_ERROR_CHECK(config_store_init());
    ESP_ERROR_CHECK(config_store_load(&s_cfg));
    ESP_ERROR_CHECK(app_state_init());
    ESP_ERROR_CHECK(ws2812_init(APP_WS2812_GPIO));
    ESP_ERROR_CHECK(dht22_init(APP_DHT_GPIO));
    ESP_ERROR_CHECK(ota_service_start());
    ESP_ERROR_CHECK(health_monitor_start());
    ESP_ERROR_CHECK(console_service_start());

    if (xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 3, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create sensor task");
    }
    if (xTaskCreate(main_heartbeat_task, "main_heartbeat", 2048, NULL, 2, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create main heartbeat task");
    }

    if (config_store_is_wifi_configured(&s_cfg)) {
        esp_err_t wifi_err = wifi_manager_start(&s_cfg);
        if (wifi_err == ESP_OK) {
            ESP_ERROR_CHECK(mqtt_service_start(&s_cfg));
        } else {
            ESP_LOGE(TAG, "Wi-Fi start failed: %s", esp_err_to_name(wifi_err));
        }
    } else {
        ESP_LOGW(TAG, "No Wi-Fi configuration. Use UART console and reboot.");
    }
}
