/*
 * SPDX-License-Identifier: MIT
 *
 * Pico-ePaper-2.66-B basic example: draws text, shapes and red, using the
 * normal (manufacturer) full refresh. Set the pins in
 * `idf.py menuconfig` -> "Example: Pico-ePaper-2.66-B wiring".
 */
#include "esp_err.h"
#include "esp_log.h"
#include "epd266b.h"
#include "epd266b_canvas.h"

static const char *TAG = "example";

static epd266b_canvas_t canvas;  /* ~11 KB, keep it off the stack */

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
    };
    epd266b_handle_t epd;
    ESP_ERROR_CHECK(epd266b_new(&config, &epd));

    epd266b_canvas_init(&canvas, EPD266B_ROT_90);  /* landscape, 296 x 152 */

    epd266b_draw_rect(&canvas, 0, 0, canvas.width, 26, EPD266B_RED, true);
    epd266b_draw_text(&canvas, 8, 5, "Pico-ePaper 2.66-B", 2, EPD266B_WHITE, EPD266B_RED);

    epd266b_draw_text_wrapped(&canvas, 8, 36, 200, 80,
                              "Long text wraps inside its box by itself.\nNew lines work too.",
                              2, EPD266B_BLACK, EPD266B_WHITE);
    epd266b_draw_text(&canvas, 8, 128, "Red text", 2, EPD266B_RED, EPD266B_WHITE);

    epd266b_draw_circle(&canvas, 255, 90, 30, EPD266B_BLACK, true);
    epd266b_draw_circle(&canvas, 255, 90, 15, EPD266B_RED, true);

    ESP_LOGI(TAG, "refreshing (~20 s)...");
    ESP_ERROR_CHECK(epd266b_show_canvas(epd, &canvas, false));
    ESP_LOGI(TAG, "done; panel is asleep");
}
