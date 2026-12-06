/*
 * SPDX-License-Identifier: MIT
 *
 * Driver for the Waveshare Pico-ePaper-2.66-B: 2.66", 152x296 pixels,
 * black/white/red e-paper with an SSD1680 controller, for ESP-IDF.
 *
 * Image buffers
 * -------------
 * One bit per pixel, in the panel's native portrait orientation:
 * EPD266B_WIDTH_BYTES bytes per row, EPD266B_HEIGHT rows, MSB = leftmost pixel.
 *   black layer: 0 = black, 1 = white
 *   red layer:   0 = red,   1 = not red   (red wins where both are set)
 * The epd266b_canvas.h helpers build these buffers for you, with rotation.
 *
 * Power management
 * ----------------
 * The driver puts the panel into deep sleep after every refresh and wakes it
 * automatically on the next one, so you never have to manage it. Leaving an
 * e-paper panel powered for long periods can damage it.
 *
 * Thread safety: a handle must not be used from several tasks at once.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/spi_master.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EPD266B_WIDTH 152
#define EPD266B_HEIGHT 296
#define EPD266B_WIDTH_BYTES ((EPD266B_WIDTH + 7) / 8)
#define EPD266B_BUF_SIZE (EPD266B_WIDTH_BYTES * EPD266B_HEIGHT)

typedef struct {
	/* SPI peripheral, e.g. SPI2_HOST (SPI1 is used by flash). */
	spi_host_device_t spi_host;

	/* Module pins (Pico label, module header pin) */
	int pin_mosi; /* DIN  (GP11, pin 15) */
	int pin_sclk; /* CLK  (GP10, pin 14) */
	int pin_cs; /* CS   (GP9,  pin 12) */
	int pin_dc; /* DC   (GP8,  pin 11) */
	int pin_rst; /* RST  (GP12, pin 16) */
	int pin_busy; /* BUSY (GP13, pin 17) */

	/* SPI clock. 0 = 4 MHz. */
	int spi_clock_hz;

	/*
	 * Set if the app already called spi_bus_initialize() (shared SPI
	 * bus); pin_mosi/pin_sclk are then ignored.
	 */
	bool bus_already_initialized;

	/* 0 = 40000. A full refresh takes ~20 s, longer in the cold. */
	uint32_t busy_timeout_ms;

	/*
	 * EXPERIMENTAL: allow epd266b_display_fast(). Not an official panel
	 * mode; see the README for the trade-offs (ghosting, panel wear).
	 */
	bool fast_mode;

	/*
	 * Fast-update drive length. 0 = 40. Raise if text is faint or old
	 * text ghosts, lower if it smears.
	 */
	uint8_t fast_frames;

	/* Full refresh after this many fast ones (clears ghosting). 0 = 10. */
	uint8_t fast_full_every;
} epd266b_config_t;

typedef struct epd266b_t *epd266b_handle_t;

/**
 * Set up SPI/GPIO and initialise the panel. Does not refresh it, so whatever
 * was on screen stays until the first display call.
 */
esp_err_t epd266b_new(const epd266b_config_t *config,
		      epd266b_handle_t *ret_handle);

/** Put the panel to sleep, release SPI resources and free the handle. */
esp_err_t epd266b_del(epd266b_handle_t handle);

/**
 * Full refresh (~20 s, the panel flashes while it settles the colours).
 * @param black  black layer, or NULL for all white
 * @param red    red layer, or NULL for no red
 */
esp_err_t epd266b_display(epd266b_handle_t handle, const uint8_t *black,
			  const uint8_t *red);

/**
 * EXPERIMENTAL fast black/white update (~1 s, no flashing). Requires
 * config.fast_mode. Falls back to a full refresh for the first update after
 * epd266b_new() and after every `fast_full_every` fast updates. Red cannot be
 * drawn; red already on screen may fade until the next full refresh.
 * @return ESP_ERR_NOT_SUPPORTED if fast_mode is not enabled.
 */
esp_err_t epd266b_display_fast(epd266b_handle_t handle, const uint8_t *black);

/** Full refresh to all white. */
esp_err_t epd266b_clear(epd266b_handle_t handle);

/**
 * Put the panel into deep sleep now. Only needed if you created the handle
 * but will not refresh for a while; display calls sleep automatically.
 */
esp_err_t epd266b_sleep(epd266b_handle_t handle);

#ifdef __cplusplus
}
#endif
