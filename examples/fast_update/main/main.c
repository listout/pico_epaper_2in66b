/*
 * SPDX-License-Identifier: MIT
 *
 * Pico-ePaper-2.66-B fast update example (EXPERIMENTAL fast mode).
 * Shows a counter that updates in ~1 s without flashing. Every 10th update
 * is automatically a full refresh to clear ghosting. See the README for the
 * trade-offs before using fast mode in a real product.
 */
#include <stdarg.h>
#include <stdio.h>
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "epd266b.h"
#include "epd266b_canvas.h"

static const char *TAG = "example";

static epd266b_canvas_t canvas;

/* printf-style helper: clear the canvas, draw wrapped text, show it. */
static esp_err_t show_text(epd266b_handle_t epd, bool fast, int scale, const char *fmt, ...)
{
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);

    epd266b_canvas_fill(&canvas, EPD266B_WHITE);
    epd266b_draw_text_wrapped(&canvas, 4, 4, canvas.width - 8, canvas.height - 8,
                              text, scale, EPD266B_BLACK, EPD266B_WHITE);
    return epd266b_show_canvas(epd, &canvas, fast);
}

void app_main(void)
{
    const epd266b_config_t config = {
        .spi_host = SPI2_HOST,
        .pin_mosi = CONFIG_EXAMPLE_PIN_MOSI,
        .pin_sclk = CONFIG_EXAMPLE_PIN_SCLK,
        .pin_cs   = CONFIG_EXAMPLE_PIN_CS,
        .pin_dc   = CONFIG_EXAMPLE_PIN_DC,
        .pin_rst  = CONFIG_EXAMPLE_PIN_RST,
        .pin_busy = CONFIG_EXAMPLE_PIN_BUSY,
        .fast_mode = true,          /* EXPERIMENTAL */
        .fast_frames = 40,          /* raise if text is faint, lower if smeared */
        .fast_full_every = 10,
    };
    epd266b_handle_t epd;
    ESP_ERROR_CHECK(epd266b_new(&config, &epd));
    epd266b_canvas_init(&canvas, EPD266B_ROT_90);

    /* The first update is always a full refresh (~20 s). */
    ESP_LOGI(TAG, "first update is a full refresh (~20 s)...");
    for (int i = 0; i <= 20; i++) {
        ESP_ERROR_CHECK(show_text(epd, true, 3, "Count: %d\nfast mode", i));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }

    /* Finish with a clean full refresh. */
    ESP_ERROR_CHECK(show_text(epd, false, 3, "Done!"));
    ESP_ERROR_CHECK(epd266b_del(epd));
}
