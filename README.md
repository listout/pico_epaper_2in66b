# Pico-ePaper-2.66-B driver for ESP-IDF

An ESP-IDF component for the **Waveshare Pico-ePaper-2.66-B**: a 2.66" 152×296 e-paper display that shows **black, white and red**, with an SSD1680 controller.

The module is built for the Raspberry Pi Pico, but its pins are ordinary SPI. This driver lets you use it from any ESP32-family chip.

- Full-colour refresh (black/white/red) using the panel's built-in waveform
- **Experimental** fast black/white update: about 1 s, no flashing (see [Fast mode](#fast-mode-experimental))
- Puts the panel to sleep after every refresh and wakes it automatically
- Drawing helpers: 4 rotations, pixels, lines, rectangles, circles, scalable 5×7 text with word wrap
- Handle-based API configured with a struct, so no menuconfig is needed and the SPI bus can be shared

> This driver is for the **-B (red)** version only. The black/white Pico-ePaper-2.66 uses different refresh settings and isn't supported.

## Hardware

### Module pins

The module has the Raspberry Pi Pico's 40-pin layout. Only 8 pins are used:

| Module pin | Pico label | Function |
|---|---|---|
| 11 | GP8  | DC |
| 12 | GP9  | CS |
| 14 | GP10 | CLK |
| 15 | GP11 | DIN (MOSI) |
| 16 | GP12 | RST |
| 17 | GP13 | BUSY |
| 39 | VSYS | Power (3.3 V) |
| 13 / 38 | GND | Ground |

Find pins by the labels printed on the board. The header is mirrored when viewed from the back.

### Example wiring

Tested on an ESP32-C6-DevKitC-1:

| Module | ESP32-C6 | ESP32 | ESP32-S3 |
|---|---|---|---|
| DIN  | GPIO 18 | GPIO 23 | GPIO 11 |
| CLK  | GPIO 19 | GPIO 18 | GPIO 12 |
| CS   | GPIO 20 | GPIO 5  | GPIO 10 |
| DC   | GPIO 21 | GPIO 17 | GPIO 9  |
| RST  | GPIO 22 | GPIO 16 | GPIO 8  |
| BUSY | GPIO 23 | GPIO 4  | GPIO 7  |
| VSYS | 3V3 | 3V3 | 3V3 |
| GND  | GND | GND | GND |

Any free GPIOs work. Avoid strapping pins, the USB pins and the console UART pins (on the C6 the console is on GPIO 16/17).

## Installation

Add the driver to your project's `main/idf_component.yml`:

```yaml
dependencies:
  pico_epaper_2in66b:
    git: https://github.com/listout/pico_epaper_2in66b.git
```

Or copy this repository into your project's `components/pico_epaper_2in66b/` folder.

Requires ESP-IDF 5.3 or newer.

## Quick start

```c
#include "epd266b.h"
#include "epd266b_canvas.h"

static epd266b_canvas_t canvas;   // ~11 KB: keep it static, not on the stack

void app_main(void)
{
    const epd266b_config_t config = {
        .spi_host = SPI2_HOST,
        .pin_mosi = 18, .pin_sclk = 19, .pin_cs = 20,
        .pin_dc = 21, .pin_rst = 22, .pin_busy = 23,
    };
    epd266b_handle_t epd;
    ESP_ERROR_CHECK(epd266b_new(&config, &epd));

    epd266b_canvas_init(&canvas, EPD266B_ROT_90);           // landscape 296x152
    epd266b_draw_text(&canvas, 8, 8, "Hello!", 3, EPD266B_BLACK, EPD266B_WHITE);
    epd266b_draw_text(&canvas, 8, 40, "in red", 2, EPD266B_RED, EPD266B_WHITE);

    ESP_ERROR_CHECK(epd266b_show_canvas(epd, &canvas, false));  // ~20 s full refresh
}
```

## API overview

### Driver (`epd266b.h`)

| Function | Description |
|---|---|
| `epd266b_new(&config, &handle)` | Set up SPI and GPIO and initialise the panel. Doesn't refresh it. |
| `epd266b_display(h, black, red)` | Full refresh with raw buffers. `NULL` means all white / no red. |
| `epd266b_display_fast(h, black)` | Experimental fast black/white update. |
| `epd266b_clear(h)` | Full refresh to white. |
| `epd266b_sleep(h)` | Sleep now. Display calls already sleep automatically. |
| `epd266b_del(h)` | Sleep, then release SPI and memory. |

Buffers are 1 bit per pixel in native portrait orientation (`EPD266B_BUF_SIZE` bytes). In both layers, `0` means ink (black or red).

### Drawing (`epd266b_canvas.h`)

| Function | Description |
|---|---|
| `epd266b_canvas_init(c, rotation)` | Set rotation and clear to white. |
| `epd266b_canvas_fill(c, color)` | Fill with a colour. |
| `epd266b_draw_pixel / _line / _rect / _circle` | Basic shapes; `_rect` and `_circle` can be filled. |
| `epd266b_draw_text(c, x, y, text, scale, fg, bg)` | Text; `'\n'` starts a new line. |
| `epd266b_draw_text_wrapped(c, x, y, w, h, text, scale, fg, bg)` | Word-wrapped text inside a box. |
| `epd266b_show_canvas(h, c, fast)` | Send the canvas. Uses a full refresh if it contains red. |

Colours: `EPD266B_BLACK`, `EPD266B_WHITE`, `EPD266B_RED`.

Text size at scale 1 is 6×8 px per character. In landscape that gives 48×18 characters at scale 1, 24×9 at scale 2 and 16×6 at scale 3.

## Refresh times

| Mode | Time | Flashing | Colours |
|---|---|---|---|
| Full (`epd266b_display`) | ~20 s, longer in the cold | yes | black, white, red |
| Fast (`epd266b_display_fast`) | ~1 s | no | black, white |

The long, flashing full refresh is normal for tri-colour e-paper. The red particles are slow, and the panel's waveform shakes every pixel to remove ghosting. Waveshare recommends not doing full refreshes more often than every few minutes.

## Fast mode (experimental)

The panel has no official fast or partial refresh. With `fast_mode = true` the driver loads its own short waveform that drives only the black and white particles:

```c
epd266b_config_t config = {
    /* pins ... */
    .fast_mode = true,
    .fast_frames = 40,      // drive length: raise if text is faint, lower if smeared
    .fast_full_every = 10,  // full refresh after this many fast ones
};
...
epd266b_show_canvas(epd, &canvas, true);   // or epd266b_display_fast(epd, buf)
```

Built-in rules:
- The first update after `epd266b_new()` is always a full refresh.
- Every `fast_full_every` fast updates trigger a full refresh, which clears ghosting.
- `epd266b_show_canvas()` uses a full refresh whenever the canvas contains red.

Trade-offs:
- A faint ghost of the previous image can remain until the next full refresh.
- Red can't be drawn, and red already on screen may fade.
- This isn't a manufacturer-supported mode. Frequent use over long periods may shorten the panel's life.

The waveform's voltages and timing are based on Waveshare's SSD1680 partial-refresh table. It was tuned on real hardware (40 frames).

## Examples

| Example | Shows |
|---|---|
| [`examples/basic`](examples/basic) | Text, shapes and red with a full refresh |
| [`examples/fast_update`](examples/fast_update) | A counter using fast mode |

```sh
cd examples/basic
idf.py set-target esp32c6
idf.py menuconfig        # "Example: Pico-ePaper-2.66-B wiring" to change pins
idf.py -p /dev/ttyUSB0 flash monitor
```

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| `panel did not respond to reset - check the RST wire` | RST isn't connected. The panel can only wake from sleep through a hardware reset. |
| `timeout waiting for BUSY (full refresh)` | Power or the BUSY wire. A full refresh normally takes ~20 s. |
| Whole screen red | Wrong driver or panel: this driver is for the -B version only. |
| Image shifted or garbled | Check the DIN/CLK/CS/DC wiring and keep the wires short. |

Set the log level of the `epd266b` tag to `DEBUG` to see how long each refresh takes.

## Credits

- The fast-mode waveform's voltages and timing come from Waveshare's e-Paper sample code.
- The 5×7 font is the widely used classic ASCII LCD font.

## License

[MIT](LICENSE)
