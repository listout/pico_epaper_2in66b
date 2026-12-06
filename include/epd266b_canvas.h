/*
 * SPDX-License-Identifier: MIT
 *
 * In-memory drawing for the Pico-ePaper-2.66-B: draw into a canvas with
 * rotation, then send it with epd266b_show_canvas().
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "epd266b.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Built-in font cell size at scale 1 (5x7 glyph + 1 px spacing). */
#define EPD266B_FONT_W 6
#define EPD266B_FONT_H 8

typedef enum {
    EPD266B_BLACK = 0,
    EPD266B_WHITE = 1,
    EPD266B_RED   = 2,
} epd266b_color_t;

typedef enum {
    EPD266B_ROT_0 = 0,   /**< portrait  152 x 296 */
    EPD266B_ROT_90,      /**< landscape 296 x 152 */
    EPD266B_ROT_180,     /**< portrait, upside down */
    EPD266B_ROT_270,     /**< landscape, upside down */
} epd266b_rotation_t;

/** ~11 KB: declare it static or allocate it, don't put it on a task stack. */
typedef struct {
    uint8_t black[EPD266B_BUF_SIZE];
    uint8_t red[EPD266B_BUF_SIZE];
    epd266b_rotation_t rotation;
    int width;    /**< logical width after rotation */
    int height;   /**< logical height after rotation */
} epd266b_canvas_t;

/** Set rotation and fill with white. */
void epd266b_canvas_init(epd266b_canvas_t *c, epd266b_rotation_t rotation);
void epd266b_canvas_fill(epd266b_canvas_t *c, epd266b_color_t color);
bool epd266b_canvas_has_red(const epd266b_canvas_t *c);

/** Coordinates are logical (after rotation); out-of-range pixels are clipped. */
void epd266b_draw_pixel(epd266b_canvas_t *c, int x, int y, epd266b_color_t color);
void epd266b_draw_line(epd266b_canvas_t *c, int x0, int y0, int x1, int y1, epd266b_color_t color);
void epd266b_draw_rect(epd266b_canvas_t *c, int x, int y, int w, int h,
                       epd266b_color_t color, bool filled);
void epd266b_draw_circle(epd266b_canvas_t *c, int cx, int cy, int r,
                         epd266b_color_t color, bool filled);

/**
 * Draw text with the built-in 5x7 ASCII font. `scale` multiplies the size
 * (1 = 6x8 px per character). '\n' starts a new line at `x`.
 * @return x position after the last character drawn.
 */
int epd266b_draw_text(epd266b_canvas_t *c, int x, int y, const char *text, int scale,
                      epd266b_color_t fg, epd266b_color_t bg);

/**
 * Draw text word-wrapped inside the box (x, y, w, h). Handles '\n'; text that
 * does not fit is cut off.
 * @return number of lines drawn.
 */
int epd266b_draw_text_wrapped(epd266b_canvas_t *c, int x, int y, int w, int h,
                              const char *text, int scale,
                              epd266b_color_t fg, epd266b_color_t bg);

/**
 * Send the canvas to the panel. With fast = true and no red on the canvas,
 * uses epd266b_display_fast() (needs config.fast_mode); otherwise a full
 * refresh with both colours.
 */
esp_err_t epd266b_show_canvas(epd266b_handle_t handle, const epd266b_canvas_t *c, bool fast);

#ifdef __cplusplus
}
#endif
