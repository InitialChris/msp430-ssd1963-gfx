
#include "SSD1963_16bit.h"
uint8_t SSD1963Pin::sink;   // scratch target for unconnected pins

// Constructor: width and height are passed to Adafruit_GFX superclass
SSD1963_16bit::SSD1963_16bit(int16_t w, int16_t h) : Adafruit_GFX(w, h) {
  // No window cached yet: the first setAddrWindow() sends 0x2A/0x2B/0x2C.
  _winX0 = 0xFFFF;   // 0xFFFF can never be a real column start: "invalid"
  _winY0 = 0;
  _winX1 = 0;
  _winY1 = 0;

  _mirror = 0;
}

/* ---- Level 0 ----*/

// 8080 write cycle: set RS, assert CS#, put the 16 bits on the bus, strobe WR#, release CS#.
inline void SSD1963_16bit::busWrite(uint16_t value, bool rs) {

  // rs: 1 = Data, 0 = Command
  rs ? SSD1963_Config.rs.high() : SSD1963_Config.rs.low();
  SSD1963_Config.cs.low();
  
  SSD1963_Config.lo.set((uint8_t)value);
  SSD1963_Config.hi.set((uint8_t)(value >> 8));

  SSD1963_Config.wr.strobe();
  SSD1963_Config.cs.high();
}

// 8080 read cycle: assert RS, set data ports as inputs, assert CS# and RD#, read the 16 bits, release RD# and CS#, restore data ports as outputs.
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

/* ---- Level 1 ----*/

// Write a command to the controller.
void SSD1963_16bit::writeCommand(uint8_t cmd) {
  // Command are always 8-bit, so the upper byte is zero
  busWrite((uint16_t)cmd, false);   /* RS = 0, D7..D0 = cmd */
}

// Write a 16-bit word to the controller.
void SSD1963_16bit::writeData(uint16_t data) {
  busWrite(data, true);             /* RS = 1, D15..D0 = data */
}

// Read one 16-bit word back from the controller.
uint16_t SSD1963_16bit::readData(void) {
  return busRead();
}

// Write one byte to the controller.
void SSD1963_16bit::writeData8(uint8_t data) {
  writeData((uint16_t)data);
}

// Read one byte back from the controller.
uint8_t SSD1963_16bit::readData8(void) {
  return (uint8_t)readData();
}



/* ---- Level 2 ----*/

// Init sequence. Call once from setup().
bool SSD1963_16bit::begin(void) {
  // RS and WR have no usable default: without them the panel cannot be driven.
  if (!SSD1963_Config.rs.connected() || !SSD1963_Config.wr.connected()) return false;

  // A control pin on a data port would be overwritten by every bus cycle.
  const volatile uint8_t *dataLo = SSD1963_Config.lo.out;
  const volatile uint8_t *dataHi = SSD1963_Config.hi.out;
  const SSD1963Pin *ctrl[5] = { &SSD1963_Config.rs, &SSD1963_Config.wr,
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

  reset();
  initController();
  return true;
}

// Hardware reset
void SSD1963_16bit::reset(void) {
  // RST is active low. Datasheet asks >= 5 ms low before release;
  SSD1963_Config.rst.low();
  delay(10);
  SSD1963_Config.rst.high();
  windowInvalidate();   // hardware reset restores 0x2A/0x2B to POR
  delay(20);
}

// Backlight PWM through 0xBE. PWMF sets the frequency:
// f_PWM = PLL / (256 * PWMF) / 256  (~1.5 kHz max with the 100 MHz PLL).
void SSD1963_16bit::setBacklight(uint8_t brightness, uint8_t pwmFreqDivider) {
  if (pwmFreqDivider == 0) pwmFreqDivider = 1;   // PWMF = 0 divides by zero

  writeCommand(0xBE);         // set PWM configuration
  writeData8(pwmFreqDivider); // PWMF[7:0]
  writeData8(brightness);     // PWM[7:0]: duty = brightness / 256
  writeData8(0x01);           // PWM from host + enable
  writeData8(0xF0);           // DBC manual brightness
  writeData8(0x00);           // DBC minimum brightness
  writeData8(0x00);           // brightness prescaler
}

// 480x272 init table, 10 MHz crystal. Values checked against the SSD1963 datasheet Rev 1.1 (Jan 2010):
void SSD1963_16bit::initController(void) {
  // Software reset: 0x2A/0x2B go back to POR, forget any cached window.
  writeCommand(0x01);
  windowInvalidate();
  delay(10);

  // Set PLL to 100 MHz
  writeCommand(0xE2);
  writeData8(0x1D);   // M = 29 -> VCO = 10 MHz x 30 = 300 MHz
  writeData8(0x02);   // N = 2  -> PLL = 300 / 3 = 100 MHz
  writeData8(0x54);   // dummy + "effectuate" bit

  writeCommand(0xE0);
  writeData8(0x01);   // enable PLL
  delay(100);         // datasheet: 100 ms for the PLL to lock

  writeCommand(0xE0);
  writeData8(0x03);   // PLL becomes system clock
  delay(10);

  writeCommand(0x01); // software reset again, now clocked by the PLL
  delay(10);

  // Set pixel clock to ~9.01 MHz
  writeCommand(0xE6);
  writeData8(0x01);   // LCDC_FPR[19:16]
  writeData8(0x70);   // LCDC_FPR[15:8]
  writeData8(0xA3);   // LCDC_FPR[7:0]

  // Set TFT panel mode and panel size (in pixels - 1). The SSD1963 panel size
  // registers describe the physical panel, so they must come from SSD1963_Config.width/SSD1963_Config.height
  // and not from _width/_height, which are swapped by setRotation() (calling
  // setRotation() before begin() would otherwise program 271x479 here).
  writeCommand(0xB0);
  writeData8(0x20);   // TFT, 24-bit RGB
  writeData8(0x00);
  writeData8((uint8_t)((SSD1963_Config.width - 1) >> 8));
  writeData8((uint8_t)((SSD1963_Config.width - 1) & 0xFF));
  writeData8((uint8_t)((SSD1963_Config.height - 1) >> 8));
  writeData8((uint8_t)((SSD1963_Config.height - 1) & 0xFF));
  writeData8(0x00);

  // Set HSYNC: HT 525, HPS 43, HPW 40, LPS 2  (consistent with 480 columns: 43 = 40 + 3 back porch, 525 = 43 + 480 + 2 front porch)
  writeCommand(0xB4);
  writeData8(0x02); writeData8(0x0D);
  writeData8(0x00); writeData8(0x2B);
  writeData8(0x28);
  writeData8(0x00); writeData8(0x02);
  writeData8(0x00);

  // Set VSYNC: VT 286, VPS 12, VPW 10, FPS 2  (272 rows: 12 = 10 + 2)
  writeCommand(0xB6);
  writeData8(0x01); writeData8(0x1E);
  writeData8(0x00); writeData8(0x0C);
  writeData8(0x0A);
  writeData8(0x00); writeData8(0x02);

  // Set 16-bit RGB565 data interface
  writeCommand(0xF0);
  writeData8(0x03);
  delay(5);

  // (0x36 is programmed by setRotation() below, so that the default rotation
  // and the mirror bits are always produced by the same code path.)

  // Backlight will be turned on by the user after the display is filled with a first frame, to avoid a white flash on power-up.
  setBacklight(0);
  setRotation(SSD1963_Rotation::DEG_0);
  setMirror(SSD1963_Mirror::NONE);
  invertDisplay(false);
  enableDisplay(true);
  windowInvalidate();   // registers were reset, no window is loaded
}

// Toggle panel output: 0x29 = display ON, 0x28 = display OFF (stops panel refresh).
// Remember to turn off the backlight when refresh is disabled because the image will fade away.
void SSD1963_16bit::enableDisplay(bool on) {
  writeCommand(on ? 0x29 : 0x28);
}

// Panel sleep, 0x10: the controller turns the panel off and enters sleep mode.
// The bus stays usable; the datasheet asks for 5 ms before the next command.
void SSD1963_16bit::sleep(void) {
  writeCommand(0x10);
  delay(5);
}

// Leave sleep mode, 0x11: it also turns the display on (0x29) by itself, so
// enableDisplay(true) is not needed. 5 ms before the next command.
void SSD1963_16bit::wake(void) {
  writeCommand(0x11);
  delay(5);
  windowInvalidate();   // do not assume the window registers survived the sleep
}

// Open the GRAM write window (or just restart it if it is already open).
void SSD1963_16bit::setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1,uint16_t y1) {
  // Command parameters are always 8-bit on this controller (datasheet 9.74)

  // SSD1963 column/page address commands stay tied to physical axes, so swap X/Y in software for 90/270 deg rotations.  
  if (rotation & 0x01) {
    uint16_t tmp = x0; x0 = y0; y0 = tmp;
    tmp = x1; x1 = y1; y1 = tmp;
  }

  // Window cache. Writing pixels never touches 0x2A/0x2B, and 0x36 does not
  // change their meaning (A[5] is always 0 here), so the bounds stay valid
  // until a controller reset or another window is opened. When the requested
  // window is the one already loaded, 0x2C alone restarts the address pointer
  // at (SC, SP) (datasheet 9.18): 1 bus write instead of 11 (~36 us saved).
  if (x0 == _winX0 && y0 == _winY0 && x1 == _winX1 && y1 == _winY1) {
    writeCommand(0x2C);   // memory write: rewind to the start of the window
    return;
  }

  writeCommand(0x2A);   // column address set
  writeData8((uint8_t)(x0 >> 8));
  writeData8((uint8_t)(x0 & 0xFF));
  writeData8((uint8_t)(x1 >> 8));
  writeData8((uint8_t)(x1 & 0xFF));

  writeCommand(0x2B);   // page address set
  writeData8((uint8_t)(y0 >> 8));
  writeData8((uint8_t)(y0 & 0xFF));
  writeData8((uint8_t)(y1 >> 8));
  writeData8((uint8_t)(y1 & 0xFF));

  writeCommand(0x2C);   // memory write

  _winX0 = x0;
  _winY0 = y0;
  _winX1 = x1;
  _winY1 = y1;
}

// Forget the cached window: after a reset 0x2A/0x2B are back to their POR
// values, so the next setAddrWindow() must program them again.
void SSD1963_16bit::windowInvalidate(void) { 
  _winX0 = 0xFFFF; 
}

/* ---- Adafruit_GFX adapter ----*/

// 0x36 = set_address_mode, datasheet section 9.24:
//   A7 Page address order   0 = top -> bottom, 1 = bottom -> top
//   A6 Column address order 0 = left -> right, 1 = right -> left
//   A5 Page/column order    0 = normal, 1 = reversed
//   A4 Line address order   0 = refresh top -> bottom, 1 = bottom -> top
//   A3 RGB/BGR order        0 = RGB, 1 = BGR
//   A2 Display data latch   0 = refresh left -> right, 1 = right -> left
//   A1 Flip Horizontal      0 = normal, 1 = flipped
//   A0 Flip Vertical        0 = normal, 1 = flipped

const uint8_t SSD1963_16bit::SSD1963_MADCTL_ROT[4] = {
    0x00, // 0: 0°   (normal)
    0x02, // 1: 90°  CW (X/Y swapped + horizontal flip A[1])
    0x03, // 2: 180° (horizontal flip A[1] + vertical flip A[0])
    0x01  // 3: 270° CW (X/Y swapped + vertical flip A[0])
};

void SSD1963_16bit::setAddressMode(uint8_t madctl) {
  writeCommand(0x36);
  writeData8(madctl);
  windowInvalidate();
}

// Set the rotation (0..3) of the display. 0 = normal, 1 = 90° CW, 2 = 180°, 3 = 270° CW.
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

  _applyMadctl();
  windowInvalidate();
}

// Set the mirror mode (X/Y) of the display.
void SSD1963_16bit::setMirror(uint8_t m) {
  _mirror = m & 0x03;
  _applyMadctl();
}

// Enable color inversion.
void SSD1963_16bit::invertDisplay(bool i) {
  writeCommand(i ? 0x21 : 0x20);
}

// Recompute 0x36 from Adafruit_GFX::rotation and _mirror and send it.
void SSD1963_16bit::_applyMadctl() {
  uint8_t val = SSD1963_MADCTL_ROT[rotation];
  const uint8_t m = static_cast<uint8_t>(_mirror);

  // In portrait (rotation 1 or 3), X and Y axes are swapped relative to the panel
  const uint8_t flipX = (rotation & 0x01) ? 0x02 : 0x01; // Top <-> Bottom
  const uint8_t flipY = (rotation & 0x01) ? 0x01 : 0x02; // Left <-> Right

  if (m & static_cast<uint8_t>(SSD1963_Mirror::MIRROR_X)) {
    val ^= flipX;
  }
  if (m & static_cast<uint8_t>(SSD1963_Mirror::MIRROR_Y)) {
    val ^= flipY;
  }

  setAddressMode(val);
}


// --------------------------------------------------------------------------
// Streaming helpers
// --------------------------------------------------------------------------

// The colour is pushed on the bus once and then only WR is strobed: the data lines stay constant for the whole fill.
void SSD1963_16bit::fillRectRaw(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (w <= 0 || h <= 0) return;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1),
                (uint16_t)(y + h - 1));

  uint32_t n = (uint32_t)w * (uint32_t)h;

  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();      // keep CS# low for the whole stream: one edge, not one per pixel
  busData(color);

  streamSolid(n);

  SSD1963_Config.cs.high();
  // No invalidation: the window bounds are still loaded, so the next identical
  // fill only needs 0x2C to restart at (SC, SP).
}

// Push n sequential pixels from a RAM buffer into the currently open window.
void SSD1963_16bit::pushColors(const uint16_t *data, uint32_t n) {
  if (!data || !n) return;

  SSD1963_Config.rs.high();
  SSD1963_Config.cs.low();
  while (n--) {
    busData(*data++);
    SSD1963_Config.wr.strobe();
  }
  SSD1963_Config.cs.high();
  // The window is deliberately left cached and the address pointer at the end of
  // the window, so a following fill of the same rectangle restarts it with 0x2C.
}

// Push a 2D row-major buffer (w x h) of pixels into the currently open window.
void SSD1963_16bit::pushColors(const uint16_t *data, int16_t w, int16_t h) {
  if (!data || w <= 0 || h <= 0) return;

  if (rotation & 0x01) {
    // Portrait: GRAM scans logical Y first, so stream column by column.
    SSD1963_Config.rs.high();
    SSD1963_Config.cs.low();
    for (int16_t col = 0; col < w; col++) {
      const uint16_t *p = data + col;
      for (int16_t row = 0; row < h; row++) {
        busData(*p);
        SSD1963_Config.wr.strobe();
        p += w;
      }
    }
    SSD1963_Config.cs.high();
  } else {
    pushColors(data, (uint32_t)w * (uint32_t)h);
  }
}

// --------------------------------------------------------------------------
// Adafruit_GFX primitives
// --------------------------------------------------------------------------

// Draws a single clipped pixel at (x, y) with the given RGB565 colour.
void SSD1963_16bit::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (x < 0 || y < 0 || x >= _width || y >= _height) return;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)y);
  writeData(color);
}


// Clipped solid rectangle entry point; uses the fast solid stream path.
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

// Fills the entire active display area with a single RGB565 colour.
void SSD1963_16bit::fillScreen(uint16_t color) {
  fillRect(0, 0, _width, _height, color);
}

// Writes a single pixel inside an active write transaction without extra overhead.
void SSD1963_16bit::writePixel(int16_t x, int16_t y, uint16_t color) {
  drawPixel(x, y, color);
}

// Delegate to fillRect; Adafruit_GFX expects both entry points to be overridden.
void SSD1963_16bit::writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  fillRect(x, y, w, h, color);
}

// Draws a horizontal line using a single GRAM window and repeated WR pulses.
void SSD1963_16bit::writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  if (w <= 0) return;
  if (y < 0 || y >= _height) return;
  if (x >= _width) return;
  if (x < 0) { w += x; x = 0; }
  if (x + w > _width) w = _width - x;
  if (w <= 0) return;

  fillRectRaw(x, y, w, 1, color);
}

// Draws a vertical line using a single GRAM window and repeated WR pulses.
void SSD1963_16bit::writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
  if (h <= 0) return;
  if (x < 0 || x >= _width) return;
  if (y >= _height) return;
  if (y < 0) { h += y; y = 0; }
  if (y + h > _height) h = _height - y;
  if (h <= 0) return;

  fillRectRaw(x, y, 1, h, color);
}

// Adafruit_GFX::writeLine() walks a line one pixel at a time, and every
// writePixel() opens a 1x1 GRAM window: with this driver that is ~40 us of
// commands per pixel, i.e. ~19 ms for one 480-pixel horizontal drawLine().
// Here the pixels that share a scan row are streamed as one solid run, so an
// axis-aligned line costs a single window and a diagonal line costs one window
// per row it crosses. The Bresenham sequence is the same as Adafruit's, so the
// set of pixels drawn is identical.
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

// Streams an arbitrary RGB565 pixel buffer into the (x, y, w, h) GRAM window.
void SSD1963_16bit::writeRect(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data) {
  if (w <= 0 || h <= 0 || !data) return;
  if (x < 0 || y < 0 || x + w > _width || y + h > _height) return;

  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
  pushColors(data, (uint32_t)w * (uint32_t)h);
}


// Adafruit_GFX draws a character pixel by pixel (or in small filled runs),
// so with this driver every pixel would open and close an address window:
// measured 42 us per pixel, i.e. ~1.2 ms for one size-1 character.
//
// Here the whole character cell (6 * size_x wide, 8 * size_y tall) is opened
// as ONE window and every pixel of the cell is streamed into it, background
// included. The classic 5x8 font is column major with bit 0 = top row.
//
// 48 pixels in one window cost ~40 us of window setup + 48 WR pulses (~10 us)
// instead of 48 windows: ~22x faster.

// Forward uniform scaling to the general (size_x, size_y) overload.
void SSD1963_16bit::drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size) {
  drawChar(x, y, c, color, bg, size, size);
}

// Accelerated version of Adafruit_GFX::drawChar() for the classic 5x8 font, with optional scaling.
void SSD1963_16bit::drawChar(int16_t x, int16_t y, uint16_t c, uint16_t color, uint16_t bg, uint8_t size_x, uint8_t size_y) {
  // DeepSeek discovered this optimization and I have no intention of figuring out the sorcery behind it :)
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

  uint16_t cur = 0;
  bool cur_valid = false;

  if (rotation & 0x01) {
    // Portrait: GRAM scans logical Y first, matching the font's native column-major layout.
    if (size_x == 1 && size_y == 1) {
      for (uint8_t i = 0; i < 6; i++) {
        uint8_t colBits = (i < 5) ? g[i] : 0x00;
        for (uint8_t j = 0; j < 8; j++) {
          uint16_t px = (colBits & (1U << j)) ? color : bg;
          if (!cur_valid || px != cur) {
            cur = px;
            cur_valid = true;
            busData(cur);
          }
          SSD1963_Config.wr.strobe();
        }
      }
    } else {
      for (uint8_t i = 0; i < 6; i++) {
        uint8_t colBits = (i < 5) ? g[i] : 0x00;
        for (uint8_t xx = 0; xx < size_x; xx++) {
          for (uint8_t j = 0; j < 8; j++) {
            uint16_t px = (colBits & (1U << j)) ? color : bg;
            if (!cur_valid || px != cur) {
              cur = px;
              cur_valid = true;
              busData(cur);
            }
            for (uint8_t yy = 0; yy < size_y; yy++) {
              SSD1963_Config.wr.strobe();
            }
          }
        }
      }
    }
  } else {
    // Landscape: GRAM scans logical X first (row-by-row).
    if (size_x == 1 && size_y == 1) {
      for (uint8_t j = 0; j < 8; j++) {
        uint8_t bit = (uint8_t)(1 << j);
        for (uint8_t i = 0; i < 6; i++) {
          uint16_t px = (i < 5 && (g[i] & bit)) ? color : bg;
          if (!cur_valid || px != cur) {
            cur = px;
            cur_valid = true;
            busData(cur);
          }
          SSD1963_Config.wr.strobe();
        }
      }
    } else {
      uint16_t rowpx[6];
      for (uint8_t j = 0; j < 8; j++) {
        uint8_t bit = (uint8_t)(1 << j);
        for (uint8_t i = 0; i < 5; i++) rowpx[i] = (g[i] & bit) ? color : bg;
        rowpx[5] = bg;

        for (uint8_t yy = 0; yy < size_y; yy++) {
          for (uint8_t i = 0; i < 6; i++) {
            uint16_t px = rowpx[i];
            if (!cur_valid || px != cur) {
              cur = px;
              cur_valid = true;
              busData(cur);
            }
            for (uint8_t xx = 0; xx < size_x; xx++) {
              SSD1963_Config.wr.strobe();
            }
          }
        }
      }
    }
  }

  SSD1963_Config.cs.high();
  // Window deliberately left cached: the bounds are still loaded in the controller.
}

// Solid fill: the colour is put on the bus once, then only WR is toggled. The WR
// port and mask are read once here, so the inner loop never touches the object.
void SSD1963_16bit::streamSolid(uint32_t n) {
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

