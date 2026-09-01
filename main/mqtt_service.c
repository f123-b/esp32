#include "mqtt_service.h"

#include <stdio.h>
#include <string.h>
#include "mqtt_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_timer.h"

#include "app_config.h"
#include "app_state.h"
#include "ota_service.h"
#include "protocol.h"
#include "ws2812.h"

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t s_client;
static device_config_t s_cfg;
static bool s_connected;

typedef struct {
    char topic[APP_MQTT_TOPIC_MAX + 32];
    char payload[APP_MQTT_MAX_PAYLOAD + 1];
    int total;
    int received;
} mqtt_rx_assembly_t;

static mqtt_rx_assembly_t s_rx;

static void make_topic(char *out, size_t size, const char *suffix)
{
    if (!suffix || !suffix[0]) {
        snprintf(out, size, "%s", s_cfg.mqtt_base_topic);
    } else {
        snprintf(out, size, "%s/%s", s_cfg.mqtt_base_topic, suffix);
    }
}

static int publish(const char *suffix, const char *payload, int qos, int retain)
{
    if (!s_client || !s_connected) return -1;
    char topic[APP_MQTT_TOPIC_MAX + 32];
    make_topic(topic, sizeof(topic), suffix);
    return esp_mqtt_client_publish(s_client, topic, payload, 0, qos, retain);
}

static void publish_ack(uint32_t id, const char *status, const char *detail)
{
    char json[192];
    if (protocol_make_ack(json, sizeof(json), id, status, detail) == ESP_OK) {
        publish("ack", json, 1, 0);
    }
}

esp_err_t mqtt_service_publish_state(void)
{
    app_state_snapshot_t s;
    char json[256];
    app_state_get_snapshot(&s);
    ESP_RETURN_ON_ERROR(protocol_make_state(json, sizeof(json), &s), TAG, "state json");
    return publish("state", json, 1, 1) >= 0 ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_service_publish_telemetry(void)
{
    app_state_snapshot_t s;
    char json[256];
    app_state_get_snapshot(&s);
    ESP_RETURN_ON_ERROR(protocol_make_telemetry(json, sizeof(json), &s, esp_timer_get_time()),
                        TAG, "telemetry json");
    return publish("telemetry", json, 1, 0) >= 0 ? ESP_OK : ESP_FAIL;
}

esp_err_t mqtt_service_publish_ota_status(uint32_t command_id,
                                          const char *status,
                                          const char *detail,
                                          int progress,
                                          const char *version)
{
    char json[320];
    ESP_RETURN_ON_ERROR(protocol_make_ota_status(json, sizeof(json), command_id,
                                                 status, detail, progress, version),
                        TAG, "ota status json");
    return publish("ota/status", json, 1, 1) >= 0 ? ESP_OK : ESP_FAIL;
}

static void publish_persisted_ota_result(void)
{
    ota_boot_result_t result;
    if (!ota_service_get_boot_result(&result) || !result.available) return;

    if (mqtt_service_publish_ota_status(result.command_id, result.status, result.detail,
                                        result.progress, result.version) == ESP_OK) {
        (void)ota_service_clear_boot_result();
    }
}

static void execute_command(const app_command_t *cmd)
{
    uint32_t last_id = app_state_get_last_command_id();
    if (cmd->id != 0 && cmd->id == last_id) {
        publish_ack(cmd->id, "duplicate", "already_processed");
        return;
    }

    esp_err_t err = ESP_OK;
    const char *detail = "ok";

    switch (cmd->type) {
        case APP_CMD_SET_LED:
            err = ws2812_set_rgb(cmd->data.led.r, cmd->data.led.g, cmd->data.led.b,
                                 cmd->data.led.brightness);
            if (err == ESP_OK) {
                app_state_set_led(cmd->data.led.r, cmd->data.led.g, cmd->data.led.b,
                                  cmd->data.led.brightness);
            }
            break;

        case APP_CMD_SET_POWER: {
            app_state_snapshot_t s;
            app_state_get_snapshot(&s);
            uint8_t brightness = cmd->data.power.on ? (s.led_brightness ? s.led_brightness : 255) : 0;
            err = ws2812_set_rgb(s.led_r, s.led_g, s.led_b, brightness);
            if (err == ESP_OK) app_state_set_led(s.led_r, s.led_g, s.led_b, brightness);
            break;
        }

        case APP_CMD_OTA: {
            ota_request_params_t params = {0};
            strlcpy(params.url, cmd->data.ota.url, sizeof(params.url));
            strlcpy(params.version, cmd->data.ota.version, sizeof(params.version));
            strlcpy(params.sha256, cmd->data.ota.sha256, sizeof(params.sha256));
            params.size = cmd->data.ota.size;
            err = ota_service_request(&params, cmd->id);
            detail = err == ESP_OK ? "ota_queued" :
                     err == ESP_ERR_INVALID_VERSION ? "ota_version_rejected" :
                     err == ESP_ERR_INVALID_SIZE ? "ota_size_rejected" :
                     "ota_queue_failed";
            break;
        }

        default:
            err = ESP_ERR_NOT_SUPPORTED;
            detail = "unsupported_command";
            break;
    }

    if (err == ESP_OK) {
        if (cmd->id != 0) app_state_set_last_command_id(cmd->id);
        publish_ack(cmd->id, "ok", detail);
        mqtt_service_publish_state();
    } else {
        publish_ack(cmd->id, "error", detail);
    }
}

static void process_complete_message(void)
{
    char expected[APP_MQTT_TOPIC_MAX + 32];
    make_topic(expected, sizeof(expected), "command");

    if (strcmp(s_rx.topic, expected) != 0) {
        ESP_LOGW(TAG, "Ignoring unexpected topic: %s", s_rx.topic);
        return;
    }

    app_command_t cmd;
    esp_err_t err = protocol_parse_command(s_rx.payload, (size_t)s_rx.total, &cmd);
    if (err != ESP_OK) {
        publish_ack(0, "error", "invalid_command");
        return;
    }
    execute_command(&cmd);
}

static void handle_data(esp_mqtt_event_handle_t event)
{
    if (event->total_data_len <= 0 || event->total_data_len > APP_MQTT_MAX_PAYLOAD ||
        event->current_data_offset < 0 || event->data_len < 0 ||
        event->current_data_offset > event->total_data_len ||
        event->data_len > event->total_data_len - event->current_data_offset) {
        ESP_LOGW(TAG, "Dropping malformed/oversized MQTT message");
        memset(&s_rx, 0, sizeof(s_rx));
        return;
    }

    if (event->current_data_offset == 0) {
        memset(&s_rx, 0, sizeof(s_rx));
        if (event->topic_len <= 0 || event->topic_len >= (int)sizeof(s_rx.topic)) {
            ESP_LOGW(TAG, "Topic length invalid");
            return;
        }
        memcpy(s_rx.topic, event->topic, event->topic_len);
        s_rx.topic[event->topic_len] = '\0';
        s_rx.total = event->total_data_len;
    }

    if (s_rx.total != event->total_data_len ||
        event->current_data_offset != s_rx.received) {
        ESP_LOGW(TAG, "Non-contiguous MQTT fragment; dropping message");
        memset(&s_rx, 0, sizeof(s_rx));
        return;
    }

    memcpy(s_rx.payload + event->current_data_offset, event->data, event->data_len);
    s_rx.received += event->data_len;

    if (s_rx.received == s_rx.total) {
        s_rx.payload[s_rx.total] = '\0';
        process_complete_message();
        memset(&s_rx, 0, sizeof(s_rx));
    }
}

static void mqtt_event(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    (void)handler_args;
    (void)base;
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED: {
            s_connected = true;
            app_state_set_mqtt(true);
            char topic[APP_MQTT_TOPIC_MAX + 32];
            make_topic(topic, sizeof(topic), "command");
            esp_mqtt_client_subscribe(s_client, topic, 1);
            publish("availability", "online", 1, 1);
            mqtt_service_publish_state();
            mqtt_service_publish_telemetry();
            publish_persisted_ota_result();
            ESP_LOGI(TAG, "MQTT connected");
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            s_connected = false;
            app_state_set_mqtt(false);
            ESP_LOGW(TAG, "MQTT disconnected");
            break;
        case MQTT_EVENT_DATA:
            handle_data(event);
            break;
        case MQTT_EVENT_ERROR:
            ESP_LOGW(TAG, "MQTT transport error");
            break;
        default:
            break;
    }
}

esp_err_t mqtt_service_start(const device_config_t *cfg)
{
    if (!cfg || !cfg->mqtt_uri[0] || !cfg->mqtt_base_topic[0]) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;

    static char will_topic[APP_MQTT_TOPIC_MAX + 32];
    make_topic(will_topic, sizeof(will_topic), "availability");

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = s_cfg.mqtt_uri,
        .session.keepalive = 60,
        .session.last_will.topic = will_topic,
        .session.last_will.msg = "offline",
        .session.last_will.qos = 1,
        .session.last_will.retain = 1,
        .buffer.size = APP_MQTT_MAX_PAYLOAD + 256,
    };

    if (s_cfg.mqtt_username[0]) mqtt_cfg.credentials.username = s_cfg.mqtt_username;
    if (s_cfg.mqtt_password[0]) mqtt_cfg.credentials.authentication.password = s_cfg.mqtt_password;
    if (strncmp(s_cfg.mqtt_uri, "mqtts://", 8) == 0) {
        mqtt_cfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }

    s_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_client) return ESP_ERR_NO_MEM;

    esp_err_t err = esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event, NULL);
    if (err != ESP_OK) return err;
    return esp_mqtt_client_start(s_client);
}

bool mqtt_service_is_connected(void)
{
    return s_connected;
}
