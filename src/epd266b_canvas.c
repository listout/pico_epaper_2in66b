/*
 * SPDX-License-Identifier: MIT
 */
#include "epd266b_canvas.h"

#include <stdlib.h>
#include <string.h>

/* 5x7 ASCII font (0x20..0x7E), column-major, LSB = top row. */
/* clang-format off */
static const uint8_t font5x7[95][5] = {
	{ 0x00, 0x00, 0x00, 0x00, 0x00 }, /* space */
	{ 0x00, 0x00, 0x5F, 0x00, 0x00 }, /* ! */
	{ 0x00, 0x07, 0x00, 0x07, 0x00 }, /* " */
	{ 0x14, 0x7F, 0x14, 0x7F, 0x14 }, /* # */
	{ 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, /* $ */
	{ 0x23, 0x13, 0x08, 0x64, 0x62 }, /* % */
	{ 0x36, 0x49, 0x55, 0x22, 0x50 }, /* & */
	{ 0x00, 0x05, 0x03, 0x00, 0x00 }, /* ' */
	{ 0x00, 0x1C, 0x22, 0x41, 0x00 }, /* ( */
	{ 0x00, 0x41, 0x22, 0x1C, 0x00 }, /* ) */
	{ 0x08, 0x2A, 0x1C, 0x2A, 0x08 }, /* * */
	{ 0x08, 0x08, 0x3E, 0x08, 0x08 }, /* + */
	{ 0x00, 0x50, 0x30, 0x00, 0x00 }, /* , */
	{ 0x08, 0x08, 0x08, 0x08, 0x08 }, /* - */
	{ 0x00, 0x60, 0x60, 0x00, 0x00 }, /* . */
	{ 0x20, 0x10, 0x08, 0x04, 0x02 }, /* / */
	{ 0x3E, 0x51, 0x49, 0x45, 0x3E }, /* 0 */
	{ 0x00, 0x42, 0x7F, 0x40, 0x00 }, /* 1 */
	{ 0x42, 0x61, 0x51, 0x49, 0x46 }, /* 2 */
	{ 0x21, 0x41, 0x45, 0x4B, 0x31 }, /* 3 */
	{ 0x18, 0x14, 0x12, 0x7F, 0x10 }, /* 4 */
	{ 0x27, 0x45, 0x45, 0x45, 0x39 }, /* 5 */
	{ 0x3C, 0x4A, 0x49, 0x49, 0x30 }, /* 6 */
	{ 0x01, 0x71, 0x09, 0x05, 0x03 }, /* 7 */
	{ 0x36, 0x49, 0x49, 0x49, 0x36 }, /* 8 */
	{ 0x06, 0x49, 0x49, 0x29, 0x1E }, /* 9 */
	{ 0x00, 0x36, 0x36, 0x00, 0x00 }, /* : */
	{ 0x00, 0x56, 0x36, 0x00, 0x00 }, /* ; */
	{ 0x08, 0x14, 0x22, 0x41, 0x00 }, /* < */
	{ 0x14, 0x14, 0x14, 0x14, 0x14 }, /* = */
	{ 0x00, 0x41, 0x22, 0x14, 0x08 }, /* > */
	{ 0x02, 0x01, 0x51, 0x09, 0x06 }, /* ? */
	{ 0x32, 0x49, 0x79, 0x41, 0x3E }, /* @ */
	{ 0x7E, 0x11, 0x11, 0x11, 0x7E }, /* A */
	{ 0x7F, 0x49, 0x49, 0x49, 0x36 }, /* B */
	{ 0x3E, 0x41, 0x41, 0x41, 0x22 }, /* C */
	{ 0x7F, 0x41, 0x41, 0x22, 0x1C }, /* D */
	{ 0x7F, 0x49, 0x49, 0x49, 0x41 }, /* E */
	{ 0x7F, 0x09, 0x09, 0x01, 0x01 }, /* F */
	{ 0x3E, 0x41, 0x41, 0x51, 0x32 }, /* G */
	{ 0x7F, 0x08, 0x08, 0x08, 0x7F }, /* H */
	{ 0x00, 0x41, 0x7F, 0x41, 0x00 }, /* I */
	{ 0x20, 0x40, 0x41, 0x3F, 0x01 }, /* J */
	{ 0x7F, 0x08, 0x14, 0x22, 0x41 }, /* K */
	{ 0x7F, 0x40, 0x40, 0x40, 0x40 }, /* L */
	{ 0x7F, 0x02, 0x04, 0x02, 0x7F }, /* M */
	{ 0x7F, 0x04, 0x08, 0x10, 0x7F }, /* N */
	{ 0x3E, 0x41, 0x41, 0x41, 0x3E }, /* O */
	{ 0x7F, 0x09, 0x09, 0x09, 0x06 }, /* P */
	{ 0x3E, 0x41, 0x51, 0x21, 0x5E }, /* Q */
	{ 0x7F, 0x09, 0x19, 0x29, 0x46 }, /* R */
	{ 0x46, 0x49, 0x49, 0x49, 0x31 }, /* S */
	{ 0x01, 0x01, 0x7F, 0x01, 0x01 }, /* T */
	{ 0x3F, 0x40, 0x40, 0x40, 0x3F }, /* U */
	{ 0x1F, 0x20, 0x40, 0x20, 0x1F }, /* V */
	{ 0x7F, 0x20, 0x18, 0x20, 0x7F }, /* W */
	{ 0x63, 0x14, 0x08, 0x14, 0x63 }, /* X */
	{ 0x03, 0x04, 0x78, 0x04, 0x03 }, /* Y */
	{ 0x61, 0x51, 0x49, 0x45, 0x43 }, /* Z */
	{ 0x00, 0x7F, 0x41, 0x41, 0x00 }, /* [ */
	{ 0x02, 0x04, 0x08, 0x10, 0x20 }, /* \ */
	{ 0x00, 0x41, 0x41, 0x7F, 0x00 }, /* ] */
	{ 0x04, 0x02, 0x01, 0x02, 0x04 }, /* ^ */
	{ 0x40, 0x40, 0x40, 0x40, 0x40 }, /* _ */
	{ 0x00, 0x01, 0x02, 0x04, 0x00 }, /* ` */
	{ 0x20, 0x54, 0x54, 0x54, 0x78 }, /* a */
	{ 0x7F, 0x48, 0x44, 0x44, 0x38 }, /* b */
	{ 0x38, 0x44, 0x44, 0x44, 0x20 }, /* c */
	{ 0x38, 0x44, 0x44, 0x48, 0x7F }, /* d */
	{ 0x38, 0x54, 0x54, 0x54, 0x18 }, /* e */
	{ 0x08, 0x7E, 0x09, 0x01, 0x02 }, /* f */
	{ 0x08, 0x14, 0x54, 0x54, 0x3C }, /* g */
	{ 0x7F, 0x08, 0x04, 0x04, 0x78 }, /* h */
	{ 0x00, 0x44, 0x7D, 0x40, 0x00 }, /* i */
	{ 0x20, 0x40, 0x44, 0x3D, 0x00 }, /* j */
	{ 0x00, 0x7F, 0x10, 0x28, 0x44 }, /* k */
	{ 0x00, 0x41, 0x7F, 0x40, 0x00 }, /* l */
	{ 0x7C, 0x04, 0x18, 0x04, 0x78 }, /* m */
	{ 0x7C, 0x08, 0x04, 0x04, 0x78 }, /* n */
	{ 0x38, 0x44, 0x44, 0x44, 0x38 }, /* o */
	{ 0x7C, 0x14, 0x14, 0x14, 0x08 }, /* p */
	{ 0x08, 0x14, 0x14, 0x18, 0x7C }, /* q */
	{ 0x7C, 0x08, 0x04, 0x04, 0x08 }, /* r */
	{ 0x48, 0x54, 0x54, 0x54, 0x20 }, /* s */
	{ 0x04, 0x3F, 0x44, 0x40, 0x20 }, /* t */
	{ 0x3C, 0x40, 0x40, 0x20, 0x7C }, /* u */
	{ 0x1C, 0x20, 0x40, 0x20, 0x1C }, /* v */
	{ 0x3C, 0x40, 0x30, 0x40, 0x3C }, /* w */
	{ 0x44, 0x28, 0x10, 0x28, 0x44 }, /* x */
	{ 0x0C, 0x50, 0x50, 0x50, 0x3C }, /* y */
	{ 0x44, 0x64, 0x54, 0x4C, 0x44 }, /* z */
	{ 0x00, 0x08, 0x36, 0x41, 0x00 }, /* { */
	{ 0x00, 0x00, 0x7F, 0x00, 0x00 }, /* | */
	{ 0x00, 0x41, 0x36, 0x08, 0x00 }, /* } */
	{ 0x08, 0x04, 0x08, 0x10, 0x08 }, /* ~ */
};
/* clang-format on */

void epd266b_canvas_init(epd266b_canvas_t *c, epd266b_rotation_t rotation)
{
	c->rotation = rotation;
	bool landscape =
		(rotation == EPD266B_ROT_90 || rotation == EPD266B_ROT_270);
	c->width = landscape ? EPD266B_HEIGHT : EPD266B_WIDTH;
	c->height = landscape ? EPD266B_WIDTH : EPD266B_HEIGHT;
	epd266b_canvas_fill(c, EPD266B_WHITE);
}

void epd266b_canvas_fill(epd266b_canvas_t *c, epd266b_color_t color)
{
	memset(c->black, color == EPD266B_BLACK ? 0x00 : 0xFF,
	       sizeof(c->black));
	memset(c->red, color == EPD266B_RED ? 0x00 : 0xFF, sizeof(c->red));
}

bool epd266b_canvas_has_red(const epd266b_canvas_t *c)
{
	for (size_t i = 0; i < sizeof(c->red); i++) {
		if (c->red[i] != 0xFF) {
			return true;
		}
	}
	return false;
}

void epd266b_draw_pixel(epd266b_canvas_t *c, int x, int y,
			epd266b_color_t color)
{
	if (x < 0 || y < 0 || x >= c->width || y >= c->height) {
		return;
	}
	int px, py; /* native panel coordinates */
	switch (c->rotation) {
	default:
	case EPD266B_ROT_0:
		px = x;
		py = y;
		break;
	case EPD266B_ROT_90:
		px = EPD266B_WIDTH - 1 - y;
		py = x;
		break;
	case EPD266B_ROT_180:
		px = EPD266B_WIDTH - 1 - x;
		py = EPD266B_HEIGHT - 1 - y;
		break;
	case EPD266B_ROT_270:
		px = y;
		py = EPD266B_HEIGHT - 1 - x;
		break;
	}
	size_t idx = (size_t)py * EPD266B_WIDTH_BYTES + px / 8;
	uint8_t mask = 0x80 >> (px & 7);
	/* Exactly one colour per pixel: clear both layers, then set one. */
	c->black[idx] |= mask;
	c->red[idx] |= mask;
	if (color == EPD266B_BLACK) {
		c->black[idx] &= ~mask;
	} else if (color == EPD266B_RED) {
		c->red[idx] &= ~mask;
	}
}

void epd266b_draw_line(epd266b_canvas_t *c, int x0, int y0, int x1, int y1,
		       epd266b_color_t color)
{
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	for (;;) {
		epd266b_draw_pixel(c, x0, y0, color);
		if (x0 == x1 && y0 == y1) {
			break;
		}
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

void epd266b_draw_rect(epd266b_canvas_t *c, int x, int y, int w, int h,
		       epd266b_color_t color, bool filled)
{
	if (w <= 0 || h <= 0) {
		return;
	}
	if (filled) {
		for (int j = y; j < y + h; j++) {
			for (int i = x; i < x + w; i++) {
				epd266b_draw_pixel(c, i, j, color);
			}
		}
		return;
	}
	epd266b_draw_line(c, x, y, x + w - 1, y, color);
	epd266b_draw_line(c, x, y + h - 1, x + w - 1, y + h - 1, color);
	epd266b_draw_line(c, x, y, x, y + h - 1, color);
	epd266b_draw_line(c, x + w - 1, y, x + w - 1, y + h - 1, color);
}

void epd266b_draw_circle(epd266b_canvas_t *c, int cx, int cy, int r,
			 epd266b_color_t color, bool filled)
{
	int x = r, y = 0, err = 1 - r;
	while (x >= y) {
		if (filled) {
			epd266b_draw_line(c, cx - x, cy + y, cx + x, cy + y,
					  color);
			epd266b_draw_line(c, cx - x, cy - y, cx + x, cy - y,
					  color);
			epd266b_draw_line(c, cx - y, cy + x, cx + y, cy + x,
					  color);
			epd266b_draw_line(c, cx - y, cy - x, cx + y, cy - x,
					  color);
		} else {
			epd266b_draw_pixel(c, cx + x, cy + y, color);
			epd266b_draw_pixel(c, cx - x, cy + y, color);
			epd266b_draw_pixel(c, cx + x, cy - y, color);
			epd266b_draw_pixel(c, cx - x, cy - y, color);
			epd266b_draw_pixel(c, cx + y, cy + x, color);
			epd266b_draw_pixel(c, cx - y, cy + x, color);
			epd266b_draw_pixel(c, cx + y, cy - x, color);
			epd266b_draw_pixel(c, cx - y, cy - x, color);
		}
		y++;
		if (err < 0) {
			err += 2 * y + 1;
		} else {
			x--;
			err += 2 * (y - x) + 1;
		}
	}
}

static void draw_char(epd266b_canvas_t *c, int x, int y, unsigned char ch,
		      int scale, epd266b_color_t fg, epd266b_color_t bg)
{
	if (ch < 0x20 || ch > 0x7E) {
		ch = '?';
	}
	const uint8_t *glyph = font5x7[ch - 0x20];
	for (int col = 0; col < EPD266B_FONT_W; col++) {
		uint8_t bits = col < 5 ? glyph[col] : 0x00;
		for (int row = 0; row < EPD266B_FONT_H; row++) {
			epd266b_color_t color = ((bits >> row) & 1) ? fg : bg;
			if (scale == 1) {
				epd266b_draw_pixel(c, x + col, y + row, color);
			} else {
				epd266b_draw_rect(c, x + col * scale,
						  y + row * scale, scale, scale,
						  color, true);
			}
		}
	}
}

int epd266b_draw_text(epd266b_canvas_t *c, int x, int y, const char *text,
		      int scale, epd266b_color_t fg, epd266b_color_t bg)
{
	if (scale < 1) {
		scale = 1;
	}
	int x0 = x;
	for (const char *s = text; *s; s++) {
		if (*s == '\n') {
			x = x0;
			y += EPD266B_FONT_H * scale;
			continue;
		}
		draw_char(c, x, y, (unsigned char)*s, scale, fg, bg);
		x += EPD266B_FONT_W * scale;
	}
	return x;
}

int epd266b_draw_text_wrapped(epd266b_canvas_t *c, int x, int y, int w, int h,
			      const char *text, int scale, epd266b_color_t fg,
			      epd266b_color_t bg)
{
	if (scale < 1) {
		scale = 1;
	}
	char line[64];
	int cols = w / (EPD266B_FONT_W * scale);
	int rows = h / (EPD266B_FONT_H * scale);
	if (cols > (int)sizeof(line) - 1) {
		cols = sizeof(line) - 1;
	}
	if (cols < 1) {
		return 0;
	}

	const char *s = text;
	int row = 0;
	for (; *s && row < rows; row++) {
		int n = 0, last_space = -1;
		const char *p = s;
		while (*p && *p != '\n' && n < cols) {
			if (*p == ' ') {
				last_space = n;
			}
			n++;
			p++;
		}
		/* Line full mid-word: break at the last space. */
		int take = n;
		if (*p && *p != '\n' && *p != ' ' && last_space > 0) {
			take = last_space;
		}
		memcpy(line, s, take);
		line[take] = '\0';
		epd266b_draw_text(c, x, y + row * EPD266B_FONT_H * scale, line,
				  scale, fg, bg);

		s += take;
		if (*s == ' ' || *s == '\n') {
			s++; /* swallow the character we broke on */
		}
	}
	return row;
}

esp_err_t epd266b_show_canvas(epd266b_handle_t handle,
			      const epd266b_canvas_t *c, bool fast)
{
	if (!c) {
		return ESP_ERR_INVALID_ARG;
	}
	if (fast && !epd266b_canvas_has_red(c)) {
		return epd266b_display_fast(handle, c->black);
	}
	return epd266b_display(handle, c->black, c->red);
}
