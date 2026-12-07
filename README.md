# SSD1963 16-Bit Parallel GFX Driver

16-bit parallel TFT driver for **SSD1963** display controllers, built on top of `Adafruit_GFX`.

Targets the legacy MSP430/Energia GCC 4.6 toolchain.

<p align="center">
  <img src="img/overview.jpg" alt="SSD1963 16-bit parallel TFT running the Hello_World demo on an MSP430F5529" width="640">
</p>

## Features

- **Zero-overhead pin access:** pins and ports are resolved by the preprocessor from tuple literals — no lookup tables, no `digitalWrite()`.
- **Any 16-bit wiring:** contiguous two-port bus (`LCD_DATA_LO/HI_PORT`) or an arbitrary split/unaligned bus (`SSD1963_BUS_WRITE`).
- **One address window per primitive:** every fill, line and glyph is streamed as a single GRAM write instead of one window per pixel.
- **Accelerated text:** the whole 6×8 (×scale) glyph cell is written in one window — about 22× faster than the `Adafruit_GFX` pixel loop, in all four rotations.
- **Window cache:** when the same window is opened twice in a row, only `0x2C` is sent instead of the full `0x2A`/`0x2B`/`0x2C` set.
- **Hardware rotation & mirroring:** 0/90/180/270° plus X/Y flips (`0x36`), panel on/off, PWM backlight.
- **Full `Adafruit_GFX` API:** all primitives plus `GFXfont` custom fonts (glyphs fall back to the generic path).
- **C++98-clean:** no `-std=` flag and no C++11 construct in the headers, so it builds with the plain Energia/GCC 4.6 defaults.

## Hardware notes

The controller init sequence in `initController()` **is tuned for a 480×272 panel** (10 MHz crystal,
PLL 100 MHz, pixel clock ≈ 9.01 MHz, HSYNC/VSYNC porch values, backlight PWM). `SSD1963_WIDTH` and
`SSD1963_HEIGHT` only change the geometry the driver draws into: a panel with different timings needs
those register values edited. Register references below are from the
[SSD1963 datasheet (Rev 1.1)](https://www.hpinfotech.ro/SSD1963.pdf).

### Backlight control

The breakout board provides multiple ways to control the backlight, depending on the position of the 0-ohm jumper resistor:

| Jumper | Backlight source | In software |
| :--- | :--- | :--- |
| `LED_A` | a plain MCU GPIO (`P8.1` in the sketches) | on/off with `pinMode()` + `digitalWrite()`; `setBacklight()` has no effect |
| `Always On` | fixed supply | always lit, no software control |
| `1963_PWM` | SSD1963 PWM generator (`0xBE`) | `setBacklight(0..255)` sets the brightness, the second argument the PWM frequency |


<p align="center">
  <img src="img/backlight_control.jpg" alt="Backlight Control solder jumper with the LED_A, Always On and 1963_PWM positions" width="460">
</p>

Depending on the LED boost converter fitted on the display breakout board, driving the backlight directly from the SSD1963 PWM output can cause audible coil whine. Because the PWM frequency is `f_PWM = PLL / (256 * PWMF[7:0]) / 256` (~1.53 kHz max at a 100 MHz PLL), even the smallest valid `PWMF` divider keeps the switching well inside the audible band. The divider can be set via the second argument of `setBacklight()` (e.g., `setBacklight(255, 0x16)`).

There are two ways to eliminate the noise:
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

The [`Adafruit-GFX-MSP430`](https://github.com/InitialChris/Adafruit-GFX-MSP430) fork is required since the official Adafruit GFX library needs C++11 features and headers that the legacy `msp430-gcc` toolchain does not provide.

## Configuration

Hardware pin definitions are kept out of the driver: create an `SSD1963_defs.h` in your project's
`include/` folder (see [`bus_examples/`](bus_examples/) for ready-to-use templates).

### 1. Display and control pins

On MSP430 a control pin is a 4-tuple `(DIR, SEL, OUT, MASK)`, e.g. `(P2DIR, P2SEL, P2OUT, BIT0)`.
Optional pins can be left undefined when they are tied to their inactive level.

| Macro | Format (MSP430) | Required | Description |
| :--- | :--- | :--- | :--- |
| `LCD_RS_PIN` | `(DIR, SEL, OUT, MASK)` | **Yes** | Register Select (`LOW` = command, `HIGH` = data). |
| `LCD_WR_PIN` | `(DIR, SEL, OUT, MASK)` | **Yes** | Write strobe. |
| `LCD_CS_PIN` | `(DIR, SEL, OUT, MASK)` | No | Chip select, active low; assume tied to `GND` if omitted. |
| `LCD_RD_PIN` | `(DIR, SEL, OUT, MASK)` | No | Read strobe, active low; assume tied to `VCC` if omitted (readback is not implemented). |
| `LCD_RST_PIN` | `(DIR, SEL, OUT, MASK)` | No | Hardware reset, active low; if omitted only the software reset `0x01` is issued. |

### 2. 16-bit data bus

**Option A — contiguous two-port bus (recommended).** `DB0..DB7` on one full 8-bit port, `DB8..DB15`
on another, both as 3-tuples `(DIR, SEL, OUT)`:

| Macro | Format (MSP430) | Description |
| :--- | :--- | :--- |
| `LCD_DATA_LO_PORT` | `(DIR, SEL, OUT)` | Port driving `DB0..DB7`. |
| `LCD_DATA_HI_PORT` | `(DIR, SEL, OUT)` | Port driving `DB8..DB15`. |

**Option B — split / arbitrary bus.** Omit both `LCD_DATA_*_PORT` macros and define these in
`SSD1963_defs.h` (see [`msp_ssd1963_unaligned_defs.h`](bus_examples/msp_ssd1963_unaligned_defs.h)):

| Macro | Description |
| :--- | :--- |
| `SSD1963_BUS_INIT()` | Configures all 16 data GPIOs as digital outputs. |
| `SSD1963_BUS_WRITE(val)` | Maps the 16-bit RGB565 word `val` onto the data pins. |

### 3. Architecture support and porting

[`SSD1963_16bit_hw.h`](src/SSD1963_16bit_hw.h) ships register macros for **MSP430**.
> [!Note]
> The **AVR** macros are implemented but not yet verified on physical hardware.


To target another MCU family, define `SSD1963_AVAILABLE` plus these low-level primitives before
including the driver:

| Macro | Description |
| :--- | :--- |
| `SSD1963_PIN_INIT_OUT(pin)` | Configures one control pin as a digital output. |
| `SSD1963_PIN_HIGH(pin)` / `SSD1963_PIN_LOW(pin)` | Drives one control pin. |
| `SSD1963_PORT_INIT_OUT(port, mask)` | Configures an 8-bit data port (Required for Option A). |
| `SSD1963_PORT_WRITE(port, val)` | Writes an 8-bit data port (Required for Option A). |

Optionally define `_SSD_WR_OUT_REG()` and `_SSD_WR_MASK_VAL()` (the write-strobe port register and
its bit mask) to enable the unrolled `SSD1963_STREAM_SOLID` solid-fill fast path; without them the
driver uses the generic one-strobe-per-pixel loop.

## Quick Start

```cpp
#include <Arduino.h>
#include "SSD1963_16bit.h"   // SSD1963_defs.h must be reachable (-Iinclude)

SSD1963_16bit tft;

void setup() {
  tft.begin();             // PLL, panel timings, RGB565, backlight off, display on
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

## API reference

The class inherits publicly from `Adafruit_GFX`, so every standard primitive (`drawPixel`, `fillRect`,
`drawLine`, `drawBitmap`, `print`, `setFont`, ...) is available. Hardware-specific entry points:

| Method | Description |
| :--- | :--- |
| `SSD1963_16bit(w = SSD1963_WIDTH, h = SSD1963_HEIGHT)` | Constructor; no hardware access until `begin()`. |
| `void begin()` | GPIO init, hardware + software reset, PLL 100 MHz, panel timings, RGB565 interface, backlight off, rotation 0, mirror off, display on. Does **not** clear GRAM. |
| `void reset()` | Hardware reset only (invalidates the cached window). |
| `void setRotation(uint8_t r)` | Orientation `0..3` = 0/90/180/270° CW; updates `width()` / `height()`. |
| `void setMirror(uint8_t m)` | Panel flips `0..3` (X, Y, XY). |
| `void setBacklight(uint8_t brightness, uint8_t pwmFreqDivider = 0x06)` | PWM backlight duty (`0`-`255`) through `0xBE`; the divider sets `f_PWM = PLL / (256 * PWMF) / 256`. |
| `void enableDisplay(bool on)` | Panel output on/off; GRAM and PLL state are preserved, useful for tear-free full-screen redraws. |
| `void sleep()` | `0x10` enter sleep mode: panel off and controller asleep, bus still usable (wait 5 ms before the next command). |
| `void wake()` | `0x11` exit sleep mode; the controller also turns the display back on by itself. |
| `void invertDisplay(bool i)` | Colour inversion. |
| `void setAddressMode(uint8_t madctl)` | Raw `0x36` write, for access modes the driver methods do not cover. |
| `void writeRect(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data)` | Opens the window and streams a row-major RGB565 buffer. |
| `void pushColors(const uint16_t *data, uint32_t n)` | Streams `n` pixels into the currently open window (leaves it open). |
| `void pushColors(const uint16_t *data, int16_t w, int16_t h)` | Same, but reorders a `w × h` buffer for 90°/270° orientation. |

## Footprint

On an MSP430F5529 with 16-bit split bus:

| | |
| :--- | :--- |
| Driver code in the linked firmware | ~2.9 kB flash |
| RAM per instance (`sizeof(SSD1963_16bit)`) | 44 bytes |


## Examples

| Sketch | What it shows |
| :--- | :--- |
| [`examples/msp430f5529_Hello_World`](examples/msp430f5529_Hello_World) | Feature tour: solid fills, tearing-free transitions, colour bars, primitives, text scaling, rotation/mirroring matrix, bouncing box. |
| [`examples/msp430f5529_Rotation_Test`](examples/msp430f5529_Rotation_Test) | Test rotation and mirroring. |

## Known limitations

- **Write-only bus:** `RD#` readback is not implemented, so there is no pixel readback and no bus direction switching. Transparent text (`bg == color`) therefore falls back to the generic `Adafruit_GFX` path.
- **No V-sync / tearing control:** the `TE` (tearing effect) output is not monitored and there is no double buffering. For full-screen transitions, blank the panel with `enableDisplay(false)` while redrawing.
- **480×272 timing set only:** see *Hardware notes* above.
- **AVR target untested:** the `__AVR__` macros compile but have not been verified on hardware.

## License

MIT — see the `LICENSE` file for details.
