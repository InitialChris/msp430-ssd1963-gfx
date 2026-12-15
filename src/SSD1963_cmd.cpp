// SSD1963_cmd.cpp
// Power-up sequence and panel control of SSD1963_16bit.

#include "SSD1963_16bit.h"

/**
 * @brief Truth table [rotation 0..3][mirror 0..3] to 0x36 bits.
 *
 * Only A[7] (pageAddrOrder = 0x80) and A[6] (colAddrOrder = 0x40) are ever
 * set: they reverse the memory write order and setAddrWindow() compensates by
 * mirroring the window bounds. A[5], A[1] and A[0] stay 0 because vertical
 * scrolling (0x33/0x37) requires A[5] = 0 (datasheet 9.21), while A[4], A[3]
 * and A[2] keep the panel scan direction.
 */
static const uint8_t SSD1963_MADCTL_LUT[4][4] = {
  // NONE   MIRROR_X  MIRROR_Y  MIRROR_XY
  {  0x00,    0x80,     0x40,     0xC0  }, // 0: 0 deg   (00, 01, 10, 11)
  {  0x40,    0x00,     0xC0,     0x80  }, // 1: 90 deg  (10, 00, 11, 01)
  {  0xC0,    0x40,     0x80,     0x00  }, // 2: 180 deg (11, 10, 01, 00)
  {  0x80,    0xC0,     0x00,     0x40  }  // 3: 270 deg (01, 11, 00, 10)
};

/**
 * @brief Initialize the SSD1963 controller.
 * @return true if initialization was successful, false if gpio config is invalid.
 */
bool SSD1963_16bit::begin(void) {
  // RS and WR have no usable default: without them the panel cannot be driven.
  if (!SSD1963_Config.rs.connected() || !SSD1963_Config.wr.connected()) return false;

  // A control pin on a data port would be overwritten by every bus cycle.
  const volatile uint8_t *dataLo = SSD1963_Config.lo.out;
  const volatile uint8_t *dataHi = SSD1963_Config.hi.out;
  static const SSD1963Pin *ctrl[5] = { &SSD1963_Config.rs, &SSD1963_Config.wr,
                                       &SSD1963_Config.cs, &SSD1963_Config.rst,
                                       &SSD1963_Config.rd };
  for (uint8_t i = 0; i < 5; i++) {
    if (ctrl[i]->out == dataLo || ctrl[i]->out == dataHi) return false;
  }
  if (dataLo == dataHi) return false;   // the two halves must be different ports

  // Control lines gpio setup:
  SSD1963_Config.rs.output();  SSD1963_Config.rs.high();  // RS High
  SSD1963_Config.wr.output();  SSD1963_Config.wr.high();  // WR# High
  SSD1963_Config.cs.output();  SSD1963_Config.cs.high();  // CS# High
  SSD1963_Config.rd.output();  SSD1963_Config.rd.high();  // RD# High
  SSD1963_Config.rst.output(); SSD1963_Config.rst.high(); // RST# High

  // Data bus as outputs, low:
  SSD1963_Config.lo.output(); 
  SSD1963_Config.hi.output();

  _hwReset();
  initController();
  setPage(0);
  showPage(0);
  return true;
}


/**
 * @brief Runs the power-up sequence and leaves the panel ready to draw.
 * @note Software reset, PLL to 100 MHz, pixel clock 9.000 MHz, panel timing
 *       from SSD1963_Config, RGB565 interface, backlight off, scroll area of
 *       one page with no offset, display on. Rotation, mirror and the shown
 *       page are not touched here: begin() does that.
 */
void SSD1963_16bit::initController(void) {
  // 480x272 panel parameters
  static const SSD1963Sync sync = {
    525, 43, 40, 2,   // horizontal: total, start, pulse width, delay
    286, 12, 10, 2    // vertical:   total, start, pulse width, delay
  };

  _softReset();
  _setPll(29, 2);               // 10 MHz x 30 / 3 = 100 MHz
  _softReset();                 // software reset again, now clocked by the PLL

  _setPixelClock(0x170A3UL);    // 100 MHz x 94372 / 2^20 = 9.000 MHz
  _setLcdMode(SSD1963_Config.width, SSD1963_Config.height);
  _setPanelTiming(sync);
  _setPixelInterface(SSD1963_PDIF::BIT_16_565);  // 16-bit RGB565 data bus
  _setPwmConf(_brightness, _pwmFreqDivider);     // backlight off

  // Scroll geometry and start come before the panel output is turned on: with
  // TFA + VSA + BFA different from the panel lines the scrolling mode is
  // undefined (datasheet 9.21), so 0x37 must never run against a stale setup.
  _setScrollArea(0, SSD1963_Config.height, 0);
  _setScrollStart(0);
  _setEnableDisplay(true);
}

/**
 * @brief Sets the panel backlight duty cycle through the controller PWM 
 * @param brightness 0 to 255 
 * @note Require the backlight to be wired to the controller PWM output. No effects
 *       if the panel's LED pin is wired to a plain GPIO instead.
 */
void SSD1963_16bit::setBacklight(uint8_t brightness) {
  _brightness = brightness;
  _setPwmConf(_brightness, _pwmFreqDivider);
}

/**
 * @brief Sets the panel backlight configuration.
 * 
 * @param pwmFreqDivider Prescaler PWMF[7:0]; f_PWM = PLL / (256 * PWMF) / 256.
 * @note Zero is invalid: the formula divides by it.
 */
void SSD1963_16bit::setBacklightConfig(uint8_t pwmFreqDivider) {
  _pwmFreqDivider = pwmFreqDivider;
  _setPwmConf(_brightness, _pwmFreqDivider);
}

/**
 * @brief Turns the panel output on or off (0x29 / 0x28).
 * @param on @c true for display ON, @c false for display OFF.
 * @note Remember to turn off the backlight when refresh is disabled because the image will fade away.
 */
void SSD1963_16bit::enableDisplay(bool on) {
  _setEnableDisplay(on);
}

/**
 * @brief Enables or disables colour inversion (0x21 / 0x20).
 * @param i @c true to invert, @c false for normal colours.
 */
void SSD1963_16bit::invertDisplay(bool i) {
  _setInvertDisplay(i);
}

/**
 * @brief Puts the controller in sleep mode (0x10).
 */
void SSD1963_16bit::sleep(void) {
  _setSleepMode(true);
}

/**
 * @brief Leaves sleep mode and turns the display back on (0x11).
 */
void SSD1963_16bit::wake(void) {
  _setSleepMode(false);
  windowInvalidate();   // do not assume the window registers survived the sleep
}

/**
 * @brief Sets the rotation and swaps the drawing extents.
 * @param r 0 = 0 degrees, 1 = 90, 2 = 180, 3 = 270 (clockwise).
 * @note 90 and 270 swap width() and height().
 */
void SSD1963_16bit::setRotation(uint8_t r) {
  rotation = r & 0x03;

  // Same logic as Adafruit_GFX::setRotation(): 90 and 270 swap the extents.
  switch (rotation) {
  case 1:
  case 3:
    _width = SSD1963_Config.height;
    _height = SSD1963_Config.width;
    break;
  default:
    _width = SSD1963_Config.width;
    _height = SSD1963_Config.height;
    break;
  }

  // A[6] and A[7] are the only bits the table uses. Writing them by name (not
  // the whole byte) keeps the other bits, which must stay 0 for scrolling,
  // untouched.
  const uint8_t value = SSD1963_MADCTL_LUT[rotation][static_cast<uint8_t>(_mirror) & 0x03];
  _madctl.bits.colAddrOrder   = (value & 0x40) != 0;   // Bit A[6]
  _madctl.bits.pageAddrOrder  = (value & 0x80) != 0;   // Bit A[7]

  _setAddressMode(_madctl.raw);
  windowInvalidate();
}

/**
 * @brief Set the mirror mode (X/Y) of the display.
 * @param m 0 = None, 1 = Flip X, 2 = Flip Y, 3 = Flip XY
 */
void SSD1963_16bit::setMirror(uint8_t m) {
  _mirror = m & 0x03;
  setRotation(rotation);   // recompute MADCTL with the new mirror bits
}
