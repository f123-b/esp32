#include "ws2812.h"

#include <stddef.h>
#include <stdbool.h>
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "esp_log.h"

#define RMT_RESOLUTION_HZ 10000000
#define WS2812_SYMBOLS 25

static const char *TAG = "ws2812";
static rmt_channel_handle_t s_channel;
static rmt_encoder_handle_t s_copy_encoder;

static rmt_symbol_word_t symbol_for_bit(bool one)
{
    rmt_symbol_word_t s = {0};
    if (one) {
        s.level0 = 1;
        s.duration0 = 7;
        s.level1 = 0;
        s.duration1 = 6;
    } else {
        s.level0 = 1;
        s.duration0 = 4;
        s.level1 = 0;
        s.duration1 = 9;
    }
    return s;
}

esp_err_t ws2812_init(int gpio_num)
{
    rmt_tx_channel_config_t tx_cfg = {
        .gpio_num = gpio_num,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = RMT_RESOLUTION_HZ,
        .mem_block_symbols = 64,
        .trans_queue_depth = 4,
    };
    ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&tx_cfg, &s_channel), TAG, "rmt_new_tx_channel");

    rmt_copy_encoder_config_t enc_cfg = {0};
    ESP_RETURN_ON_ERROR(rmt_new_copy_encoder(&enc_cfg, &s_copy_encoder), TAG, "rmt_new_copy_encoder");
    ESP_RETURN_ON_ERROR(rmt_enable(s_channel), TAG, "rmt_enable");
    return ws2812_set_rgb(0, 0, 0, 255);
}

esp_err_t ws2812_set_rgb(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    if (!s_channel || !s_copy_encoder) return ESP_ERR_INVALID_STATE;

    uint8_t grb[3] = {
        (uint8_t)(((uint16_t)g * brightness) / 255),
        (uint8_t)(((uint16_t)r * brightness) / 255),
        (uint8_t)(((uint16_t)b * brightness) / 255),
    };

    rmt_symbol_word_t symbols[WS2812_SYMBOLS] = {0};
    size_t out = 0;
    for (size_t byte = 0; byte < 3; ++byte) {
        for (int bit = 7; bit >= 0; --bit) {
            symbols[out++] = symbol_for_bit((grb[byte] >> bit) & 1U);
        }
    }

    symbols[out].level0 = 0;
    symbols[out].duration0 = 600;
    symbols[out].level1 = 0;
    symbols[out].duration1 = 1;
    out++;

    rmt_transmit_config_t tx_config = {.loop_count = 0};
    ESP_RETURN_ON_ERROR(
        rmt_transmit(s_channel, s_copy_encoder, symbols, out * sizeof(symbols[0]), &tx_config),
        TAG, "rmt_transmit");
    return rmt_tx_wait_all_done(s_channel, 20);
}
