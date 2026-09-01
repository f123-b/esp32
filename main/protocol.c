#include "protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"

static bool get_u8(cJSON *obj, const char *name, uint8_t *out)
{
    cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, name);
    if (!cJSON_IsNumber(v) || v->valuedouble < 0 || v->valuedouble > 255) return false;
    *out = (uint8_t)v->valueint;
    return true;
}

static bool valid_semver(const char *s)
{
    if (!s || !*s) return false;
    unsigned long major, minor, patch;
    char tail;
    if (sscanf(s, "%lu.%lu.%lu%c", &major, &minor, &patch, &tail) != 3) return false;
    return major <= UINT32_MAX && minor <= UINT32_MAX && patch <= UINT32_MAX;
}

static bool valid_sha256_hex(const char *s)
{
    if (!s || strlen(s) != APP_OTA_SHA256_HEX_LEN) return false;
    for (size_t i = 0; i < APP_OTA_SHA256_HEX_LEN; ++i) {
        if (!isxdigit((unsigned char)s[i])) return false;
    }
    return true;
}

esp_err_t protocol_parse_command(const char *json, size_t len, app_command_t *out)
{
    if (!json || !out || len == 0) return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));

    cJSON *root = cJSON_ParseWithLength(json, len);
    if (!root) return ESP_ERR_INVALID_ARG;

    esp_err_t result = ESP_ERR_INVALID_ARG;
    cJSON *id = cJSON_GetObjectItemCaseSensitive(root, "id");
    cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "type");
    if (!cJSON_IsNumber(id) || id->valuedouble < 0 || id->valuedouble > UINT32_MAX ||
        !cJSON_IsString(type) || !type->valuestring) {
        goto out;
    }
    out->id = (uint32_t)id->valuedouble;

    if (strcmp(type->valuestring, "set_led") == 0) {
        out->type = APP_CMD_SET_LED;
        if (!get_u8(root, "r", &out->data.led.r) ||
            !get_u8(root, "g", &out->data.led.g) ||
            !get_u8(root, "b", &out->data.led.b)) {
            goto out;
        }
        cJSON *bri = cJSON_GetObjectItemCaseSensitive(root, "brightness");
        out->data.led.brightness = 255;
        if (bri) {
            if (!cJSON_IsNumber(bri) || bri->valuedouble < 0 || bri->valuedouble > 255) goto out;
            out->data.led.brightness = (uint8_t)bri->valueint;
        }
    } else if (strcmp(type->valuestring, "set_power") == 0) {
        out->type = APP_CMD_SET_POWER;
        cJSON *on = cJSON_GetObjectItemCaseSensitive(root, "on");
        if (!cJSON_IsBool(on)) goto out;
        out->data.power.on = cJSON_IsTrue(on);
    } else if (strcmp(type->valuestring, "ota") == 0) {
        out->type = APP_CMD_OTA;
        cJSON *url = cJSON_GetObjectItemCaseSensitive(root, "url");
        cJSON *version = cJSON_GetObjectItemCaseSensitive(root, "version");
        cJSON *sha256 = cJSON_GetObjectItemCaseSensitive(root, "sha256");
        cJSON *size_item = cJSON_GetObjectItemCaseSensitive(root, "size");

        if (!cJSON_IsString(url) || !url->valuestring ||
            strncmp(url->valuestring, "https://", 8) != 0 ||
            strlen(url->valuestring) >= sizeof(out->data.ota.url)) {
            goto out;
        }
        if (!cJSON_IsString(version) || !valid_semver(version->valuestring) ||
            strlen(version->valuestring) >= sizeof(out->data.ota.version)) {
            goto out;
        }
        if (!cJSON_IsString(sha256) || !valid_sha256_hex(sha256->valuestring)) goto out;
        if (!cJSON_IsNumber(size_item) || size_item->valuedouble <= 0 ||
            size_item->valuedouble > UINT32_MAX) {
            goto out;
        }

        strlcpy(out->data.ota.url, url->valuestring, sizeof(out->data.ota.url));
        strlcpy(out->data.ota.version, version->valuestring, sizeof(out->data.ota.version));
        strlcpy(out->data.ota.sha256, sha256->valuestring, sizeof(out->data.ota.sha256));
        out->data.ota.size = (uint32_t)size_item->valuedouble;
    } else {
        goto out;
    }

    result = ESP_OK;

out:
    cJSON_Delete(root);
    return result;
}

esp_err_t protocol_make_ack(char *buf, size_t size, uint32_t id, const char *status, const char *detail)
{
    if (!buf || size == 0 || !status) return ESP_ERR_INVALID_ARG;
    int n = snprintf(buf, size,
                     "{\"id\":%lu,\"status\":\"%s\",\"detail\":\"%s\"}",
                     (unsigned long)id, status, detail ? detail : "");
    return (n < 0 || (size_t)n >= size) ? ESP_ERR_INVALID_SIZE : ESP_OK;
}

esp_err_t protocol_make_state(char *buf, size_t size, const app_state_snapshot_t *s)
{
    if (!buf || !s) return ESP_ERR_INVALID_ARG;
    int n = snprintf(buf, size,
        "{\"led\":{\"r\":%u,\"g\":%u,\"b\":%u,\"brightness\":%u},"
        "\"wifi\":%s,\"mqtt\":%s,\"sensor_valid\":%s,\"last_command_id\":%lu}",
        s->led_r, s->led_g, s->led_b, s->led_brightness,
        s->wifi_connected ? "true" : "false",
        s->mqtt_connected ? "true" : "false",
        s->sensor_valid ? "true" : "false",
        (unsigned long)s->last_command_id);
    return (n < 0 || (size_t)n >= size) ? ESP_ERR_INVALID_SIZE : ESP_OK;
}

esp_err_t protocol_make_telemetry(char *buf, size_t size, const app_state_snapshot_t *s, int64_t now_us)
{
    if (!buf || !s) return ESP_ERR_INVALID_ARG;
    uint64_t age_ms = 0;
    if (s->last_sensor_update_us > 0 && now_us >= s->last_sensor_update_us) {
        age_ms = (uint64_t)(now_us - s->last_sensor_update_us) / 1000ULL;
    }

    int n;
    if (s->sensor_valid) {
        n = snprintf(buf, size,
            "{\"temperature\":%.2f,\"humidity\":%.2f,\"valid\":true,\"age_ms\":%llu}",
            s->temperature_c, s->humidity_pct, (unsigned long long)age_ms);
    } else {
        n = snprintf(buf, size,
            "{\"temperature\":null,\"humidity\":null,\"valid\":false,\"age_ms\":%llu}",
            (unsigned long long)age_ms);
    }
    return (n < 0 || (size_t)n >= size) ? ESP_ERR_INVALID_SIZE : ESP_OK;
}

esp_err_t protocol_make_ota_status(char *buf, size_t size, uint32_t id,
                                   const char *status, const char *detail,
                                   int progress, const char *version)
{
    if (!buf || size == 0 || !status) return ESP_ERR_INVALID_ARG;

    cJSON *root = cJSON_CreateObject();
    if (!root) return ESP_ERR_NO_MEM;

    cJSON_AddNumberToObject(root, "id", id);
    cJSON_AddStringToObject(root, "status", status);
    cJSON_AddStringToObject(root, "detail", detail ? detail : "");
    if (progress >= 0) cJSON_AddNumberToObject(root, "progress", progress);
    if (version && version[0]) cJSON_AddStringToObject(root, "version", version);

    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return ESP_ERR_NO_MEM;

    size_t n = strlen(json);
    if (n >= size) {
        cJSON_free(json);
        return ESP_ERR_INVALID_SIZE;
    }
    memcpy(buf, json, n + 1);
    cJSON_free(json);
    return ESP_OK;
}
