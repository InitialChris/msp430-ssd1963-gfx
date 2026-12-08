# SSD1963 16-Bit Parallel GFX Driver

16-bit parallel TFT driver for **SSD1963** display controllers, built on top of `Adafruit_GFX`.

Targets the legacy MSP430/Energia GCC 4.6 toolchain.

<p align="center">
  <img src="img/overview.jpg" alt="SSD1963 16-bit parallel TFT running the Hello_World demo on an MSP430F5529" width="640">
</p>

## Index

- [Features](#features)
- [Hardware notes](#hardware-notes)
  - [Backlight control](#backlight-control)
- [Installation](#installation)
- [Configuration](#configuration)
- [Quick Start](#quick-start)
- [API Reference](#api-reference)
- [Footprint](#footprint)
- [Examples](#examples)
- [Known Limitations](#known-limitations)
- [License](#license)

## Features
- **Full `Adafruit_GFX` API:** Supports all standard drawing primitives as well as custom `GFXfont` fonts (custom glyphs fall back to the generic rendering path).
- **Direct port I/O:** Pins and ports are resolved at compile time via a `static const` configuration struct, completely bypassing `digitalWrite()` overhead.
- **Hardware rotation & mirroring:** Supports 0°/90°/180°/270° rotation along with independent X/Y axis mirroring.
- **SSD1963 display controls:** Built-in support for sleep/wake, color inversion, and display on/off commands.
- **Backlight control:** Adjust display brightness directly through the SSD1963 PWM controller.
- **Accelerated text rendering:** Up to 22x faster than the default `Adafruit_GFX` implementation *(see note below)*.
- **Address window caching:** Reopening the same address window consecutively sends only the memory write command instead of three commands.
- **C++98-compatible:** Builds cleanly with the default Energia / GCC 4.6 compiler settings without requiring extra flags.

> **Note:** Accelerated text rendering applies only to the built-in 5×7 Adafruit font when drawn with a solid background color (optimization contributed by DeepSeek).

## Hardware notes

The controller init sequence in `initController()` **is tuned for a 480×272 panel** (10 MHz crystal,
PLL 100 MHz, pixel clock ≈ 9.01 MHz, HSYNC/VSYNC porch values, backlight PWM). The `width` and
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

Depending on the LED boost converter fitted on the display breakout board, driving the backlight directly from the SSD1963 PWM output can cause audible coil whine. Because the PWM frequency is `f_PWM = PLL / (256 * PWMF[7:0]) / 256` (~1.53 kHz max at a 100 MHz PLL), even the smallest valid `PWMF` divider keeps the switching well inside the audible band. The divider can be set via the second argument of `setBacklight()` (e.g., `setBacklight(255, 0x16)`).

Two possible ways to address this:
- **RC low-pass filter:** Insert an RC filter between the SSD1963 `PWM` pin and the boost converter's `EN`/`DIM` pin, then increase the divider (e.g., `10 kΩ` + `1 µF`, `PWMF = 0x16`). This smooths the signal enough to dim the display without audible noise.
- **External MCU PWM:** Move the board's backlight jumper to `LED_A` and drive that pin directly from a microcontroller timer with a PWM frequency greater than 20 kHz.

## Installation

Using **Platformio**:

```ini
lib_deps =
  https://github.com/InitialChris/Adafruit-GFX-MSP430
  https://github.com/InitialChris/msp430-ssd1963-gfx

build_flags =
  -Iinclude
```

> **Note:** `-Iinclude` is necessary because the driver includes `SSD1963_Config.h` by name from its own compilation unit, which does not inherit the project's `include/` folder.

The [`Adafruit-GFX-MSP430`](https://github.com/InitialChris/Adafruit-GFX-MSP430) fork is required since the official Adafruit GFX library needs C++11 features and headers that the legacy `msp430-gcc` toolchain does not provide.

## Configuration

To balance flexibility with zero runtime overhead, pin mappings are defined using a compile-time constant struct.

Create an `SSD1963_Config.h` in your project's `include/` folder  and define your hardware pinout (see [`SSD1963_Config.h`](example/msp430f5529_Hello_World/include/SSD1963_Config.h) as an example):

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

The class inherits publicly from `Adafruit_GFX`, so every standard primitive (`drawPixel`, `fillRect`, `drawLine`, `drawBitmap`, `print`, `setFont`, ...) is available. Hardware-specific entry points:

| Method | Description |
| :--- | :--- |
| `SSD1963_16bit()` | Constructor. |
| `bool begin()` | Initialize the driver and controller. Returns `false` when the wiring cannot work (RS or WR not connected, a control pin sitting on a data port, both bus halves on the same port); the hardware is not touched in that case. Does **not** clear GRAM. |
| `void reset()` | Perform a hardware/software reset of the controller and invalidate the cached address window. |
| `void setRotation(SSD1963_Rotation)` | Set orientation (`DEG_0`, `DEG_90`, `DEG_180`, or `DEG_270`; updates `width()` and `height()`). |
| `void setMirror(SSD1963_Mirror)` | Set axis mirroring (`NONE`, `MIRROR_X`, `MIRROR_Y`, or `MIRROR_XY`). |
| `void setBacklight(uint8_t brightness, uint8_t prescaler)` | Set PWM backlight duty (`0`–`255`) and prescaler (optional)|
| `void enableDisplay(bool)` | Turn panel output on or off while preserving GRAM and PLL state (useful for tear-free full-screen redraws). |
| `void sleep()` | Enter sleep mode (panel off, controller asleep, bus still active; wait 5 ms before issuing the next command). |
| `void wake()` | Exit sleep mode (the controller automatically turns the display output back on). |
| `void invertDisplay(bool)` | Enable or disable hardware color inversion. |
| `void setAddressMode(uint8_t)` | Write raw `0x36` (`MADCTL`) register bits for address modes not covered by `setRotation()` / `setMirror()`. |
| `void writeRect(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data)` | Open an address window and stream a row-major RGB565 pixel buffer. |
| `void pushColors(const uint16_t *data, uint32_t n)` | Stream `n` RGB565 pixels into the currently open address window (leaves the window open). |
| `void pushColors(const uint16_t *data, int16_t w, int16_t h)` | Same as above, but reorders a `w × h` buffer when oriented at 90° or 270°. |



## Footprint

Measured on an MSP430F5529 with Energia / GCC 4.6 at `-Os`:

| | |
| :--- | :--- |
| Driver code, with every method linked (`SSD1963_16bit.cpp`) | 3.6 kB flash |
| Wiring (`SSD1963_Config`, constant-initialised) | 70 bytes flash |
| RAM per instance (`sizeof(SSD1963_16bit)`) | 44 bytes |


## Examples

| Sketch | What it shows |
| :--- | :--- |
| [`example/msp430f5529_Hello_World`](example/msp430f5529_Hello_World) | Feature tour: solid fills, tearing-free transitions, colour bars, primitives, text scaling, rotation/mirroring matrix, bouncing box. |
| [`example/msp430f5529_Rotation_Test`](example/msp430f5529_Rotation_Test) | Test rotation and mirroring. |


## Known Limitations

- **No GRAM readback in graphics primitives:** the 8080 read cycle exists as protected primitives (`busRead()`, `readData()`, `readData8()`), but nothing in the driver uses them yet and they are not part of the public API: the drawing routines are write-only.
- **No V-sync / tearing control:** The `TE` (tearing effect) output is not monitored and there is no double buffering. For full-screen transitions, blank the panel with `enableDisplay(false)` while redrawing.
- **Single panel instance:** Relying on a single global `static const` configuration struct restricts the driver to one display instance per build. This can be avoided by refactoring the pin configuration to use C++ templates.

## License

MIT — see the `LICENSE` file for details.
