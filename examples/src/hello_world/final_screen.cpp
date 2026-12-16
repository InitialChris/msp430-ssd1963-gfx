// final_screen.cpp
// Final screen and the bouncing box, double buffered on two pages.

#include "tour.h"
#include "logo.h"

// ---------------------------------------------------------------------------
// 6 - Final screen, double buffered on two pages
// ---------------------------------------------------------------------------

static const int16_t BOX_W = 29;
static const int16_t BOX_H = 15;

static const uint16_t BOX_COLORS[] = {
  Color::Cyan, Color::Magenta, Color::Yellow,
  Color::Green, Color::Red, Color::Blue, Color::White
};
static const uint8_t BOX_COLOR_COUNT = sizeof(BOX_COLORS) / sizeof(BOX_COLORS[0]);

static int16_t boxX, boxY, boxVx, boxVy;
static uint8_t boxColorIdx;

// The two pages holding copies of the final screen. Each one is only touched
// while it is off screen, so the page on the panel is never written. Because a
// page is updated every other step, the erase has to use the box position that
// page still holds, not the position of the step just done: hence one pair of
// coordinates per page.
static uint8_t boxPage[2];
static int16_t boxPageX[2], boxPageY[2];
static bool boxDoubleBuffered;

static void resetBox(void) {
  boxX = 12;
  boxY = 166;
  boxVx = 2;
  boxVy = 1;
  boxColorIdx = 0;
}

static void drawBox(int16_t x, int16_t y, uint16_t bg) {
  tft.fillRect(x, y, BOX_W, BOX_H, bg);
  tft.setTextSize(1);
  tft.setTextColor((uint16_t)~bg, bg);
  tft.setCursor(x + 6, y + 4);
  tft.print("GFX");
}

/// Draws the whole final screen, box included, on the current page.
static void drawFinalPage() {
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  tft.drawRect(8, 8, w - 16, h - 16, Color::LightGray);

  // Library title, one colour per character
  printCenteredRainbow("SSD1963_16bit", 44, 4, Color::Black);
  tft.drawFastHLine((w - 280) / 2, 86, 280, Color::Blue);

  // Repo title
  printCentered("msp430-ssd1963-gfx", 104, 2, Color::Cyan, Color::Black);

  // 16x16 icon + URL centered together as a single horizontal block
  const char *ghUrl = "github.com/InitialChris/";
  const int16_t iconSize = 16;
  const int16_t iconGap  = 8;
  const int16_t urlY = 144;

  int16_t x1, y1;
  uint16_t textW, textH;
  tft.setTextSize(2);
  tft.setTextColor(Color::White, Color::Black);
  tft.getTextBounds(ghUrl, 0, urlY, &x1, &y1, &textW, &textH);

  const int16_t totalW = iconSize + iconGap + (int16_t)textW;
  const int16_t startX = (w - totalW) / 2;

  tft.drawFastBitmap(startX, urlY, logo16x16, iconSize, iconSize, Color::White, Color::Black);
  tft.setCursor(startX + iconSize + iconGap, urlY);
  tft.print(ghUrl);

  // Footer
  printCentered("Powered by Adafruit GFX", h - 28, 1, Color::LightGray, Color::Black);

  drawBox(boxX, boxY, BOX_COLORS[boxColorIdx]);
}

void showFinalScreen() {
  resetBox();

  // First copy, flipped in like every other scene.
  newScene(Color::Black);
  boxPage[0] = visiblePage;
  drawFinalPage();
  presentScene();
  boxPageX[0] = boxX;
  boxPageY[0] = boxY;

  // Second copy on another hidden page: the animation then ping-pongs between
  // the two, so whatever is on the panel stays untouched.
  boxDoubleBuffered = (tft.availablePages() >= 2);
  if (boxDoubleBuffered) {
    newScene(Color::Black);
    boxPage[1] = visiblePage;
    drawFinalPage();
    boxPageX[1] = boxX;
    boxPageY[1] = boxY;
    // The panel keeps showing copy 0 while copy 1 is built.
    visiblePage = boxPage[0];
    tft.showPage(visiblePage);
  }
}

void stepBox() {
  const int16_t minX = 12;
  const int16_t maxX = tft.width() - 12 - BOX_W;
  const int16_t minY = 166;
  const int16_t maxY = tft.height() - 34 - BOX_H;

  int16_t newX = boxX + boxVx;
  int16_t newY = boxY + boxVy;
  bool bounced = false;

  if (newX <= minX) {
    newX = minX;
    boxVx = (int16_t)-boxVx;
    bounced = true;
  } else if (newX >= maxX) {
    newX = maxX;
    boxVx = (int16_t)-boxVx;
    bounced = true;
  }

  if (newY <= minY) {
    newY = minY;
    boxVy = (int16_t)-boxVy;
    bounced = true;
  } else if (newY >= maxY) {
    newY = maxY;
    boxVy = (int16_t)-boxVy;
    bounced = true;
  }

  if (bounced) {
    boxColorIdx = (uint8_t)((boxColorIdx + 1) % BOX_COLOR_COUNT);
  }

  // Update the hidden copy: erase the box where that page still has it, draw it
  // at the new position, then flip that page in.
  const uint8_t shown = tft.getShownPage();
  const uint8_t copy = (boxDoubleBuffered && shown == boxPage[0]) ? 1 : 0;
  const uint8_t target = boxDoubleBuffered ? boxPage[copy] : shown;

  tft.setPage(target);
  tft.fillRect(boxPageX[copy], boxPageY[copy], BOX_W, BOX_H, Color::Black);
  drawBox(newX, newY, BOX_COLORS[boxColorIdx]);
  boxPageX[copy] = newX;
  boxPageY[copy] = newY;
  if (target != shown) tft.showPage(target);

  boxX = newX;
  boxY = newY;
}
