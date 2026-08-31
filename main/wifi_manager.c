#include "wifi_manager.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "app_state.h"

static const char *TAG = "wifi";
static EventGroupHandle_t s_events;
static const EventBits_t WIFI_CONNECTED_BIT = BIT0;
static int s_retry_count;
static esp_timer_handle_t s_reconnect_timer;

static void reconnect_timer_cb(void *arg)
{
    (void)arg;
    esp_wifi_connect();
}

static void schedule_reconnect(void)
{
    int backoff_ms = 1000 << (s_retry_count < 5 ? s_retry_count : 5);
    if (backoff_ms > 30000) backoff_ms = 30000;
    s_retry_count++;

    if (s_reconnect_timer) {
        (void)esp_timer_stop(s_reconnect_timer);
        esp_err_t err = esp_timer_start_once(s_reconnect_timer, (uint64_t)backoff_ms * 1000ULL);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Reconnect timer failed: %s; reconnecting now", esp_err_to_name(err));
            esp_wifi_connect();
        }
    }
    ESP_LOGW(TAG, "Disconnected; reconnect scheduled in %d ms", backoff_ms);
}

static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)data;

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, WIFI_CONNECTED_BIT);
        app_state_set_wifi(false);
        schedule_reconnect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_retry_count = 0;
        if (s_reconnect_timer) (void)esp_timer_stop(s_reconnect_timer);
        xEventGroupSetBits(s_events, WIFI_CONNECTED_BIT);
        app_state_set_wifi(true);
        ESP_LOGI(TAG, "Wi-Fi connected");
    }
}

esp_err_t wifi_manager_start(const device_config_t *cfg)
{
    if (!cfg) return ESP_ERR_INVALID_ARG;
    if (!cfg->wifi_ssid[0]) {
        ESP_LOGW(TAG, "Wi-Fi SSID is empty. Configure it with menuconfig or UART console.");
        return ESP_ERR_INVALID_STATE;
    }

    s_events = xEventGroupCreate();
    if (!s_events) return ESP_ERR_NO_MEM;

    const esp_timer_create_args_t timer_args = {
        .callback = reconnect_timer_cb,
        .name = "wifi_reconnect",
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_reconnect_timer));

    ESP_ERROR_CHECK(esp_netif_init());

    esp_err_t loop_err = esp_event_loop_create_default();
    if (loop_err != ESP_OK && loop_err != ESP_ERR_INVALID_STATE) return loop_err;

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));

    wifi_config_t wifi_cfg = {0};
    strlcpy((char *)wifi_cfg.sta.ssid, cfg->wifi_ssid, sizeof(wifi_cfg.sta.ssid));
    strlcpy((char *)wifi_cfg.sta.password, cfg->wifi_password, sizeof(wifi_cfg.sta.password));
    wifi_cfg.sta.threshold.authmode = cfg->wifi_password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wifi_cfg.sta.pmf_cfg.capable = true;
    wifi_cfg.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    return ESP_OK;
}

bool wifi_manager_is_connected(void)
{
    return s_events && (xEventGroupGetBits(s_events) & WIFI_CONNECTED_BIT);
}
