#include "health_monitor.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "app_config.h"

static const char *TAG = "health";
static volatile TickType_t s_heartbeat[HEALTH_COUNT];
static volatile bool s_seen[HEALTH_COUNT];

void health_heartbeat(health_channel_t channel)
{
    if (channel >= 0 && channel < HEALTH_COUNT) {
        s_heartbeat[channel] = xTaskGetTickCount();
        s_seen[channel] = true;
    }
}

bool health_monitor_all_fresh(uint32_t max_age_ms)
{
    const TickType_t now = xTaskGetTickCount();
    const TickType_t max_age_ticks = pdMS_TO_TICKS(max_age_ms);

    for (int i = 0; i < HEALTH_COUNT; ++i) {
        if (!s_seen[i]) return false;
        if ((TickType_t)(now - s_heartbeat[i]) > max_age_ticks) return false;
    }
    return true;
}

static void health_task(void *arg)
{
    (void)arg;
    const TickType_t timeout_ticks = pdMS_TO_TICKS(APP_HEALTH_TIMEOUT_MS);
    const TickType_t start_tick = xTaskGetTickCount();

    esp_err_t wdt_add = esp_task_wdt_add(NULL);
    if (wdt_add != ESP_OK) {
        ESP_LOGW(TAG, "TWDT subscribe skipped: %s", esp_err_to_name(wdt_add));
    }

    for (;;) {
        TickType_t now = xTaskGetTickCount();

        if ((TickType_t)(now - start_tick) >= timeout_ticks) {
            for (int i = 0; i < HEALTH_COUNT; ++i) {
                TickType_t age = (TickType_t)(now - s_heartbeat[i]);
                if (!s_seen[i] || age > timeout_ticks) {
                    ESP_LOGE(TAG, "Heartbeat %d stale for > %d ms; restarting",
                             i, APP_HEALTH_TIMEOUT_MS);
                    vTaskDelay(pdMS_TO_TICKS(50));
                    esp_restart();
                }
            }
        }

        if (wdt_add == ESP_OK) {
            (void)esp_task_wdt_reset();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

esp_err_t health_monitor_start(void)
{
    TickType_t now = xTaskGetTickCount();
    for (int i = 0; i < HEALTH_COUNT; ++i) {
        s_heartbeat[i] = now;
        s_seen[i] = false;
    }

    if (xTaskCreate(health_task, "health_task", 4096, NULL, 5, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}
