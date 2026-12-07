/*
 * SSD1963_16bit.h - driver for SSD1963-based TFTs on 16-bit 8080 parallel bus
 * Tested on MSP430F5529 + Energia + Adafruit_GFX 2.0.0
 * ---------------------------------------------------------------------------
 * 
 * Adafruit GFX requires only one method defined by the driver: drawPixel(x, y, color) with RGB565 color.
 * Everything else (lines, circles, text, bitmaps, clipping) is calculated by GFX and is passed here through the write*() methods.
 * 
 * The class is designed on three levels plus the override of Adafruit_GFX methods:
 *   L0) Bus level: busWrite() -> puts 16 bits on the ports and strobes WR
 *   L1) Command level: writeCommand()/writeData8()/writeData16() -> Write data to the bus selecting RS=0/1
 *   L2) Controller level -> Procedures defined following the SD1963 datasheet
 *   
 * Adafruit_GFX override -> drawPixel() and write*() methods
 */

#ifndef SSD1963_16BIT_H
#define SSD1963_16BIT_H

#include <Arduino.h>
#include <Adafruit_GFX.h>

// Provide an SSD1963_defs.h header with pin definitions in the project's
// include/ folder (see the bus_examples/ directory for reference templates).
#ifndef SSD1963_BUS_PRESENT
  #include "SSD1963_defs.h"
#endif

#if !defined(SSD1963_WIDTH) || !defined(SSD1963_HEIGHT)
  #warning "SSD1963_WIDTH and SSD1963_HEIGHT are not defined. Assuming 480x272 pixels."
  #define SSD1963_WIDTH 480
  #define SSD1963_HEIGHT 272
#endif


// GCC 4.6 (Energia toolchain) does not support the C++11 'override' keyword
#if defined(__GNUC__) && ((__GNUC__ > 4) || (__GNUC__ == 4 && __GNUC_MINOR__ >= 7))
  #define SSD1963_OVERRIDE override
#else
  #define SSD1963_OVERRIDE
#endif

// Rotation and mirroring selectors, spelled as "scoped" enums without
// needing C++11: the namespace keeps the SSD1963_Rotation::DEG_90 spelling
// (GCC 4.6 / Energia builds with gnu++98 by default, and a plain `enum class`
// would force -std=gnu++0x on every sketch that includes this header).
namespace SSD1963_Rotation {
  enum e {
    DEG_0   = 0,
    DEG_90  = 1,
    DEG_180 = 2,
    DEG_270 = 3
  };
}

namespace SSD1963_Mirror {
  enum e {
    NONE      = 0x00,
    MIRROR_X  = 0x01,
    MIRROR_Y  = 0x02,
    MIRROR_XY = 0x03
  };
}

// Ensure to include the correct defs file for your platform called "SSD1963_defs.h" in the include path.
class SSD1963_16bit : public Adafruit_GFX {
public:
  SSD1963_16bit(int16_t w = SSD1963_WIDTH, int16_t h = SSD1963_HEIGHT);
  void begin(void);
  void reset(void);   
  void setAddressMode(uint8_t madctl);
  // brightness 0..255 = duty; pwmFreqDivider = PWMF of 0xBE (f_PWM = PLL/(256*PWMF)/256).
  void setBacklight(uint8_t brightness, uint8_t pwmFreqDivider = 0x06);
  void enableDisplay(bool on);
  void sleep(void);
  void wake(void);

  /* ----- Adafruit_GFX override ----- */
  void drawPixel(int16_t x, int16_t y, uint16_t color) SSD1963_OVERRIDE;

  void writePixel(int16_t x, int16_t y, uint16_t color) SSD1963_OVERRIDE;
  void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) SSD1963_OVERRIDE;
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void writeLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) SSD1963_OVERRIDE;


  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) SSD1963_OVERRIDE;
  void fillScreen(uint16_t color) SSD1963_OVERRIDE;

  void setRotation(uint8_t r) SSD1963_OVERRIDE;
  void invertDisplay(bool i) SSD1963_OVERRIDE;

  void drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size) SSD1963_OVERRIDE;
  void drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size_x, uint8_t size_y) SSD1963_OVERRIDE;

  /* ----- Extra ----- */
  void setMirror(uint8_t m);

  void setRotation(SSD1963_Rotation::e r) { setRotation(static_cast<uint8_t>(r)); }
  void setMirror(SSD1963_Mirror::e m) { setMirror(static_cast<uint8_t>(m)); }

  void pushColors(const uint16_t *data, uint32_t n);
  void pushColors(const uint16_t *data, int16_t w, int16_t h);
  
  void writeRect(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data);

protected:
  // L0: bus-level
  void busWrite(uint16_t value, bool rs);

  // L1: command-level
  void writeCommand(uint8_t cmd);
  void writeData8(uint8_t data);
  void writeData16(uint16_t data);

  // L2: controller-level
  void initController(void);
  void setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
  void windowInvalidate(void);
  void fillRectRaw(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

private:
  // Window currently loaded in the controller, in *physical* column/page
  // coordinates (after the 90/270 swap). _winX0 == 0xFFFF means "none".
  uint16_t _winX0;
  uint16_t _winY0;
  uint16_t _winX1;
  uint16_t _winY1;

  // Panel flip bits requested through setMirror() (SSD1963_Mirror).
  // The rotation itself lives in Adafruit_GFX::rotation: 0x36 is always
  // recomputed from those two, so no shadow copy of it is kept here.
  uint8_t _mirror;

  // Recompute 0x36 from Adafruit_GFX::rotation and _mirror and send it.
  void _applyMadctl();

  // Rotation table for 0x36: only the documented bits (A7 page order,
  // A6 column order, A5 page/column swap, A3 RGB/BGR). Defined in the .cpp
  // because GCC 4.6 cannot initialise a static member array in-class.
  static const uint8_t SSD1963_MADCTL_ROT[4];

};

#endif /* SSD1963_16BIT_H */
