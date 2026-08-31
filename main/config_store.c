#include "config_store.h"

#include <string.h>
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_check.h"
#include "sdkconfig.h"

#define NVS_NAMESPACE "appcfg"

static void safe_copy(char *dst, size_t dst_size, const char *src)
{
    if (!dst || dst_size == 0) return;
    if (!src) src = "";
    strlcpy(dst, src, dst_size);
}

void config_store_defaults(device_config_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    safe_copy(out->wifi_ssid, sizeof(out->wifi_ssid), CONFIG_APP_WIFI_SSID);
    safe_copy(out->wifi_password, sizeof(out->wifi_password), CONFIG_APP_WIFI_PASSWORD);
    safe_copy(out->mqtt_uri, sizeof(out->mqtt_uri), CONFIG_APP_MQTT_URI);
    safe_copy(out->mqtt_username, sizeof(out->mqtt_username), CONFIG_APP_MQTT_USERNAME);
    safe_copy(out->mqtt_password, sizeof(out->mqtt_password), CONFIG_APP_MQTT_PASSWORD);
    safe_copy(out->mqtt_base_topic, sizeof(out->mqtt_base_topic), CONFIG_APP_MQTT_BASE_TOPIC);
}

esp_err_t config_store_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

static void load_string(nvs_handle_t nvs, const char *key, char *dst, size_t dst_size)
{
    size_t len = dst_size;
    esp_err_t err = nvs_get_str(nvs, key, dst, &len);
    if (err != ESP_OK) {
        // Keep the compiled default already present in dst.
    }
}

esp_err_t config_store_load(device_config_t *out)
{
    if (!out) return ESP_ERR_INVALID_ARG;

    config_store_defaults(out);

    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs);
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (err != ESP_OK) return err;

    load_string(nvs, "wifi_ssid", out->wifi_ssid, sizeof(out->wifi_ssid));
    load_string(nvs, "wifi_pass", out->wifi_password, sizeof(out->wifi_password));
    load_string(nvs, "mqtt_uri", out->mqtt_uri, sizeof(out->mqtt_uri));
    load_string(nvs, "mqtt_user", out->mqtt_username, sizeof(out->mqtt_username));
    load_string(nvs, "mqtt_pass", out->mqtt_password, sizeof(out->mqtt_password));
    load_string(nvs, "base_topic", out->mqtt_base_topic, sizeof(out->mqtt_base_topic));

    nvs_close(nvs);
    return ESP_OK;
}

esp_err_t config_store_save(const device_config_t *cfg)
{
    if (!cfg) return ESP_ERR_INVALID_ARG;

    nvs_handle_t nvs;
    ESP_RETURN_ON_ERROR(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs), "config", "nvs_open");

    esp_err_t err = ESP_OK;
    if ((err = nvs_set_str(nvs, "wifi_ssid", cfg->wifi_ssid)) != ESP_OK) goto out;
    if ((err = nvs_set_str(nvs, "wifi_pass", cfg->wifi_password)) != ESP_OK) goto out;
    if ((err = nvs_set_str(nvs, "mqtt_uri", cfg->mqtt_uri)) != ESP_OK) goto out;
    if ((err = nvs_set_str(nvs, "mqtt_user", cfg->mqtt_username)) != ESP_OK) goto out;
    if ((err = nvs_set_str(nvs, "mqtt_pass", cfg->mqtt_password)) != ESP_OK) goto out;
    if ((err = nvs_set_str(nvs, "base_topic", cfg->mqtt_base_topic)) != ESP_OK) goto out;
    err = nvs_commit(nvs);

out:
    nvs_close(nvs);
    return err;
}

bool config_store_is_wifi_configured(const device_config_t *cfg)
{
    return cfg && cfg->wifi_ssid[0] != '\0';
}
