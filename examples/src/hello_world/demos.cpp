// demos.cpp
// The scenes of the tour, in the order setup() plays them.

#include "tour.h"

// ---------------------------------------------------------------------------
// 1 - Classic fill: straight to the visible page
// ---------------------------------------------------------------------------

void demoPlainFill() {
  const uint16_t palette[] = { Color::Red, Color::Green, Color::Blue, Color::White, Color::Black };
  const uint8_t count = sizeof(palette) / sizeof(palette[0]);

  for (uint8_t i = 0; i < count; i++) {
    const uint16_t c = palette[i];
    tft.fillScreen(c);
    printCentered("Plain fill", tft.height() / 2 - 8, 2, ~c, c);
    delay(300);
  }
}

// ---------------------------------------------------------------------------
// 2 - The same fills through the page flip: no visible redraw
// ---------------------------------------------------------------------------

void demoPagedFill() {
  const uint16_t palette[] = { Color::Red, Color::Green, Color::Blue, Color::White, Color::Black };
  const uint8_t count = sizeof(palette) / sizeof(palette[0]);

  for (uint8_t i = 0; i < count; i++) {
    const uint16_t c = palette[i];

    // The panel keeps showing the previous frame for as long as this takes.
    newScene(c);
    printCentered("Paged fill", tft.height() / 2 - 8, 2, ~c, c);
    delay(150);

    // One command: the panel switches to the finished frame.
    presentScene();
    delay(300);
  }
}

// ---------------------------------------------------------------------------
// 3 - GFX primitive tour, one page flip per screen
// ---------------------------------------------------------------------------

void demoColorBars() {
  const uint16_t bars[] = {
    Color::White, Color::Yellow, Color::Cyan, Color::Green,
    Color::Magenta, Color::Red, Color::Blue, Color::Black
  };
  const uint8_t count = sizeof(bars) / sizeof(bars[0]);
  const int16_t barWidth = tft.width() / count;

  newScene(Color::Black);
  for (uint8_t i = 0; i < count; i++) {
    tft.fillRect(i * barWidth, 0, barWidth, tft.height(), bars[i]);
  }
  presentScene();
  delay(800);
}

void demoPrimitives() {
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  // Diagonal rays to verify line drawing and address window boundaries
  newScene(Color::Black);
  for (int16_t x = 0; x < w; x += 24) {
    tft.drawLine(0, 0, x, h - 1, Color::Cyan);
  }
  for (int16_t y = 0; y < h; y += 24) {
    tft.drawLine(w - 1, 0, 0, y, Color::Magenta);
  }
  presentScene();
  delay(600);

  newScene(Color::Black);

  const int16_t colW = w / 3;
  const int16_t cy = h / 2;

  tft.drawRect(16, 24, colW - 32, cy - 36, Color::Yellow);
  tft.fillRoundRect(16, cy + 12, colW - 32, cy - 36, 12, Color::Blue);

  const int16_t r = (colW < cy ? colW : cy) / 2 - 16;
  tft.drawCircle(colW + colW / 2, cy / 2 + 6, r, Color::Green);
  tft.fillCircle(colW + colW / 2, cy + cy / 2 - 6, r, Color::Red);

  const int16_t xLeft  = 2 * colW + 16;
  const int16_t xRight = w - 16;
  const int16_t xMid   = (xLeft + xRight) / 2;
  tft.drawTriangle(xMid, 24, xLeft, cy - 12, xRight, cy - 12, Color::White);
  tft.fillTriangle(xMid, cy + 12, xLeft, h - 24, xRight, h - 24, Color::Cyan);

  presentScene();
  delay(1000);

  // 1-bit bitmap: a staircase, so a wrong bit order or row padding shows up
  // at a glance.
  static uint8_t mono[24 * 6];
  for (uint8_t j = 0; j < 24; j++) {
    mono[(uint16_t)j * 6 + (j / 4)] = 0xFF;   // 8 px block, 4 rows each
  }

  newScene(Color::Black);
  tft.drawFastBitmap(60, 100, mono, 48, 24, Color::White, Color::Blue);
  presentScene();
  delay(900);
}

void demoTextScaling() {
  newScene(Color::Black);
  int16_t y = 16;

  for (uint8_t size = 1; size <= 4; size++) {
    tft.setCursor(16, y);
    tft.setTextSize(size);
    tft.setTextColor(Color::White);
    tft.print("GFX Scale ");
    tft.print(size);
    tft.println("x");
    y += size * 10 + 10;
  }
  presentScene();
  delay(900);
}

// ---------------------------------------------------------------------------
// 4 - RGB gradient: red fades left to right, blue the other way, green top to
//     bottom. One scan line is built in RAM and streamed with drawFastRGBBitmap().
// ---------------------------------------------------------------------------

void demoGradient() {
  static uint16_t row[480];   // widest the panel can be at rotation 0
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  newScene(Color::Black);

  // Red and blue depend on x only, so they are computed once per column; the
  // inner loop then only ORs the green bits in.
  for (int16_t x = 0; x < w; x++) {
    const uint16_t r = (uint16_t)(((uint32_t)(w - 1 - x) * 31UL) / (uint32_t)(w - 1));
    const uint16_t b = (uint16_t)(((uint32_t)x * 31UL) / (uint32_t)(w - 1));
    row[x] = (uint16_t)((r << 11) | b);
  }

  for (int16_t y = 0; y < h; y++) {
    const uint16_t g = (uint16_t)((((uint32_t)y * 63UL) / (uint32_t)(h - 1)) << 5);
    for (int16_t x = 0; x < w; x++) {
      row[x] = (uint16_t)((row[x] & 0xF81F) | g);
    }
    tft.drawFastRGBBitmap(0, y, row, w, 1);
  }

  presentScene();
  delay(1500);
}

// ---------------------------------------------------------------------------
// 5 - Rotation and mirror: the same marker in every orientation
// ---------------------------------------------------------------------------

void demoRotation() {
  static const char *const names[4] = { "ROT 0", "ROT 90", "ROT 180", "ROT 270" };

  for (uint8_t r = 0; r < 4; r++) {
    tft.setRotation(r);
    newScene(Color::Black);
    drawOrientationMarker(names[r]);
    presentScene();
    delay(900);
  }
  tft.setRotation(0);
}

// Mirrors are only meaningful at rotation 0: the table indexes both.
void demoMirror() {
  static const char *const names[4] = { "MIRROR NONE", "MIRROR X", "MIRROR Y", "MIRROR XY" };

  tft.setRotation(0);
  for (uint8_t m = 0; m < 4; m++) {
    tft.setMirror(m);
    newScene(Color::Black);
    drawOrientationMarker(names[m]);
    presentScene();
    delay(900);
  }
  tft.setMirror(0);
}
