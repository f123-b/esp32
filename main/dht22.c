#include "dht22.h"

#include <stdint.h>
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

static gpio_num_t s_gpio = GPIO_NUM_NC;

static bool wait_for_level(int level, uint32_t timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(s_gpio) != level) {
        if ((uint32_t)(esp_timer_get_time() - start) >= timeout_us) return false;
    }
    return true;
}

esp_err_t dht22_init(int gpio_num)
{
    if (!GPIO_IS_VALID_GPIO(gpio_num)) return ESP_ERR_INVALID_ARG;
    s_gpio = (gpio_num_t)gpio_num;

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << s_gpio,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), "dht22", "gpio_config");
    gpio_set_level(s_gpio, 1);
    return ESP_OK;
}

esp_err_t dht22_read(dht22_sample_t *out)
{
    if (!out || s_gpio == GPIO_NUM_NC) return ESP_ERR_INVALID_STATE;

    uint8_t bytes[5] = {0};

    // Host start signal: >1 ms low, then release the open-drain line.
    gpio_set_direction(s_gpio, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_level(s_gpio, 0);
    esp_rom_delay_us(2000);
    gpio_set_level(s_gpio, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(s_gpio, GPIO_MODE_INPUT);

    // Sensor response: ~80 us low + ~80 us high.
    if (!wait_for_level(0, 120)) return ESP_ERR_TIMEOUT;
    if (!wait_for_level(1, 120)) return ESP_ERR_TIMEOUT;
    if (!wait_for_level(0, 120)) return ESP_ERR_TIMEOUT;

    for (int bit = 0; bit < 40; ++bit) {
        if (!wait_for_level(1, 100)) return ESP_ERR_TIMEOUT;
        int64_t high_start = esp_timer_get_time();
        if (!wait_for_level(0, 120)) return ESP_ERR_TIMEOUT;
        int64_t high_us = esp_timer_get_time() - high_start;

        bytes[bit / 8] <<= 1;
        if (high_us > 45) bytes[bit / 8] |= 1;
    }

    uint8_t checksum = (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]);
    if (checksum != bytes[4]) return ESP_ERR_INVALID_CRC;

    uint16_t rh_raw = ((uint16_t)bytes[0] << 8) | bytes[1];
    uint16_t temp_raw = ((uint16_t)(bytes[2] & 0x7F) << 8) | bytes[3];

    out->humidity_pct = rh_raw / 10.0f;
    out->temperature_c = temp_raw / 10.0f;
    if (bytes[2] & 0x80) out->temperature_c = -out->temperature_c;

    if (out->humidity_pct < 0.0f || out->humidity_pct > 100.0f ||
        out->temperature_c < -40.0f || out->temperature_c > 80.0f) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}
