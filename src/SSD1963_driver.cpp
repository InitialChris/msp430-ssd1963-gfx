// SSD1963_driver.cpp
// Driver interface for the SSD1963 display controller based on datasheet
// https://www.hpinfotech.ro/SSD1963.pdf

#include "SSD1963_16bit.h"

/**
 * @brief Perform a software reset.
 * @note All the configuration register will be reset except command 0xE0 to 0xE5. 
 * 
 */
void SSD1963_16bit::_softReset(void) {
    writeCommand(0x01); // CMD: soft_reset
    delay(6);           // Wait minimum 5ms after reset (Section 9.2)
}

/**
 * @brief Set the PLL (phase-locked loop) frequency.
 * @param m VCO = 10 MHz x (M + 1)
 * @param n PLL = VCO / (N + 1)
 */
void SSD1963_16bit::_setPll(uint8_t m, uint8_t n) {
  writeCommand(0xE2); // CMD: set_pll_mn
  writeData8(m);      // M: VCO = 10 MHz x (M + 1)
  writeData8(n);      // N: PLL = VCO / (N + 1)
  writeData8(0x54);   // dummy + "effectuate" bit

  writeCommand(0xE0); // CMD: set_pll
  writeData8(0x01);   // enable PLL
  delay(100);         // datasheet: 100 ms for the PLL to lock

  writeCommand(0xE0); // CMD: set_pll
  writeData8(0x03);   // PLL becomes system clock
  delay(10);
}

/**
 * @brief Set the LSHIFT (pixel clock) frequency.
 * @param lcdcFpr  20-bit LCDC_FPR, f_LSHIFT = PLL x (LCDC_FPR + 1) / 2^20.
 * @note  0x170A3 with a 100 MHz PLL gives 9.000 MHz.
 */
void SSD1963_16bit::_setPixelClock(uint32_t lcdcFpr) {
  if (lcdcFpr > 0xFFFFFUL) lcdcFpr = 0xFFFFFUL;   // LCDC_FPR is 20 bits wide
  writeCommand(0xE6);                     // CMD: set_lshift_freq
  writeData8((uint8_t)(lcdcFpr >> 16));   // LCDC_FPR[19:16]
  writeData8((uint8_t)(lcdcFpr >> 8));    // LCDC_FPR[15:8]
  writeData8((uint8_t)lcdcFpr);           // LCDC_FPR[7:0]
}

/**
 * @brief Set the LCD mode.
 * @param width  Width of the LCD in pixels.
 * @param height Height of the LCD in pixels.
 */
void SSD1963_16bit::_setLcdMode(uint16_t width, uint16_t height) {
  // Set TFT panel mode and panel size (in pixels - 1).
  writeCommand(0xB0); // CMD: set_lcd_mode
  writeData8(0x20);   // TFT, 24-bit RGB
  writeData8(0x00);
  writeData8((uint8_t)((width - 1) >> 8));
  writeData8((uint8_t)((width - 1) & 0xFF));
  writeData8((uint8_t)((height - 1) >> 8));
  writeData8((uint8_t)((height - 1) & 0xFF));
  writeData8(0x00);
}

/**
 * @brief Set the panel timing.
 * @param sync Synchronization parameters.
 */
void SSD1963_16bit::_setPanelTiming(const SSD1963Sync &sync) {
  // Set HSYNC: HT, HPS, HPW, LPS (480 columns: 43 = 40 + 3 back porch, 525 = 43 + 480 + 2 front porch)
  writeCommand(0xB4); // CMD: set_hori_period
  writeData8((uint8_t)(sync.ht >> 8));  writeData8((uint8_t)sync.ht);
  writeData8((uint8_t)(sync.hps >> 8)); writeData8((uint8_t)sync.hps);
  writeData8((uint8_t)sync.hpw);
  writeData8((uint8_t)(sync.lps >> 8)); writeData8((uint8_t)sync.lps);
  writeData8(0x00);

  // Set VSYNC: VT, VPS, VPW, FPS (272 rows: 12 = 10 + 2)
  writeCommand(0xB6); // CMD: set_vert_period
  writeData8((uint8_t)(sync.vt >> 8));  writeData8((uint8_t)sync.vt);
  writeData8((uint8_t)(sync.vps >> 8)); writeData8((uint8_t)sync.vps);
  writeData8((uint8_t)sync.vpw);
  writeData8((uint8_t)(sync.fps >> 8)); writeData8((uint8_t)sync.fps);
}

/**
 * @brief Set the pixel data format to 8-bit / 9-bit / 12-bit / 16-bit /
 *        16-bit(565) / 18-bit / 24-bit in the parallel host processor interface.
 * @param format The pixel data interface format.
 * @note The un-used data bus will be driven to ground by SSD1963, so do not
 *       connect the un-used data bus to the MCU.
 */
void SSD1963_16bit::_setPixelInterface(SSD1963_PDIF::e format) {
  writeCommand(0xF0); // CMD : set_pixel_data_interface
  writeData8(static_cast<uint8_t>(format));
  delay(5);
}

/**
 * @brief Set the backlight configuration. 
 * @param pwm PWM value (0-255).
 * @param pwmf PWM frequency divider.
 * @note  PWM frequency = PLL clock / (256 * pwmf) / 256 
 */
void SSD1963_16bit::_setPwmConf(uint8_t pwm, uint8_t pwmf) {
  writeCommand(0xBE);    // CMD: set_pwm_conf
  writeData8(pwmf);      // PWMF
  writeData8(pwm);       // PWM
  writeData8(0x01);      // PWM from host + enable
  writeData8(0xF0);      // DBC manual brightness
  writeData8(0x00);      // DBC minimum brightness
  writeData8(0x00);      // brightness prescaler
}

/**
 * @brief Set the sleep mode of the controller.
 * @param sleep  true to enter sleep mode, false to exit sleep mode.
 */
void SSD1963_16bit::_setSleepMode(bool sleep) {
  writeCommand(sleep ? 0x10 : 0x11); // CMD: enter_sleep_mode / exit_sleep_mode
  delay(5);                         // wait 5 ms before next command (Datasheet 9.7/9.8)
}

/**
 * @brief Invert the image data only on the display.
 * @param i true to invert the display, false to normal
 * @note The frame buffer contents remain unchanged. 
 */
void SSD1963_16bit::_setInvertDisplay(bool i) {
  writeCommand(i ? 0x21 : 0x20); // CMD: enter_invert_mode / exit_invert_mode
}

/**
 * @brief Show/Blanks the image on the display panel 
 * @param on true to show the image, false to blank the display
 * @note The frame buffer contents remain unchanged.
 */
void SSD1963_16bit::_setEnableDisplay(bool on) {
  writeCommand(on ? 0x29 : 0x28); // CMD: set_display_on / set_display_off
}

/**
 * @brief Set the address mode of the controller.
 * @param madctl The address mode value to write to the controller.
 */
void SSD1963_16bit::_setAddressMode(uint8_t madctl) {
  writeCommand(0x36); // CMD: set_address_mode
  writeData8(madctl);
}

/**
 * @brief Defines the vertical scrolling and fixed area on display area 
 * 
 * @param tfa Top Fixed Area number in lines from the top of the frame buffer
 * @param vsa Vertical scrolling area in number of lines of the frame buffer
 * @param bfa Bottom Fixed Area number in lines from the bottom of the frame buffer
 * @note The sum of TFA, VSA and BFA must equal the number of lines of the
 *       PANEL (272 here), not the size of the frame buffer: the controller has
 *       864 lines, and any other sum leaves the scrolling mode undefined
 *       (datasheet 9.21). Program it while the display is off: a 0x33 sent
 *       after 0x29 is what broke the page bands on rotation.
 */
void SSD1963_16bit::_setScrollArea(uint16_t tfa, uint16_t vsa, uint16_t bfa) {
  writeCommand(0x33);   // CMD: set_scroll_area
  writeData8((uint8_t)(tfa >> 8));
  writeData8((uint8_t)(tfa & 0xFF));
  writeData8((uint8_t)(vsa >> 8));
  writeData8((uint8_t)(vsa & 0xFF));
  writeData8((uint8_t)(bfa >> 8));
  writeData8((uint8_t)(bfa & 0xFF));
}

/**
 * @brief Sets the start of the vertical scrolling area in the frame buffer (0x37).
 * @param vsp Line number in the frame buffer that is written to the display as
 *        the first line of the vertical scrolling area.
 * @note Vertical scrolling requires A[5] of 0x36 to be 0 (datasheet 9.21); the
 *       rotation table keeps it clear for that reason. With A[6]/A[7] set the
 *       window bounds are mirrored by setAddrWindow(), so VSP keeps counting
 *       from the top of the page.
 */
void SSD1963_16bit::_setScrollStart(uint16_t vsp) {
  writeCommand(0x37); // CMD: set_scroll_start
  writeData8((uint8_t)(vsp >> 8));
  writeData8((uint8_t)(vsp & 0xFF));
}

// _setColumnAddress(), _setPageAddress(), _writeMemory() are implemented in SSD1963_16bit.cpp 
// because they are used by the pixel loop and must be force-inlined.