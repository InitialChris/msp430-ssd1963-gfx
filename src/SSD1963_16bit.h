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
 *   L1) Command level: Write and readdata to the bus selecting RS=0/1
 *   L2) Controller level -> Procedures defined following the SD1963 datasheet
 *   
 * Adafruit_GFX override -> drawPixel() and write*() methods
 * 
 * To maximize performance while retaining flexibility, the driver is configured
 * via a static const struct named SSD1963_Config inside SSD1963_Config.h,
 * which must be placed in your project's include path.
 * See SSD1963_hw.h for an example configuration.
 */

#ifndef SSD1963_16BIT_H
#define SSD1963_16BIT_H

#include <Arduino.h>
#include <Adafruit_GFX.h>

#include "SSD1963_hw.h"

// Included as a static const configuration object from the project's include path
// to avoid runtime indirection overhead on GPIO reads and writes.
// TODO: Explore template-based configuration to gain flexibility without sacrificing speed.
#include "SSD1963_Config.h"


// GCC 4.6 (Energia toolchain) does not support the C++11 'override' keyword
#if defined(__GNUC__) && ((__GNUC__ > 4) || (__GNUC__ == 4 && __GNUC_MINOR__ >= 7))
  #define SSD1963_OVERRIDE override
#else
  #define SSD1963_OVERRIDE
#endif

// At -Os GCC 4.6 refuses to inline a function that contains a branch, which also
// blocks constant folding. busWrite() is called only by the three command-level
// wrappers, always with a constant rs, so forcing it gives three copies with the
// RS level folded in: no call, no branch, ~20 cycles less per byte.
#if defined(__GNUC__)
  #define SSD1963_INLINE __attribute__((always_inline))
#else
  #define SSD1963_INLINE
#endif

// Since GCC 4.6 builds with gnu++98 by default, 'enum class' would require -std=gnu++0x.
// To avoid that, a namespace with a plain enum is used instead to keep the same scoped spelling
// as a C++11 enum class.

// Rotation selector
namespace SSD1963_Rotation {
  enum e {
    DEG_0   = 0,
    DEG_90  = 1,
    DEG_180 = 2,
    DEG_270 = 3
  };
}

// Mirroring selector
namespace SSD1963_Mirror {
  enum e {
    NONE      = 0x00,
    MIRROR_X  = 0x01,
    MIRROR_Y  = 0x02,
    MIRROR_XY = 0x03
  };
}

class SSD1963_16bit : public Adafruit_GFX {
public:
  SSD1963_16bit(int16_t w = (int16_t)SSD1963_Config.width,
                int16_t h = (int16_t)SSD1963_Config.height);

  bool begin(void);
  void reset(void);   
  void setAddressMode(uint8_t madctl);
  void setBacklight(uint8_t brightness, uint8_t pwmFreqDivider = 0x06);
  void enableDisplay(bool on);
  void sleep(void);
  void wake(void);

  void setMirror(uint8_t m);
  void setRotation(SSD1963_Rotation::e r) { setRotation(static_cast<uint8_t>(r)); }
  void setMirror(SSD1963_Mirror::e m) { setMirror(static_cast<uint8_t>(m)); }

  void pushColors(const uint16_t *data, uint32_t n);
  void pushColors(const uint16_t *data, int16_t w, int16_t h);
  
  void writeRect(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data);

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


protected:
  // L0: bus-level
  void busWrite(uint16_t value, bool rs) SSD1963_INLINE;

  uint16_t busRead(void);

  void busData(uint16_t v) const SSD1963_INLINE {
    *SSD1963_Config.lo.out = (uint8_t)v;
    *SSD1963_Config.hi.out = (uint8_t)(v >> 8);
  }

  // L1: command-level
  void writeCommand(uint8_t cmd);

  void writeData(uint16_t data);
  void writeData8(uint8_t data);

  uint16_t readData(void);
  uint8_t  readData8(void);

  // L2: controller-level
  void initController(void);
  void setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
  void windowInvalidate(void);
  void fillRectRaw(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

  // Solid fill, data held on the bus: only WR is toggled from here on.
  void streamSolid(uint32_t n);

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
  
  void _applyMadctl();

  // Rotation table for 0x36: only the documented bits (A7 page order,
  // A6 column order, A5 page/column swap, A3 RGB/BGR). Defined in the .cpp
  // because GCC 4.6 cannot initialise a static member array in-class.
  static const uint8_t SSD1963_MADCTL_ROT[4];

};

#endif /* SSD1963_16BIT_H */
