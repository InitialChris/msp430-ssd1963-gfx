// SSD1963_16bit.h
// Driver for SSD1963-based TFT panels on a 16-bit 8080 parallel bus.
//
// Tested on MSP430F5529 + Energia + Adafruit_GFX 2.0.0.
//
// Pins and panel size come from a @c static @c const ::SSD1963Config object
// named @c SSD1963_Config, supplied by the project's include path (see
// SSD1963_hw.h for a detailed example). Because it is constant-initialised,
// every port access folds to a direct register read/write.


#ifndef SSD1963_16BIT_H
#define SSD1963_16BIT_H

#include <Arduino.h>
#include <Adafruit_GFX.h>

#include "SSD1963_hw.h"

// Included as a static const configuration object from the project's include path
// to avoid runtime indirection overhead on GPIO reads and writes.
// TODO: This can be replaced with a template-based configuration to gain more flexibility without sacrificing speed.
#include "SSD1963_Config.h"

// Expands to @c override on compilers that accept C++11, since GCC 4.6 (the Energia toolchain) rejects the @c override keyword
#if defined(__GNUC__) && ((__GNUC__ > 4) || (__GNUC__ == 4 && __GNUC_MINOR__ >= 7))
  #define SSD1963_OVERRIDE override
#else
  #define SSD1963_OVERRIDE
#endif

// Rotation selector for SSD1963_16bit::setRotation().
namespace SSD1963_Rotation {
  enum e {
    DEG_0   = 0,  // Panel orientation.
    DEG_90  = 1,  // 90 degrees clockwise.
    DEG_180 = 2,  // 180 degrees.
    DEG_270 = 3   // 270 degrees clockwise.
  };
}

// Mirror selector for SSD1963_16bit::setMirror().
namespace SSD1963_Mirror {
  enum e {
    NONE  = 0x00,  // No flip.
    X     = 0x01,  // Horizontal flip.
    Y     = 0x02,  // Vertical flip.
    XY    = 0x03   // Both horizontal and vertical flips.
  };
}

// Pixel Data Interface Format.
namespace SSD1963_PDIF {
  enum e {
    BIT_8         = 0x00,  // 8-bit interface (3 cycles per pixel: R, G, B).
    BIT_12        = 0x01,  // 12-bit interface (2 cycles per pixel).
    BIT_16_PACKED = 0x02,  // 16-bit packed interface (3 cycles for 2 pixels).
    BIT_16_565    = 0x03,  // 16-bit RGB565 interface (1 cycle per pixel).
    BIT_18        = 0x04,  // 18-bit interface (1 cycle per pixel).
    BIT_24        = 0x05,  // 24-bit interface (1 cycle per pixel, POR default).
    BIT_9         = 0x06   // 9-bit interface (2 cycles per pixel).
  };
}

// Memory Access Control (MADCTL) register bits.
union SSD1963_MADCTL {
  uint8_t raw;
  struct {
    uint8_t flipVertical   : 1; // Bit 0: Flips the image shown on the display panel top to bottom
    uint8_t flipHorizontal : 1; // Bit 1: Flips the image shown on the display panel left to right
    uint8_t latchDataOrder : 1; // Bit 2: LCD horizontal refresh direction (Left-to-Right / Right-to-Left)
    uint8_t rgbOrder       : 1; // Bit 3: Color sub-pixel order (RGB vs BGR)
    uint8_t lineAddrOrder  : 1; // Bit 4: LCD vertical refresh direction (Top-to-Bottom / Bottom-to-Top)
    uint8_t pageColOrder   : 1; // Bit 5: X/Y axis exchange - must stay 0 for scrolling (datasheet 9.21)
    uint8_t colAddrOrder   : 1; // Bit 6: Horizontal memory write direction (Left-to-Right / Right-to-Left)
    uint8_t pageAddrOrder  : 1; // Bit 7: Vertical memory write direction (Top-to-Bottom / Bottom-to-Top)
  } bits;
};

/**
 * @class SSD1963_16bit
 * @brief SSD1963 TFT panel driver. 
 * 
 * Include "SSD1963_Config.h" in the project include path, which defines the
 * pin mapping and panel size.
 *
 * @details
 * The class derives from Adafruit_GFX and overrides the drawing primitives that
 * the driver can accelerate on a parallel bus. 
 *
 * @note The pin mapping is a compile time constant: only one panel per instance is
 * allowed.
 * 
 */
class SSD1963_16bit : public Adafruit_GFX {
public:
  // SSD1963_16bit.cpp
  SSD1963_16bit(int16_t w = (int16_t)SSD1963_Config.width,
                int16_t h = (int16_t)SSD1963_Config.height);

  void pushColors(const uint16_t *data, uint32_t n);
  void pushColors(const uint16_t *data, int16_t w, int16_t h);

  void drawPixel(int16_t x, int16_t y, uint16_t color) SSD1963_OVERRIDE;
  void writePixel(int16_t x, int16_t y, uint16_t color) SSD1963_OVERRIDE;

  void drawFastRGBBitmap(int16_t x, int16_t y, const uint16_t *data, int16_t w, int16_t h);
  void drawFastBitmap(int16_t x, int16_t y, const uint8_t *bits, int16_t w, int16_t h, uint16_t color, uint16_t bg);
  void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void fillScreen(uint16_t color) SSD1963_OVERRIDE;

  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) SSD1963_OVERRIDE;
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void writeLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) SSD1963_OVERRIDE;

  void drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size) SSD1963_OVERRIDE;
  void drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size_x, uint8_t size_y) SSD1963_OVERRIDE;

  // SSD1963_cmd.cpp
  bool begin(void);

  void setBacklight(uint8_t brightness);
  void setBacklightConfig(uint8_t pwmFreqDivider  = 0x06);

  void enableDisplay(bool on);
  void invertDisplay(bool i) SSD1963_OVERRIDE;

  void sleep(void);
  void wake(void);

  void setRotation(SSD1963_Rotation::e r) { setRotation(static_cast<uint8_t>(r)); }
  void setMirror(SSD1963_Mirror::e m) { setMirror(static_cast<uint8_t>(m)); }

  void setMirror(uint8_t m);
  void setRotation(uint8_t r) SSD1963_OVERRIDE;

  // SSD1963_pages.cpp
  uint8_t availablePages(void) const;
  uint8_t getPage(void) const;
  uint8_t getShownPage(void) const;

  bool setPage(uint8_t page);
  bool showPage(uint8_t page);

  void nextPage(void);
  void previousPage(void);
  void showNextPage(void);
  void showPreviousPage(void);


protected:

  // SSD1963_16bit.cpp
  void busWrite(uint16_t value, bool rs) SSD1963_INLINE;
  void busData(uint16_t v) const SSD1963_INLINE;
  uint16_t busRead(void);
  
  void writeCommand(uint8_t cmd);
  void writeData(uint16_t data);
  void writeData8(uint8_t data);
  void writeBurst(uint32_t n);
  uint16_t readData(void);
  uint8_t  readData8(void);

  void setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
  void windowInvalidate(void);
  void fillRectRaw(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

  // SSD1963_cmd.cpp
  
  void initController(void);


private:
  uint16_t _winX0;  // Cached column start, 0xFFFF when invalid.
  uint16_t _winY0;  // Cached page start.
  uint16_t _winX1;  // Cached column end.
  uint16_t _winY1;  // Cached page end.

  int16_t _curX;    // Next pixel the GRAM pointer will write, -1 when unknown.
  int16_t _curY;
  int16_t _curEnd;  // Last coordinate of that scan line (X landscape, Y portrait).

  uint8_t  _page;         // Page the drawing calls write to (setPage()).
  uint8_t  _shownPage;    // Page currently visible on the panel (showPage()).
  uint16_t _pageOffsetY;  // Line offset of _page inside the frame buffer.

  uint8_t _brightness;      // Cached brightness value
  uint8_t _pwmFreqDivider;  // Cached PWM frequency divider value

  SSD1963_MADCTL _madctl;  // Cached Memory Access Control register value.

  uint8_t _mirror;  // Current mirror mode

  // SSD1963_16bit.cpp
  void _hwReset(void);

  // SSD1963_driver.cpp
  void _softReset(void);
  void _setPll(uint8_t m, uint8_t n);
  void _setPixelClock(uint32_t lcdcFpr);
  void _setLcdMode(uint16_t width, uint16_t height);
  void _setPanelTiming(const SSD1963Sync &sync);
  void _setPixelInterface(SSD1963_PDIF::e format);
  void _setPwmConf(uint8_t pwm, uint8_t pwmf);
  void _setSleepMode(bool sleep);
  void _setInvertDisplay(bool i);
  void _setEnableDisplay(bool on);
  void _setAddressMode(uint8_t madctl);
  void _setScrollArea(uint16_t tfa, uint16_t vsa, uint16_t bfa);
  void _setScrollStart(uint16_t vsp);

  // SSD1963_16bit.cpp
  void _setColumnAddress(uint16_t x0, uint16_t x1) SSD1963_INLINE;
  void _setPageAddress(uint16_t y0, uint16_t y1) SSD1963_INLINE;
  void _writeMemory(void) SSD1963_INLINE;

};

#endif /* SSD1963_16BIT_H */
