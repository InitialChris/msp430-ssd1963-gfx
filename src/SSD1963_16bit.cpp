// SSD1963_16bit.cpp
// Per pixel path of SSD1963_16bit: bus, GRAM window, streaming, GFX primitives.

#include "SSD1963_16bit.h"

uint8_t SSD1963Pin::sink;   // scratch target for unconnected pins

SSD1963_16bit::SSD1963_16bit(int16_t w, int16_t h) : Adafruit_GFX(w, h) {

  _winX0 = 0xFFFF;   // 0xFFFF can never be a real column start: "invalid"
  _winY0 = 0;
  _winX1 = 0;
  _winY1 = 0;

  _page = 0;
  _shownPage = 0;
  _pageOffsetY = 0;

  _curX = -1;
  _curY = 0;
  _curEnd = 0;

  _mirror = 0;
  _brightness = 0;
  _pwmFreqDivider = 0x06; 

  _madctl.raw = 0x00;
}

// --------------------------------------------------------------------------
// Bus layer
// --------------------------------------------------------------------------

// Write a 16-bit value to the controller, with RS = 0 for command, RS = 1 for data.
inline void SSD1963_16bit::busWrite(uint16_t value, bool rs) {
  rs ? SSD1963_Config.rs.high() : SSD1963_Config.rs.low();
  SSD1963_Config.cs.low();

  SSD1963_Config.lo.set((uint8_t)value);
  SSD1963_Config.hi.set((uint8_t)(value >> 8));

  SSD1963_Config.wr.strobe();
  SSD1963_Config.cs.high();
}

// Read a 16-bit value from the controller.
uint16_t SSD1963_16bit::busRead(void) {
  SSD1963_Config.rs.high();          // every readable register answers as data

  SSD1963_Config.lo.input();
  SSD1963_Config.hi.input();

  SSD1963_Config.cs.low();
  SSD1963_Config.rd.low();
  // tPWCSL/tACC are <= 35 ns typical: the store that just ran covers them at
  // any CPU clock this driver is used with, so no delay loop is needed.

  uint8_t lo = SSD1963_Config.lo.read();
  uint8_t hi = SSD1963_Config.hi.read();

  SSD1963_Config.rd.high();          // tPWCSH = 80 ns: the next store covers it
  SSD1963_Config.cs.high();

  SSD1963_Config.lo.output();
  SSD1963_Config.hi.output();

  return (uint16_t)lo | ((uint16_t)hi << 8);
}

// Puts 16 bits on the two data ports.
void SSD1963_16bit::busData(uint16_t v) const {
  *SSD1963_Config.lo.out = (uint8_t)v;
  *SSD1963_Config.hi.out = (uint8_t)(v >> 8);
}

// Reset the controller.
void SSD1963_16bit::_hwReset(void) {
  // RST is active low. Datasheet asks >= 5 ms low before release;
  SSD1963_Config.rst.low();
  delay(10);
  SSD1963_Config.rst.high();
  windowInvalidate();   // hardware reset restores 0x2A/0x2B to POR
  delay(20);
}

// --------------------------------------------------------------------------
// Command and data helpers
// --------------------------------------------------------------------------

// Write a command to the controller.
void SSD1963_16bit::writeCommand(uint8_t cmd) {
  // Command are always 8-bit, so the upper byte is zero
  busWrite((uint16_t)cmd, false);   // RS = 0, D7..D0 = cmd
}

// Write a 16-bit word to the controller.
void SSD1963_16bit::writeData(uint16_t data) {
  busWrite(data, true);             // RS = 1, D15..D0 = data
}

// Write one byte to the controller.
void SSD1963_16bit::writeData8(uint8_t data) {
  writeData((uint16_t)data);
}

// Cycle the WR# pin n times.
// Caller must have set RS high already: w0/w1 are whole port writes.
void SSD1963_16bit::writeBurst(uint32_t n) {
  // The WR# port and mask are read once.
  volatile uint8_t *wp = SSD1963_Config.wr.out;
  const uint8_t wm = SSD1963_Config.wr.mask;
  const uint8_t w0 = (uint8_t)(*wp & ~wm);
  const uint8_t w1 = (uint8_t)(w0 | wm);

  uint32_t left = n;
  while (left) {
    uint16_t chunk = (left > 0xFFFFUL) ? 0xFFFF : (uint16_t)left;
    left -= chunk;
    while (chunk >= 8) {
      *wp = w0; *wp = w1; *wp = w0; *wp = w1;
      *wp = w0; *wp = w1; *wp = w0; *wp = w1;
      *wp = w0; *wp = w1; *wp = w0; *wp = w1;
      *wp = w0; *wp = w1; *wp = w0; *wp = w1;
      chunk -= 8;
    }
    while (chunk--) {
      *wp = w0;
      *wp = w1;
    }
  }
}

// Read one 16-bit word back from the controller.
uint16_t SSD1963_16bit::readData(void) {
  return busRead();
}

// Read one byte back from the controller.
uint8_t SSD1963_16bit::readData8(void) {
  return (uint8_t)readData();
}

// --------------------------------------------------------------------------
// GRAM Window helpers
// --------------------------------------------------------------------------

/**
 * @brief Opens a GRAM write window, or rewinds the open one.
 * @param x0 Left edge, logical coordinates.
 * @param y0 Top edge, logical coordinates.
 * @param x1 Right edge, logical coordinates.
 * @param y1 Bottom edge, logical coordinates.
 * @note If the coordinates match the cached window, only write_memory_start is sent, which
 *       rewinds the address pointer to the start of the window.
*/
void SSD1963_16bit::setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  _curX = -1;   // whoever opened this window may stream into it

  // Swap X/Y in software for 90/270 deg rotations.
  if (rotation & 0x01) {
    uint16_t tmp = x0; x0 = y0; y0 = tmp;
    tmp = x1; x1 = y1; y1 = tmp;
  }

  // Mirror the target window bounds within the single-page coordinates
  //    to match the reverse write auto-increment (A[6] / A[7] in 0x36).
  if (_madctl.bits.colAddrOrder) {
    uint16_t nx0 = (uint16_t)(WIDTH - 1 - x1);
    uint16_t nx1 = (uint16_t)(WIDTH - 1 - x0);
    x0 = nx0;
    x1 = nx1;
  }
  if (_madctl.bits.pageAddrOrder) {
    uint16_t ny0 = (uint16_t)(HEIGHT - 1 - y1);
    uint16_t ny1 = (uint16_t)(HEIGHT - 1 - y0);
    y0 = ny0;
    y1 = ny1;
  }

  // Offset the page address into the frame buffer block of the write page
  if (_pageOffsetY) {
    y0 = (uint16_t)(y0 + _pageOffsetY);
    y1 = (uint16_t)(y1 + _pageOffsetY);
  }

  if (x0 == _winX0 && y0 == _winY0 && x1 == _winX1 && y1 == _winY1) {
    _writeMemory();   // memory write: rewind to the start of the window
    return;
  }

  _setColumnAddress(x0, x1);
  _setPageAddress(y0, y1);
  _writeMemory();

  _winX0 = x0;
  _winY0 = y0;
  _winX1 = x1;
  _winY1 = y1;
}

/**
 * @brief Forgets the cached window, so the next setAddrWindow() reprograms it.
 */
void SSD1963_16bit::windowInvalidate(void) {
  _winX0 = 0xFFFF;
  _curX = -1;
}

// --------------------------------------------------------------------------
// Streaming helpers
// --------------------------------------------------------------------------

/**
 * @brief Latch one pixel and pulse WR#, with the ports already in registers.
 * @note File-local and forced inline: there is no LTO in this toolchain, so a
 *       call per pixel would cost more than the stores it saves.
 */
static SSD1963_INLINE void emitPixel(volatile uint8_t *lp, volatile uint8_t *hp, volatile uint8_t *wp, uint8_t w0,
                                     uint8_t w1, uint16_t v) {
  *lp = (uint8_t)v;
  *hp = (uint8_t)(v >> 8);
  *wp = w0;   // WR# low
  *wp = w1;   // WR# high: the controller latches on this edge
}

/**
 * @brief Streams one scan of a glyph: `n` bits, each repeated `scale` times.
 * @param bits Bit 0 is the first pixel of the scan, bit 1 the second, and so on.
 * @param n Bits to consume.
 * @param scale Pixels per bit (the font scale along the scan direction).
 * @param fg Colour for a set bit, @p bg for a clear one.
 * @note Two things are deliberate here. The bit pointer is shifted by one, not
 *       by a variable count: the MSP430 has no variable shift instruction, so
 *       `bits >> i` compiles into a loop. And the scale is a repeat loop, not a
 *       multiply: a variable multiply would call the library from inside the
 *       glyph.
 */
static SSD1963_INLINE void emitPattern(volatile uint8_t *lp, volatile uint8_t *hp, volatile uint8_t *wp, uint8_t w0,
                                       uint8_t w1, uint8_t bits, uint8_t n, uint8_t scale, uint16_t fg, uint16_t bg) {
  // Scale 1 is by far the common case (body text) and gets its own loop: the
  // generic one reloads `scale` from the stack on every single pixel.
  if (scale == 1) {
    while (n--) {
      const uint16_t v = (bits & 1U) ? fg : bg;
      bits >>= 1;
      *lp = (uint8_t)v;
      *hp = (uint8_t)(v >> 8);
      *wp = w0;
      *wp = w1;
    }
    return;
  }

  while (n--) {
    const uint16_t v = (bits & 1U) ? fg : bg;
    bits >>= 1;
    *lp = (uint8_t)v;
    *hp = (uint8_t)(v >> 8);
    uint8_t k = scale;
    do {
      *wp = w0;
      *wp = w1;
    } while (--k);
  }
}

/**
 * @brief Streams a linear run of pixels into the open GRAM window.
 * @param data Source buffer, `n` pixels in GRAM order.
 * @param n Pixel count.
 * @note The ports and the two WR# register values are read once, exactly as
 *       writeBurst() does, so the loop reduces to two data stores and two
 *       strobe stores per pixel instead of a read-modify-write of PxOUT.
 */
void SSD1963_16bit::pushColors(const uint16_t *data, uint32_t n) {
  if (!data || !n) return;

  volatile uint8_t *const lp = SSD1963_Config.lo.out;
  volatile uint8_t *const hp = SSD1963_Config.hi.out;
  volatile uint8_t *const wp = SSD1963_Config.wr.out;
  const uint8_t wm = SSD1963_Config.wr.mask;

  // w0/w1 are whole port writes, so they must be sampled after rs.high(): with
  // a shared bus (RS and WR on one port) sampling them first sent every pixel
  // as a command.
  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();

  const uint8_t w0 = (uint8_t)(*wp & ~wm);
  const uint8_t w1 = (uint8_t)(w0 | wm);

  // Chunked so the inner counter stays 16 bit: a 32-bit decrement would cost
  // two extra cycles on every pixel.
  uint32_t left = n;
  while (left) {
    uint16_t chunk = (left > 0xFFFFUL) ? 0xFFFF : (uint16_t)left;
    left -= chunk;
    while (chunk--) {
      emitPixel(lp, hp, wp, w0, w1, *data++);
    }
  }

  SSD1963_Config.cs.high();
  // The window is deliberately left cached and the address pointer at the end of
  // the window, so a following fill of the same rectangle restarts it with 0x2C.
}

/**
 * @brief Streams a row-major w x h buffer into the open GRAM window.
 * @param data Source buffer, w * h pixels.
 * @param w Width in pixels.
 * @param h Height in pixels.
 * @note At 90/270 degrees the GRAM scans logical Y first, so the buffer is
 *       sent column by column to compensate.
 */
void SSD1963_16bit::pushColors(const uint16_t *data, int16_t w, int16_t h) {
  if (!data || w <= 0 || h <= 0) return;

  // Landscape: GRAM order equals the buffer order, so it is a plain run.
  if (!(rotation & 0x01)) {
    pushColors(data, (uint32_t)w * (uint32_t)h);
    return;
  }

  // Portrait: the window scans logical Y first, so the row-major buffer has to
  // be walked column by column. Same hoisting as pushColors(data, n).
  volatile uint8_t *const lp = SSD1963_Config.lo.out;
  volatile uint8_t *const hp = SSD1963_Config.hi.out;
  volatile uint8_t *const wp = SSD1963_Config.wr.out;
  const uint8_t wm = SSD1963_Config.wr.mask;

  // Same order as pushColors(data, n): RS first, then sample the strobe levels.
  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();

  const uint8_t w0 = (uint8_t)(*wp & ~wm);
  const uint8_t w1 = (uint8_t)(w0 | wm);

  for (int16_t col = 0; col < w; col++) {
    const uint16_t *p = data + col;
    int16_t row = h;
    while (row--) {
      emitPixel(lp, hp, wp, w0, w1, *p);
      p += w;
    }
  }

  SSD1963_Config.cs.high();
}
/**
 * @brief Open window plus solid stream: the fast path of every fill.
 * @param x Left edge, logical coordinates.
 * @param y Top edge, logical coordinates.
 * @param w Width in pixels, must be positive.
 * @param h Height in pixels, must be positive.
 * @param color RGB565 colour.
 * @note Assumes the rectangle is already clipped. CS# stays low for the whole
 *       run and the window is left cached on purpose.
 */
void SSD1963_16bit::fillRectRaw(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (w <= 0 || h <= 0) return;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1),
                (uint16_t)(y + h - 1));

  uint32_t n = (uint32_t)w * (uint32_t)h;

  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();      // keep CS# low for the whole stream: one edge, not one per pixel
  busData(color);
  writeBurst(n);

  SSD1963_Config.cs.high();
  // No invalidation: the window bounds are still loaded, so the next identical
  // fill only needs 0x2C to restart at (SC, SP).
}


// --------------------------------------------------------------------------
// Adafruit_GFX primitives
// --------------------------------------------------------------------------

/**
 * @brief Draws one clipped RGB565 pixel.
 * @param x Horizontal coordinate.
 * @param y Vertical coordinate.
 * @param color RGB565 colour.
 * @note Consecutive pixels share one window: after the first, the controller
 *       advances the GRAM address by itself and only the colour goes out. A
 *       pixel that does not follow the open scan line pays the window program
 *       (0x2A/0x2B/0x2C).
 */
void SSD1963_16bit::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (x < 0 || y < 0 || x >= _width || y >= _height) return;

  // Hit: the GRAM pointer already sits on this pixel (the address increases by
  // itself inside the open window), so only the colour goes out.
  if (x == _curX && y == _curY) {
    writeData(color);
    if (rotation & 0x01) {
      if (y < _curEnd) _curY = (int16_t)(y + 1);
      else _curX = -1;
    } else {
      if (x < _curEnd) _curX = (int16_t)(x + 1);
      else _curX = -1;
    }
    return;
  }

  // Miss: open the window to the end of the scan line instead of 1x1, at no
  // extra cost (same three commands, same two coordinate bytes each), so the
  // pixels that follow in a loop hit the fast path above.
  if (rotation & 0x01) {
    _curEnd = (int16_t)(_height - 1);
    setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)_curEnd);
    _curX = x;
    _curY = (y < _curEnd) ? (int16_t)(y + 1) : -1;
  } else {
    _curEnd = (int16_t)(_width - 1);
    setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)_curEnd, (uint16_t)y);
    _curX = (x < _curEnd) ? (int16_t)(x + 1) : -1;
    _curY = y;
  }
  writeData(color);
}

/**
 * @brief Alias of drawPixel(), kept for Adafruit_GFX.
 * @param x Horizontal coordinate.
 * @param y Vertical coordinate.
 * @param color RGB565 colour.
 * @note Alias of drawPixel(), with the same window reuse.
 */
void SSD1963_16bit::writePixel(int16_t x, int16_t y, uint16_t color) {
  drawPixel(x, y, color);
}

/**
 * @brief Draws a w x h RGB565 bitmap at (x, y).
 * @param x Left edge of the destination rectangle.
 * @param y Top edge of the destination rectangle.
 * @param data Row-major source buffer in RAM, w * h pixels, RGB565.
 * @param w Width in pixels.
 * @param h Height in pixels.
 * @note Same argument order as Adafruit_GFX::drawRGBBitmap().
 * @note Opaque: every pixel is written, there is no colour key or mask.
 * @note The rectangle must be fully inside the display: there is no clipping
 *       and an out-of-bounds call is silently ignored instead.
 */
void SSD1963_16bit::drawFastRGBBitmap(int16_t x, int16_t y, const uint16_t *data, int16_t w, int16_t h) {
  if (w <= 0 || h <= 0 || !data) return;
  if (x < 0 || y < 0 || x + w > _width || y + h > _height) return;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
  pushColors(data, w, h);
}

/**
 * @brief Draws a w x h 1-bit bitmap at (x, y), with a background colour.
 * @param x Left edge of the destination rectangle.
 * @param y Top edge of the destination rectangle.
 * @param bits Row-major source buffer, MSB first, rows padded to whole bytes.
 * @param w Width in pixels.
 * @param h Height in pixels.
 * @param color RGB565 colour of the set bits.
 * @param bg RGB565 colour of the cleared bits.
 * @note Same argument order as Adafruit_GFX::drawBitmap() with a background.
 */
void SSD1963_16bit::drawFastBitmap(int16_t x, int16_t y, const uint8_t *bits, int16_t w, int16_t h, uint16_t color,
                                   uint16_t bg) {
  if (w <= 0 || h <= 0 || !bits) return;
  if (x < 0 || y < 0 || x + w > _width || y + h > _height) return;

  const uint16_t byteWidth = (uint16_t)((w + 7) / 8);

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));

  volatile uint8_t *const lp = SSD1963_Config.lo.out;
  volatile uint8_t *const hp = SSD1963_Config.hi.out;
  volatile uint8_t *const wp = SSD1963_Config.wr.out;
  const uint8_t wm = SSD1963_Config.wr.mask;

  // RS before the strobe levels are sampled (see pushColors).
  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();

  const uint8_t w0 = (uint8_t)(*wp & ~wm);
  const uint8_t w1 = (uint8_t)(w0 | wm);

  if (rotation & 0x01) {
    // Portrait: the window scans logical Y first, so walk the bitmap column by
    // column and pick one bit out of each row byte.
    for (int16_t i = 0; i < w; i++) {
      const uint8_t mask = (uint8_t)(0x80 >> (i & 7));
      const uint8_t *p = bits + (i >> 3);
      for (int16_t j = 0; j < h; j++) {
        emitPixel(lp, hp, wp, w0, w1, (*p & mask) ? color : bg);
        p += byteWidth;
      }
    }
  } else {
    for (int16_t j = 0; j < h; j++) {
      const uint8_t *src = bits + (uint32_t)j * byteWidth;
      int16_t i = 0;
      while (i < w) {
        uint8_t byte = *src++;
        int16_t n = (int16_t)(w - i);
        if (n > 8) n = 8;
        i = (int16_t)(i + n);
        while (n--) {
          emitPixel(lp, hp, wp, w0, w1, (byte & 0x80) ? color : bg);
          byte = (uint8_t)(byte << 1);
        }
      }
    }
  }

  SSD1963_Config.cs.high();
}

/**
   * @brief Same as fillRect(), kept for Adafruit_GFX.
   * @param x Left edge.
   * @param y Top edge.
   * @param w Width in pixels.
   * @param h Height in pixels.
   * @param color RGB565 colour.
   */
void SSD1963_16bit::writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  fillRect(x, y, w, h, color);
}

/**
 * @brief Clipped solid rectangle, streamed as one window.
 * @param x Left edge.
 * @param y Top edge.
 * @param w Width; a rectangle partly outside the display is clipped.
 * @param h Height; a rectangle partly outside the display is clipped.
 * @param color RGB565 colour.
 */
void SSD1963_16bit::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  if (x >= _width || y >= _height) return;
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > _width)  w = _width - x;
  if (y + h > _height) h = _height - y;
  if (w <= 0 || h <= 0) return;

  fillRectRaw(x, y, w, h, color);
}

/**
 * @brief Fills the whole drawing surface with one colour.
 * @param color RGB565 colour.
 * @note Equivalent to fillRect(0, 0, width(), height(), color).
 */
void SSD1963_16bit::fillScreen(uint16_t color) {
  fillRect(0, 0, _width, _height, color);
}

/**
 * @brief Clipped horizontal line, streamed as one solid run.
 * @param x Left edge.
 * @param y Row of the line.
 * @param w Length in pixels.
 * @param color RGB565 colour.
 */
void SSD1963_16bit::writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  if (w <= 0) return;
  if (y < 0 || y >= _height) return;
  if (x >= _width) return;
  if (x < 0) { w += x; x = 0; }
  if (x + w > _width) w = _width - x;
  if (w <= 0) return;

  fillRectRaw(x, y, w, 1, color);
}

/**
 * @brief Clipped vertical line, streamed as one solid run.
 * @param x Column of the line.
 * @param y Top edge.
 * @param h Length in pixels.
 * @param color RGB565 colour.
 */
void SSD1963_16bit::writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
  if (h <= 0) return;
  if (x < 0 || x >= _width) return;
  if (y >= _height) return;
  if (y < 0) { h += y; y = 0; }
  if (y + h > _height) h = _height - y;
  if (h <= 0) return;

  fillRectRaw(x, y, 1, h, color);
}

/**
   * @brief Bresenham line that streams the pixels sharing a scan row.
   * @param x0 Start point, horizontal coordinate.
   * @param y0 Start point, vertical coordinate.
   * @param x1 End point, horizontal coordinate.
   * @param y1 End point, vertical coordinate.
   * @param color RGB565 colour.
   * @note Automatically detects horizontal and vertical lines for faster drawing.
   */
void SSD1963_16bit::writeLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
  // Axis-aligned lines: one window for the whole span. This is the path
  // Adafruit_GFX::drawLine() takes, through drawFastHLine()/drawFastVLine().
  if (y0 == y1) {
    if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; }
    fillRect(x0, y0, (int16_t)(x1 - x0 + 1), 1, color);
    return;
  }
  if (x0 == x1) {
    if (y0 > y1) { int16_t t = y0; y0 = y1; y1 = t; }
    fillRect(x0, y0, 1, (int16_t)(y1 - y0 + 1), color);
    return;
  }

  // Walk the fastest axis, accumulating runs along the slow one.
  const bool steep = ((y1 > y0) ? (y1 - y0) : (y0 - y1)) >
                     ((x1 > x0) ? (x1 - x0) : (x0 - x1));
  if (steep) {
    int16_t t = x0; x0 = y0; y0 = t;
    t = x1; x1 = y1; y1 = t;
  }
  if (x0 > x1) {
    int16_t t = x0; x0 = x1; x1 = t;
    t = y0; y0 = y1; y1 = t;
  }

  const int16_t dx = (int16_t)(x1 - x0);
  const int16_t dy = (int16_t)((y1 > y0) ? (y1 - y0) : (y0 - y1));
  const int16_t ystep = (y0 < y1) ? 1 : -1;

  int16_t err = (int16_t)(dx / 2);
  int16_t y = y0;
  int16_t runX = x0;   // first pixel of the run being accumulated
  int16_t runY = y0;   // its row, in this (possibly transposed) frame

  for (int16_t x = x0; x <= x1; x++) {
    if (y != runY) {                        // row changed: flush the pending run
      if (steep) fillRect(runY, runX, 1, (int16_t)(x - runX), color);
      else       fillRect(runX, runY, (int16_t)(x - runX), 1, color);
      runY = y;
      runX = x;
    }
    err -= dy;
    if (err < 0) {
      y += ystep;
      err += dx;
    }
  }
  if (steep) fillRect(runY, runX, 1, (int16_t)(x1 + 1 - runX), color);
  else       fillRect(runX, runY, (int16_t)(x1 + 1 - runX), 1, color);
}


// --------------------------------------------------------------------------
// Adafruit_GFX DrawChar() acceleration
// --------------------------------------------------------------------------

// Adafruit_GFX draws a character pixel by pixel (or in small filled runs),
// so with this driver every pixel would open its own address window: measured
// 25.8 us per drawPixel, i.e. ~1.24 ms for one size-1 character.
//
// Here the whole character cell (6 * size_x wide, 8 * size_y tall) is opened
// as ONE window and every pixel of the cell is streamed into it, background
// included. The classic 5x8 font is column major with bit 0 = top row.
//
// Measured: 91 us for a size-1 character, ~13x less than the per-pixel path.
// 15 us of that is the window itself; the rest is 48 pixels at the streaming
// floor (two data stores and two strobe stores each).

/**
 * @brief Draws a character with uniform scaling.
 * @param x Left edge of the character cell.
 * @param y Top edge of the character cell.
 * @param c Character code.
 * @param color RGB565 foreground colour.
 * @param bg RGB565 background colour.
 * @param size Scale factor, same for both axes.
 * @note Falls back to Adafruit_GFX::drawChar() for custom fonts, a zero
 *       scale, a cell outside the display, or when bg equals color.
 */
void SSD1963_16bit::drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size) {
  drawChar(x, y, c, color, bg, size, size);
}

/**
 * @brief Draws a character by streaming its 6x8 cell as one window.
 * @param x Left edge of the character cell.
 * @param y Top edge of the character cell.
 * @param c Character code.
 * @param color RGB565 foreground colour.
 * @param bg RGB565 background colour.
 * @param size_x Horizontal scale factor.
 * @param size_y Vertical scale factor.
 * @note Falls back to Adafruit_GFX::drawChar() for custom fonts, a zero
 *       scale, a cell outside the display, or when bg equals color.
 */
void SSD1963_16bit::drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size_x, uint8_t size_y) {
  if (!_utf8) c &= 0xFF;

  const int16_t w = (int16_t)(6 * size_x);
  const int16_t h = (int16_t)(8 * size_y);

  // Fallback to Adafruit_GFX::drawChar() for non-standard fonts, zero size, out-of-bounds, or background == foreground (no fill).
  if (gfxFont || size_x == 0 || size_y == 0 || c > 255 || bg == color ||
      x < 0 || y < 0 ||
      (int16_t)(x + w) > _width || (int16_t)(y + h) > _height) {
    Adafruit_GFX::drawChar(x, y, c, color, bg, size_x, size_y);
    return;
  }

  if (!_cp437 && (c >= 176)) c++;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1),
                (uint16_t)(y + h - 1));

  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();

  uint8_t g[5];
  for (uint8_t i = 0; i < 5; i++) g[i] = Adafruit_GFX::glyphColumn((uint8_t)c, i);

  // Ports and strobe levels hoisted out of the loops: from here on a pixel is
  // two data stores and two strobe stores, like writeBurst().
  volatile uint8_t *const lp = SSD1963_Config.lo.out;
  volatile uint8_t *const hp = SSD1963_Config.hi.out;
  volatile uint8_t *const wp = SSD1963_Config.wr.out;
  const uint8_t wm = SSD1963_Config.wr.mask;
  const uint8_t w0 = (uint8_t)(*wp & ~wm);
  const uint8_t w1 = (uint8_t)(w0 | wm);

  if (rotation & 0x01) {
    // Portrait: the window scans logical Y first and the font is already
    // column-major, so one font column is one scan of eight pixels. With a
    // scale, each column is repeated size_x times along the scan axis and each
    // pixel stands for size_y pixels across it.
    const uint8_t scale = (uint8_t)size_y;
    for (uint8_t i = 0; i < 6; i++) {
      const uint8_t colBits = (i < 5) ? g[i] : 0x00;
      for (uint8_t xx = 0; xx < size_x; xx++) {
        emitPattern(lp, hp, wp, w0, w1, colBits, 8, scale, color, bg);
      }
    }
  } else {
    // Landscape: the window scans logical X first, so the font has to be
    // transposed row by row. The five column bytes are shifted in place, which
    // gives the six bits of the current row in a few cycles.
    uint8_t c0 = g[0], c1 = g[1], c2 = g[2], c3 = g[3], c4 = g[4];
    const uint8_t scale = (uint8_t)size_x;
    for (uint8_t j = 0; j < 8; j++) {
      const uint8_t bits = (uint8_t)((c0 & 1U) | ((c1 & 1U) << 1) |
                                     ((c2 & 1U) << 2) | ((c3 & 1U) << 3) |
                                     ((c4 & 1U) << 4));
      c0 >>= 1; c1 >>= 1; c2 >>= 1; c3 >>= 1; c4 >>= 1;
      for (uint8_t yy = 0; yy < size_y; yy++) {
        emitPattern(lp, hp, wp, w0, w1, bits, 6, scale, color, bg);
      }
    }
  }

  SSD1963_Config.cs.high();
}


// --------------------------------------------------------------------------
// Address mode commands (for the other commands see SSD1963_driver.cpp)
// --------------------------------------------------------------------------

// These commands live here because the Adafruit_GFX primitives inline them.

/**
 * @brief Set the column address of the frame buffer accessed by the host
 * processor with write_memory_start (0x2C), read_memory_start (0x2E),
 * write_memory_continue (0x3C) and read_memory_continue (0x3E).
 * 
 * @param x0 Start column number
 * @param x1 End column number
 */
void SSD1963_16bit::_setColumnAddress(uint16_t x0, uint16_t x1) {
  writeCommand(0x2A);   // CMD: set_column_address
  writeData8((uint8_t)(x0 >> 8));
  writeData8((uint8_t)(x0 & 0xFF));
  writeData8((uint8_t)(x1 >> 8));
  writeData8((uint8_t)(x1 & 0xFF));
}

/**
 * @brief Set the page address of the frame buffer accessed by the host
 * processor with write_memory_start (0x2C), read_memory_start (0x2E),
 * write_memory_continue (0x3C) and read_memory_continue (0x3E).
 * 
 * @param y0 Start page (row) number
 * @param y1 End page (row) number
 */
void SSD1963_16bit::_setPageAddress(uint16_t y0, uint16_t y1) {
  writeCommand(0x2B);   // CMD: set_page_address
  writeData8((uint8_t)(y0 >> 8));
  writeData8((uint8_t)(y0 & 0xFF));
  writeData8((uint8_t)(y1 >> 8));
  writeData8((uint8_t)(y1 & 0xFF));
}

/**
 * @brief Transfer image information from the host processor interface to
 * the SSD1963 starting at the location provided by set_column_address (0x2A)
 * and set_page_address (0x2B).
 */
void SSD1963_16bit::_writeMemory(void){
  writeCommand(0x2C); // CMD: write_memory_start
}
