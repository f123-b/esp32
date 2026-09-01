#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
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

#define OTA_BOOT_SELF_TEST_MS 5000
#define OTA_BOOT_HEARTBEAT_MAX_AGE_MS 2000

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
            app_state_set_sensor(sample.temperature_c, sample.humidity_pct, true,
                                 esp_timer_get_time());
            if (mqtt_service_is_connected()) mqtt_service_publish_telemetry();
            ESP_LOGI(TAG, "DHT22 %.2f C %.2f %%", sample.temperature_c, sample.humidity_pct);
            sensor_sleep_ms(APP_SENSOR_INTERVAL_MS);
            continue;
        }

        failures++;
        ESP_LOGW(TAG, "DHT22 read failed (%s), count=%u",
                 esp_err_to_name(err), failures);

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

static void fail_startup(esp_err_t err, const char *reason)
{
    ESP_LOGE(TAG, "Critical startup failure (%s): %s", reason, esp_err_to_name(err));
    if (ota_service_is_pending_verify()) {
        esp_err_t rollback_err = ota_service_rollback_running_image(reason);
        ESP_LOGE(TAG, "Rollback request failed: %s", esp_err_to_name(rollback_err));
    }
    ESP_ERROR_CHECK(err);
}

static void validate_pending_ota_boot(void)
{
    if (!ota_service_is_pending_verify()) return;

    ESP_LOGI(TAG, "OTA image pending verify; running %d ms local self-test",
             OTA_BOOT_SELF_TEST_MS);
    vTaskDelay(pdMS_TO_TICKS(OTA_BOOT_SELF_TEST_MS));

    if (!health_monitor_all_fresh(OTA_BOOT_HEARTBEAT_MAX_AGE_MS)) {
        ESP_LOGE(TAG, "OTA self-test failed: critical heartbeat stale/missing");
        esp_err_t rollback_err = ota_service_rollback_running_image("critical_heartbeat_stale");
        ESP_LOGE(TAG, "Rollback request failed: %s", esp_err_to_name(rollback_err));
        return;
    }

    esp_err_t err = ota_service_confirm_running_image();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OTA boot confirmation failed: %s", esp_err_to_name(err));
        if (ota_service_is_pending_verify()) {
            (void)ota_service_rollback_running_image("boot_confirmation_failed");
        }
    }
}

void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(TAG, "%s firmware %s", APP_DEVICE_MODEL, app ? app->version : "unknown");

    esp_err_t err = config_store_init();
    if (err != ESP_OK) ESP_ERROR_CHECK(err);

    err = config_store_load(&s_cfg);
    if (err != ESP_OK) ESP_ERROR_CHECK(err);

    err = app_state_init();
    if (err != ESP_OK) ESP_ERROR_CHECK(err);

    err = ota_service_start(mqtt_service_publish_ota_status);
    if (err != ESP_OK) ESP_ERROR_CHECK(err);

    err = ws2812_init(APP_WS2812_GPIO);
    if (err != ESP_OK) fail_startup(err, "ws2812_init_failed");

    err = dht22_init(APP_DHT_GPIO);
    if (err != ESP_OK) fail_startup(err, "dht22_init_failed");

    err = health_monitor_start();
    if (err != ESP_OK) fail_startup(err, "health_monitor_start_failed");

    err = console_service_start();
    if (err != ESP_OK) fail_startup(err, "console_start_failed");

    if (xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 3, NULL) != pdPASS) {
        fail_startup(ESP_ERR_NO_MEM, "sensor_task_create_failed");
    }
    if (xTaskCreate(main_heartbeat_task, "main_heartbeat", 2048, NULL, 2, NULL) != pdPASS) {
        fail_startup(ESP_ERR_NO_MEM, "heartbeat_task_create_failed");
    }

    if (config_store_is_wifi_configured(&s_cfg)) {
        err = wifi_manager_start(&s_cfg);
        if (err == ESP_OK) {
            err = mqtt_service_start(&s_cfg);
            if (err != ESP_OK) {
                if (ota_service_is_pending_verify()) {
                    fail_startup(err, "mqtt_start_failed");
                }
                ESP_LOGE(TAG, "MQTT start failed: %s", esp_err_to_name(err));
            }
        } else {
            if (ota_service_is_pending_verify()) {
                fail_startup(err, "wifi_start_failed");
            }
            ESP_LOGE(TAG, "Wi-Fi start failed: %s", esp_err_to_name(err));
        }
    } else {
        ESP_LOGW(TAG, "No Wi-Fi configuration. Use UART console and reboot.");
    }

    validate_pending_ota_boot();
}
