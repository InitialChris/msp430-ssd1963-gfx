# SSD1963 16-Bit Parallel GFX Driver

16-bit parallel TFT driver for **SSD1963** display controllers, built on top of `Adafruit_GFX`.

Targets the legacy MSP430/Energia GCC 4.6 toolchain.

<p align="center">
  <img src="img/overview.jpg" alt="SSD1963 16-bit parallel TFT running the Hello_World demo on an MSP430F5529" width="640">
</p>

## Index

- [SSD1963 16-Bit Parallel GFX Driver](#ssd1963-16-bit-parallel-gfx-driver)
  - [Index](#index)
  - [Features](#features)
  - [Hardware notes](#hardware-notes)
    - [Backlight control](#backlight-control)
  - [Installation](#installation)
  - [Configuration](#configuration)
  - [Quick Start](#quick-start)
  - [API Reference](#api-reference)
    - [Hardware-specific entry points](#hardware-specific-entry-points)
    - [Pages (Off-Screen Buffers)](#pages-off-screen-buffers)
  - [Footprint](#footprint)
  - [Examples](#examples)
  - [Known Limitations](#known-limitations)
  - [References](#references)
  - [License](#license)

## Features
- **Full `Adafruit_GFX` API:** Supports all standard drawing primitives as well as custom `GFXfont` fonts (custom glyphs fall back to the generic rendering path).
- **Direct port I/O:** Pins and ports are resolved at compile time via a `static const` configuration struct, completely bypassing `digitalWrite()` overhead.
- **Hardware rotation & mirroring:** Supports 0°/90°/180°/270° rotation along with independent X/Y axis mirroring.
- **Off-screen pages:** The frame buffer holds several full-screen pages (3 on a 480×272 panel). Draw on a hidden page, then show it without visible transition.
- **SSD1963 display controls:** Built-in support for sleep/wake, color inversion, and display on/off commands.
- **Backlight control:** Adjust display brightness directly through the SSD1963 PWM controller.
- **Accelerated text rendering:** about 13x faster than drawing the same cell pixel by pixel, 91 us against ~1.24 ms for a 6x8 character *(see note below)*.
- **Address window caching:** Reopening the same address window consecutively sends only the memory write command instead of three commands.
- **C++98-compatible:** Builds cleanly with the default Energia / GCC 4.6 compiler settings without requiring extra flags.

> **Note:** Accelerated text rendering applies only to the built-in 5×7 Adafruit font when drawn with a solid background color (optimization contributed by DeepSeek). Any other font, and a transparent background, fall back to `Adafruit_GFX`.

## Hardware notes

The controller init sequence in `initController()` **is tuned for a 480×272 panel** (10 MHz crystal,
PLL 100 MHz, pixel clock 9.000 MHz, 59.94 Hz refresh). The `width` and
`height` fields of `SSD1963_Config` only change the geometry the driver draws into: a panel with
different timings needs those register values edited. See more details on
[SSD1963 datasheet (Rev 1.1)](https://www.hpinfotech.ro/SSD1963.pdf).

### Backlight control

The breakout board provides multiple ways to control the backlight, depending on the position of the 0-ohm jumper resistor:

| Jumper | Backlight source | Note |
| :--- | :--- | :--- |
| `LED_A` | MCU GPIO/Timer | `setBacklight()` has no effect |
| `Always On` | fixed supply | no software control |
| `1963_PWM` | SSD1963 PWM generator | `setBacklight(0..255)` sets the brightness, a second argument can be passed to prescale the PWM frequency |


<p align="center">
  <img src="img/backlight_control.jpg" alt="Backlight Control solder jumper with the LED_A, Always On and 1963_PWM positions" width="460">
</p>

Depending on the LED boost converter fitted on the display breakout board, driving the backlight directly from the SSD1963 PWM output can cause audible coil whine. Because the PWM frequency is `f_PWM = PLL / (256 * PWMF[7:0]) / 256` (~1.53 kHz max at a 100 MHz PLL), even the smallest valid `PWMF` divider keeps the switching well inside the audible band. The divider is set with `setBacklightConfig()` (e.g. `setBacklightConfig(0x16)`), the brightness with `setBacklight(255)`.

Two possible ways to address this:
- **RC low-pass filter:** Insert an RC filter between the SSD1963 `PWM` pin and the boost converter's `EN`/`DIM` pin, then increase the divider (e.g., `10 kΩ` + `1 µF`, `PWMF = 0x16`). This smooths the signal enough to dim the display without audible noise.
- **External MCU PWM:** Move the board's backlight jumper to `LED_A` and drive that pin directly from a microcontroller timer with a PWM frequency greater than 20 kHz.

## Installation

Using **Platformio**:

```ini
lib_deps =
  https://github.com/InitialChris/msp430-ssd1963-gfx.git

build_flags =
  -Iinclude
```

> **Note:** `-Iinclude` is necessary because the driver includes `SSD1963_Config.h` by name from its own compilation unit, which does not inherit the project's `include/` folder.

PlatformIO resolves the dependencies of a library.json only for libraries it fetches itself: with a local copy (lib_extra_dirs), add the [`https://github.com/InitialChris/msp430-adafruit-gfx.git`](https://github.com/InitialChris/msp430-adafruit-gfx.git) to your lib_deps by hand.

The [`msp430-adafruit-gfx`](https://github.com/InitialChris/msp430-adafruit-gfx) fork is required since the official Adafruit GFX library needs C++11 features and headers that the legacy `msp430-gcc` toolchain does not provide.

## Configuration

To balance flexibility with zero runtime overhead, pin mappings are defined using a compile-time constant struct.

Create an `SSD1963_Config.h` in your project's `include/` folder  and define your hardware pinout (see [`SSD1963_Config.h`](examples/include/SSD1963_Config.h) as an example):

```cpp
#ifndef SSD1963_CONFIG_H
#define SSD1963_CONFIG_H

#include "SSD1963_hw.h"

// Replace Px, x, width, and height with your hardware values
static const SSD1963Config SSD1963_Config = {
  SSD1963_PIN(Px, x),   // RS   (register select: 0 = command, 1 = data)
  SSD1963_PIN(Px, x),   // WR   (write strobe, active low)
  SSD1963_PIN(Px, x),   // CS   (chip select, active low)
  SSD1963_PIN(Px, x),   // RST  (reset, active low)
  SSD1963_PIN(Px, x),   // RD   (read strobe, active low)
  SSD1963_PORT(Px),     // D0..D7
  SSD1963_PORT(Px),     // D8..D15
  width, height         // Native panel resolution
};

#endif /* SSD1963_CONFIG_H */
```

- Optional control lines (`CS`, `RST`, and `RD`) can be set to `SSD1963_NONE` if hardwired to a fixed logic level (`CS` tied low; `RST` and `RD` tied high).

> **Note:** The lower 8 bits (`D0..D7`) and upper 8 bits (`D8..D15`) of the data bus must each map to a single, contiguous 8-bit port (the two ports do not need to be adjacent).

## Quick Start

```cpp
#include <Arduino.h>
#include "SSD1963_16bit.h"   // SSD1963_Config.h must be reachable (-Iinclude)

SSD1963_16bit tft;

void setup() {
  tft.begin();             // false if the wiring is unusable; PLL, timings, RGB565, display on
  tft.setRotation(0);      // 0..3, or SSD1963_Rotation::DEG_90
  tft.fillScreen(0x0000);  // GRAM is NOT cleared by begin(): paint before lighting up
  tft.setBacklight(255);   // begin() leaves the backlight off to hide GRAM noise

  tft.setTextColor(0xFFFF);
  tft.setTextSize(2);
  tft.setCursor(20, 20);
  tft.println("Hello World!");
}

void loop() {
}
```


## API Reference

The class inherits publicly from `Adafruit_GFX`, so every standard primitive (`drawPixel`, `fillRect`, `drawLine`, `drawBitmap`, `print`, `setFont`, ...) is available.

### Hardware-specific entry points
| Method | Description |
| :--- | :--- |
| `SSD1963_16bit()` | Constructor. |
| `bool begin()` | Initialize the driver and controller. Returns `false` when the wiring cannot work (RS or WR not connected, a control pin is shared with a data port or both bus halves on the same port); Does **not** clear GRAM. |
| `void setRotation(SSD1963_Rotation/uint8_t)` | Set orientation (`DEG_0`, `DEG_90`, `DEG_180`, or `DEG_270`; updates `width()` and `height()`). |
| `void setMirror(SSD1963_Mirror)` | Set axis mirroring (`NONE`, `X`, `Y`, or `XY`). |
| `void setBacklight(uint8_t brightness)` | Set PWM backlight duty (`0`–`255`). |
| `void setBacklightConfig(uint8_t pwmFreqDivider)` | Set the backlight PWM prescaler (default `0x06`). |
| `void enableDisplay(bool)` | Turn panel output on or off while preserving GRAM and PLL state. |
| `void sleep()` | Enter sleep mode (panel off, controller asleep, bus still active). |
| `void wake()` | Exit sleep mode (the controller automatically turns the display output back on). |
| `void invertDisplay(bool)` | Enable or disable hardware color inversion. |
| `void drawFastRGBBitmap(int16_t x, int16_t y, const uint16_t *data, int16_t w, int16_t h)` | Draws an RGB565 bitmap, about 8× faster than `Adafruit_GFX::drawRGBBitmap`. No clipping. |
| `void drawFastBitmap(int16_t x, int16_t y, const uint8_t *bits, int16_t w, int16_t h, uint16_t color, uint16_t bg)` | Draws a monochrome bitmap with a background colour, about 6× faster than `Adafruit_GFX::drawBitmap`. No clipping.|
| `void pushColors(const uint16_t *data, uint32_t n)` | Stream `n` RGB565 pixels into the currently open address window (leaves the window open). |
| `void pushColors(const uint16_t *data, int16_t w, int16_t h)` | Same as above, but reorders a `w × h` buffer when oriented at 90° or 270°. |
| `uint8_t availablePages()` | Number of full-screen pages that fit in the frame buffer. |
| `bool setPage(uint8_t page)` | Select the page that drawing calls write to. Returns `false` if the page does not exist. |
| `bool showPage(uint8_t page)` | Show a page on the panel. Returns `false` if the page does not exist. |
| `void nextPage()` / `void previousPage()` | Move the write page forward or back, circular. |
| `void showNextPage()` / `void showPreviousPage()` | Show the next or previous page, circular. |
| `uint8_t getPage()` / `uint8_t getShownPage()` | Get the current Write page and the page currently being displayed. |


### Pages (Off-Screen Buffers)

Since the SSD1963 frame buffer holds 864 lines of 480 pixels (1,215 KB total, stored at 24-bit RGB888), a 480×272 panel fits in GRAM up to **3 full pages** (`864 / 272 = 3`).

Using multiple pages lets you render an entire frame off-screen before presenting it, eliminating visible redraws and preventing tearing when a frame takes longer than one display refresh cycle to draw:

```cpp
uint8_t pages = tft.availablePages();   // 3

tft.setPage(1);                         // draw into hidden page 1
tft.fillScreen(0x0000);
tft.setTextColor(0xFFFF);
tft.setCursor(20, 20);
tft.print("Frame 2");

tft.showPage(1);                        // switch visible frame in a single command
tft.setPage(0);                         // page 0 is now off-screen and ready to redraw
```

> **Note:** Because the `TE` (Tearing Effect) pin is not used, page flips are not synchronized with the panel's vertical blanking interval and may occur mid-scan.

For a detailed explanation of the Tearing Effect signal and frame-buffer synchronization on the SSD1963, see the [Solomon Systech SSD1963 Tearing Effect Application Note](http://techtoys.com.hk/Displays/Solomon%20SSD1963%20EVK%20R4_1/AppNotes/Tearing%20Effect%20SSD1963%20Rev0_1.pdf).



## Footprint

Measured on an **MSP430F5529** with Energia / GCC 4.6 at `-Os`:

| Component | Flash | RAM |
| :--- | ---: | ---: |
| `SSD1963_16bit.cpp` (bus, window, streaming, graphics primitives) | 3,052 B | — |
| `SSD1963_driver.cpp` (one wrapper per datasheet command) | 780 B | — |
| `SSD1963_cmd.cpp` (power-up, backlight, rotation, mirror) | 646 B | — |
| `SSD1963_pages.cpp` (multi-page buffer management) | 166 B | — |
| **Driver code subtotal** (object files, before `--gc-sections`) | **4,644 B** | — |
| `SSD1963_Config` (constant-initialized pin wiring) | 70 B | 0 B |
| Driver instance (`sizeof(SSD1963_16bit)`) | — | 58 B |
| **Total** | **4,714 B** | **58 B** |

## Examples

Both examples live in the `examples/` PlatformIO project, one environment each:

| Example | Environment | What it shows |
| :--- | :--- | :--- |
| [`hello_world`](examples/src/hello_world/) | `pio run -e hello_world` | Feature tour: plain fills against page-flipped ones, primitives, text scaling, an RGB gradient, the four rotations, the four mirrors, and a final screen whose box is double buffered on two pages. |
| [`serial_streamer`](examples/src/serial_streamer/) | `pio run -e serial_streamer` | Draws RGB565 rectangles received over USB CDC. Driven by [`tools/stream_image.py`](tools/stream_image.py) (`python tools/stream_image.py COM6 image.png`). |


## Known Limitations

- **No V-sync / tearing control:** The `TE` (tearing effect) output is not monitored, so `showPage()` is not synchronized with the panel refresh and the switch can be seen in the middle of the scan.
- **Single panel instance:** Relying on a single global `static const` configuration struct restricts the driver to one display instance per build. This can be avoided by refactoring the pin configuration to use C++ templates.

## References

- [Adafruit GFX Library](https://github.com/adafruit/adafruit-gfx-library)
- [Solomon Systech SSD1963 Datasheet](https://www.hpinfotech.ro/SSD1963.pdf)
- [Solomon Systech SSD1963 Tearing Effect Application Note (Rev 0.1)](http://techtoys.com.hk/Displays/Solomon%20SSD1963%20EVK%20R4_1/AppNotes/Tearing%20Effect%20SSD1963%20Rev0_1.pdf)

## License

MIT — see the [`LICENSE`](LICENSE) file for details.
