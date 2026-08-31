#include "console_service.h"

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "config_store.h"

static const char *TAG = "console";

static void print_help(void)
{
    printf("\nCommands:\n");
    printf("  show\n");
    printf("  set wifi <ssid> <password>\n");
    printf("  set mqtt <uri> <base_topic> [username] [password]\n");
    printf("  reboot\n");
}

static void console_task(void *arg)
{
    (void)arg;
    char line[512];

    print_help();
    for (;;) {
        printf("node> ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        line[strcspn(line, "\r\n")] = 0;

        device_config_t cfg;
        if (config_store_load(&cfg) != ESP_OK) continue;

        if (strcmp(line, "show") == 0) {
            printf("wifi_ssid=%s\nmqtt_uri=%s\nbase_topic=%s\nmqtt_user=%s\n",
                   cfg.wifi_ssid, cfg.mqtt_uri, cfg.mqtt_base_topic, cfg.mqtt_username);
        } else if (strcmp(line, "reboot") == 0) {
            esp_restart();
        } else if (strncmp(line, "set wifi ", 9) == 0) {
            char ssid[APP_WIFI_SSID_MAX] = {0};
            char password[APP_WIFI_PASS_MAX] = {0};
            if (sscanf(line + 9, "%32s %64s", ssid, password) != 2) {
                printf("usage: set wifi <ssid> <password>\n");
                continue;
            }
            strlcpy(cfg.wifi_ssid, ssid, sizeof(cfg.wifi_ssid));
            strlcpy(cfg.wifi_password, password, sizeof(cfg.wifi_password));
            if (config_store_save(&cfg) == ESP_OK) printf("saved; reboot to apply\n");
        } else if (strncmp(line, "set mqtt ", 9) == 0) {
            char uri[APP_CONFIG_STR_MAX] = {0};
            char base[APP_MQTT_TOPIC_MAX] = {0};
            char user[APP_CONFIG_STR_MAX] = {0};
            char password[APP_CONFIG_STR_MAX] = {0};
            int fields = sscanf(line + 9, "%127s %127s %127s %127s", uri, base, user, password);
            if (fields < 2) {
                printf("usage: set mqtt <uri> <base_topic> [username] [password]\n");
                continue;
            }
            strlcpy(cfg.mqtt_uri, uri, sizeof(cfg.mqtt_uri));
            strlcpy(cfg.mqtt_base_topic, base, sizeof(cfg.mqtt_base_topic));
            strlcpy(cfg.mqtt_username, fields >= 3 ? user : "", sizeof(cfg.mqtt_username));
            strlcpy(cfg.mqtt_password, fields >= 4 ? password : "", sizeof(cfg.mqtt_password));
            if (config_store_save(&cfg) == ESP_OK) printf("saved; reboot to apply\n");
        } else if (strcmp(line, "help") == 0 || strcmp(line, "?") == 0) {
            print_help();
        } else if (line[0]) {
            ESP_LOGW(TAG, "Unknown command");
            print_help();
        }
    }
}

esp_err_t console_service_start(void)
{
    if (xTaskCreate(console_task, "console_task", 4096, NULL, 1, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
