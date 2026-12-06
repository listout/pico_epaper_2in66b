/*
 * SPDX-License-Identifier: MIT
 */
#include "epd266b.h"

#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "epd266b";

#define DEFAULT_SPI_HZ          4000000
#define DEFAULT_BUSY_TIMEOUT_MS 40000
#define DEFAULT_FAST_FRAMES     40
#define DEFAULT_FAST_FULL_EVERY 10
#define RESET_TIMEOUT_MS        2000
#define SPI_CHUNK               4096

/* SSD1680 commands */
#define CMD_DRIVER_OUTPUT     0x01
#define CMD_GATE_VOLTAGE      0x03
#define CMD_SOURCE_VOLTAGE    0x04
#define CMD_DEEP_SLEEP        0x10
#define CMD_DATA_ENTRY_MODE   0x11
#define CMD_SW_RESET          0x12
#define CMD_TEMP_SENSOR       0x18
#define CMD_MASTER_ACTIVATE   0x20
#define CMD_UPDATE_CTRL1      0x21
#define CMD_UPDATE_CTRL2      0x22
#define CMD_WRITE_RAM_BW      0x24
#define CMD_WRITE_RAM_RED     0x26
#define CMD_WRITE_VCOM        0x2C
#define CMD_WRITE_LUT         0x32
#define CMD_END_OPTION        0x3F
#define CMD_BORDER_WAVEFORM   0x3C
#define CMD_RAM_X_RANGE       0x44
#define CMD_RAM_Y_RANGE       0x45
#define CMD_RAM_X_COUNTER     0x4E
#define CMD_RAM_Y_COUNTER     0x4F

/* Display Update Control 2 sequences */
#define UPDATE_FULL  0xF7  /* clock+analog on, load temp + OTP LUT, display mode 1, power off */
#define UPDATE_LUT   0xCF  /* clock+analog on, display mode 2 with the LUT we loaded, power off */

struct epd266b_t {
    epd266b_config_t cfg;
    spi_device_handle_t spi;
    bool owns_bus;
    bool awake;
    bool screen_known;   /* a full refresh happened since epd266b_new() */
    int fast_count;
};

/*
 * EXPERIMENTAL fast black/white waveform.
 *
 * Voltages and frame timing are taken from Waveshare's SSD1680 partial-refresh
 * LUT (2.9" V2 sample code). Unlike that LUT, every pixel is driven straight to
 * its target (new black -> VSH1, new white -> VSL) regardless of the old
 * image: the old/new comparison did not erase old content on this tri-colour
 * panel. Tuned on real hardware: 40 drive frames gives dark text with a
 * barely visible ghost.
 *
 * Layout: VS for LUT0-4 x 12 groups (60), timing 12 groups x 7 (84),
 * frame rate (6), XON (3), then EOPT, VGH, VSH1, VSH2, VSL, VCOM.
 * LUTn is selected per pixel by (red/old RAM bit, B/W RAM bit).
 */
static const uint8_t s_fast_lut[159] = {
    0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* LUT0 -> black */
    0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* LUT1 -> white */
    0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* LUT2 -> black */
    0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* LUT3 -> white */
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, /* LUT4 (VCOM) */
    0x28,0x00,0x00,0x00,0x00,0x00,0x00,  /* group 0: drive frames (set at runtime) */
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,  /* group 1: settle */
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,  /* group 2: settle */
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x22,0x22,0x22,0x22,0x22,0x22,      /* frame rate */
    0x00,0x00,0x00,                     /* XON */
    0x22,                               /* EOPT */
    0x17,                               /* VGH */
    0x41,0xB0,0x32,                     /* VSH1, VSH2, VSL */
    0x36,                               /* VCOM */
};
#define FAST_LUT_LEN          153
#define FAST_LUT_FRAMES_INDEX 60

/* ---------------------------------------------------------------- SPI --- */

static esp_err_t spi_send(epd266b_handle_t h, const uint8_t *data, size_t len, int dc)
{
    gpio_set_level(h->cfg.pin_dc, dc);
    while (len > 0) {
        size_t n = len > SPI_CHUNK ? SPI_CHUNK : len;
        spi_transaction_t t = {
            .length = n * 8,
            .tx_buffer = data,
        };
        ESP_RETURN_ON_ERROR(spi_device_polling_transmit(h->spi, &t), TAG, "spi tx");
        data += n;
        len -= n;
    }
    return ESP_OK;
}

static esp_err_t send_cmd(epd266b_handle_t h, uint8_t cmd)
{
    return spi_send(h, &cmd, 1, 0);
}

static esp_err_t send_data(epd266b_handle_t h, const uint8_t *data, size_t len)
{
    return spi_send(h, data, len, 1);
}

static esp_err_t cmd_with(epd266b_handle_t h, uint8_t cmd, const uint8_t *data, size_t len)
{
    ESP_RETURN_ON_ERROR(send_cmd(h, cmd), TAG, "cmd 0x%02x", cmd);
    return len ? send_data(h, data, len) : ESP_OK;
}

#define CMD(h, c, ...) cmd_with((h), (c), (const uint8_t[]){__VA_ARGS__}, \
                                sizeof((const uint8_t[]){__VA_ARGS__}))

/* -------------------------------------------------------- panel control --- */

/* BUSY is high while the controller is working. */
static esp_err_t wait_busy(epd266b_handle_t h, const char *what, uint32_t timeout_ms)
{
    TickType_t start = xTaskGetTickCount();
    while (gpio_get_level(h->cfg.pin_busy) == 1) {
        if ((xTaskGetTickCount() - start) > pdMS_TO_TICKS(timeout_ms)) {
            ESP_LOGE(TAG, "timeout waiting for BUSY (%s)", what);
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ESP_LOGD(TAG, "%s took %lu ms", what,
             (unsigned long)pdTICKS_TO_MS(xTaskGetTickCount() - start));
    return ESP_OK;
}

static void hw_reset(epd266b_handle_t h)
{
    gpio_set_level(h->cfg.pin_rst, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(h->cfg.pin_rst, 0);
    vTaskDelay(pdMS_TO_TICKS(10));   /* SSD1680 wants >= 10 ms low */
    gpio_set_level(h->cfg.pin_rst, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
}

/* Reset + register setup. Also the only way out of deep sleep. */
static esp_err_t panel_init(epd266b_handle_t h)
{
    hw_reset(h);
    if (wait_busy(h, "reset", RESET_TIMEOUT_MS) != ESP_OK) {
        ESP_LOGE(TAG, "panel did not respond to reset - check the RST wire (GPIO %d)",
                 h->cfg.pin_rst);
        return ESP_ERR_TIMEOUT;
    }
    ESP_RETURN_ON_ERROR(send_cmd(h, CMD_SW_RESET), TAG, "sw reset");
    ESP_RETURN_ON_ERROR(wait_busy(h, "sw reset", RESET_TIMEOUT_MS), TAG, "sw reset");

    const uint16_t ymax = EPD266B_HEIGHT - 1;
    ESP_RETURN_ON_ERROR(CMD(h, CMD_DRIVER_OUTPUT, ymax & 0xFF, ymax >> 8, 0x00), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_DATA_ENTRY_MODE, 0x03), TAG, "");   /* X+, Y+ */
    ESP_RETURN_ON_ERROR(CMD(h, CMD_RAM_X_RANGE, 0x00, EPD266B_WIDTH_BYTES - 1), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_RAM_Y_RANGE, 0x00, 0x00, ymax & 0xFF, ymax >> 8), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_BORDER_WAVEFORM, 0x05), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_TEMP_SENSOR, 0x80), TAG, "");       /* internal sensor */
    /* Normal RAM content; source outputs S8..S167 (the 152 px panel is
     * offset 8 px on the controller's 176 source lines). */
    ESP_RETURN_ON_ERROR(CMD(h, CMD_UPDATE_CTRL1, 0x00, 0x80), TAG, "");
    ESP_RETURN_ON_ERROR(wait_busy(h, "init", RESET_TIMEOUT_MS), TAG, "init");
    h->awake = true;
    return ESP_OK;
}

static esp_err_t ensure_awake(epd266b_handle_t h)
{
    return h->awake ? ESP_OK : panel_init(h);
}

/* Write a full RAM plane. src == NULL writes `fill`; invert flips every bit. */
static esp_err_t write_ram(epd266b_handle_t h, uint8_t cmd, const uint8_t *src,
                           bool invert, uint8_t fill)
{
    ESP_RETURN_ON_ERROR(CMD(h, CMD_RAM_X_COUNTER, 0x00), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_RAM_Y_COUNTER, 0x00, 0x00), TAG, "");
    ESP_RETURN_ON_ERROR(send_cmd(h, cmd), TAG, "ram cmd");

    if (src && !invert) {
        return send_data(h, src, EPD266B_BUF_SIZE);
    }
    uint8_t chunk[256];
    for (size_t off = 0; off < EPD266B_BUF_SIZE; off += sizeof(chunk)) {
        size_t n = EPD266B_BUF_SIZE - off;
        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        for (size_t i = 0; i < n; i++) {
            chunk[i] = src ? (uint8_t)~src[off + i] : fill;
        }
        ESP_RETURN_ON_ERROR(send_data(h, chunk, n), TAG, "ram data");
    }
    return ESP_OK;
}

static esp_err_t run_update(epd266b_handle_t h, uint8_t sequence, const char *what)
{
    ESP_RETURN_ON_ERROR(CMD(h, CMD_UPDATE_CTRL2, sequence), TAG, "");
    ESP_RETURN_ON_ERROR(send_cmd(h, CMD_MASTER_ACTIVATE), TAG, "");
    return wait_busy(h, what, h->cfg.busy_timeout_ms);
}

static esp_err_t load_fast_lut(epd266b_handle_t h)
{
    uint8_t lut[FAST_LUT_LEN];
    memcpy(lut, s_fast_lut, sizeof(lut));
    lut[FAST_LUT_FRAMES_INDEX] = h->cfg.fast_frames;

    const uint8_t *v = &s_fast_lut[FAST_LUT_LEN];
    ESP_RETURN_ON_ERROR(cmd_with(h, CMD_WRITE_LUT, lut, sizeof(lut)), TAG, "lut");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_END_OPTION, v[0]), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_GATE_VOLTAGE, v[1]), TAG, "");
    ESP_RETURN_ON_ERROR(CMD(h, CMD_SOURCE_VOLTAGE, v[2], v[3], v[4]), TAG, "");
    return CMD(h, CMD_WRITE_VCOM, v[5]);
}

/* Sleep after every refresh, keeping the first error. */
static esp_err_t finish(epd266b_handle_t h, esp_err_t err)
{
    esp_err_t sleep_err = epd266b_sleep(h);
    return err != ESP_OK ? err : sleep_err;
}

/* ------------------------------------------------------------ public API --- */

esp_err_t epd266b_new(const epd266b_config_t *config, epd266b_handle_t *ret_handle)
{
    ESP_RETURN_ON_FALSE(config && ret_handle, ESP_ERR_INVALID_ARG, TAG, "null argument");
    ESP_RETURN_ON_FALSE(config->spi_host != SPI1_HOST, ESP_ERR_INVALID_ARG, TAG,
                        "SPI1 is used by flash; use SPI2_HOST");
    ESP_RETURN_ON_FALSE(GPIO_IS_VALID_OUTPUT_GPIO(config->pin_dc) &&
                        GPIO_IS_VALID_OUTPUT_GPIO(config->pin_rst) &&
                        GPIO_IS_VALID_OUTPUT_GPIO(config->pin_cs) &&
                        GPIO_IS_VALID_GPIO(config->pin_busy),
                        ESP_ERR_INVALID_ARG, TAG, "invalid DC/RST/CS/BUSY pin");

    epd266b_handle_t h = calloc(1, sizeof(*h));
    ESP_RETURN_ON_FALSE(h, ESP_ERR_NO_MEM, TAG, "no memory");
    h->cfg = *config;
    if (!h->cfg.spi_clock_hz) {
        h->cfg.spi_clock_hz = DEFAULT_SPI_HZ;
    }
    if (!h->cfg.busy_timeout_ms) {
        h->cfg.busy_timeout_ms = DEFAULT_BUSY_TIMEOUT_MS;
    }
    if (!h->cfg.fast_frames) {
        h->cfg.fast_frames = DEFAULT_FAST_FRAMES;
    }
    if (!h->cfg.fast_full_every) {
        h->cfg.fast_full_every = DEFAULT_FAST_FULL_EVERY;
    }

    esp_err_t ret;
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << h->cfg.pin_dc) | (1ULL << h->cfg.pin_rst),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config_t in = {
        .pin_bit_mask = 1ULL << h->cfg.pin_busy,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    ESP_GOTO_ON_ERROR(gpio_config(&out), err, TAG, "gpio out");
    ESP_GOTO_ON_ERROR(gpio_config(&in), err, TAG, "gpio in");

    if (!h->cfg.bus_already_initialized) {
        spi_bus_config_t bus = {
            .mosi_io_num = h->cfg.pin_mosi,
            .miso_io_num = -1,
            .sclk_io_num = h->cfg.pin_sclk,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = SPI_CHUNK,
        };
        ESP_GOTO_ON_ERROR(spi_bus_initialize(h->cfg.spi_host, &bus, SPI_DMA_CH_AUTO),
                          err, TAG, "spi bus");
        h->owns_bus = true;
    }

    spi_device_interface_config_t dev = {
        .clock_speed_hz = h->cfg.spi_clock_hz,
        .mode = 0,
        .spics_io_num = h->cfg.pin_cs,
        .queue_size = 1,
    };
    ESP_GOTO_ON_ERROR(spi_bus_add_device(h->cfg.spi_host, &dev, &h->spi), err, TAG, "spi device");
    ESP_GOTO_ON_ERROR(panel_init(h), err, TAG, "panel init");

    *ret_handle = h;
    return ESP_OK;

err:
    if (h->spi) {
        spi_bus_remove_device(h->spi);
    }
    if (h->owns_bus) {
        spi_bus_free(h->cfg.spi_host);
    }
    free(h);
    return ret;
}

esp_err_t epd266b_del(epd266b_handle_t h)
{
    ESP_RETURN_ON_FALSE(h, ESP_ERR_INVALID_ARG, TAG, "null handle");
    epd266b_sleep(h);
    spi_bus_remove_device(h->spi);
    if (h->owns_bus) {
        spi_bus_free(h->cfg.spi_host);
    }
    free(h);
    return ESP_OK;
}

esp_err_t epd266b_display(epd266b_handle_t h, const uint8_t *black, const uint8_t *red)
{
    ESP_RETURN_ON_FALSE(h, ESP_ERR_INVALID_ARG, TAG, "null handle");
    esp_err_t err = ensure_awake(h);
    if (err == ESP_OK) {
        err = CMD(h, CMD_BORDER_WAVEFORM, 0x05);
    }
    if (err == ESP_OK) {
        err = write_ram(h, CMD_WRITE_RAM_BW, black, false, 0xFF);
    }
    if (err == ESP_OK) {
        /* Controller red RAM: 1 = red, so invert our 0 = red buffer. */
        err = write_ram(h, CMD_WRITE_RAM_RED, red, true, 0x00);
    }
    if (err == ESP_OK) {
        err = run_update(h, UPDATE_FULL, "full refresh");
    }
    if (err == ESP_OK) {
        h->screen_known = true;
        h->fast_count = 0;
    }
    return finish(h, err);
}

esp_err_t epd266b_display_fast(epd266b_handle_t h, const uint8_t *black)
{
    ESP_RETURN_ON_FALSE(h, ESP_ERR_INVALID_ARG, TAG, "null handle");
    ESP_RETURN_ON_FALSE(h->cfg.fast_mode, ESP_ERR_NOT_SUPPORTED, TAG,
                        "enable fast_mode in epd266b_config_t");

    if (!h->screen_known || h->fast_count >= h->cfg.fast_full_every) {
        return epd266b_display(h, black, NULL);
    }

    esp_err_t err = ensure_awake(h);
    if (err == ESP_OK) {
        err = CMD(h, CMD_BORDER_WAVEFORM, 0x80);
    }
    if (err == ESP_OK) {
        err = write_ram(h, CMD_WRITE_RAM_BW, black, false, 0xFF);
    }
    if (err == ESP_OK) {
        err = load_fast_lut(h);
    }
    if (err == ESP_OK) {
        err = run_update(h, UPDATE_LUT, "fast refresh");
    }
    if (err == ESP_OK) {
        h->fast_count++;
    } else {
        h->screen_known = false;  /* force a clean full refresh next time */
    }
    return finish(h, err);
}

esp_err_t epd266b_clear(epd266b_handle_t h)
{
    return epd266b_display(h, NULL, NULL);
}

esp_err_t epd266b_sleep(epd266b_handle_t h)
{
    ESP_RETURN_ON_FALSE(h, ESP_ERR_INVALID_ARG, TAG, "null handle");
    if (!h->awake) {
        return ESP_OK;
    }
    h->awake = false;
    return CMD(h, CMD_DEEP_SLEEP, 0x01);
}
