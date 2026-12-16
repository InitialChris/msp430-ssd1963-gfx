// scene.cpp
// Page flipping and the drawing helpers shared by the tour scenes.

#include "tour.h"

uint8_t visiblePage = 0;

// ---------------------------------------------------------------------------
// Page flipping: every scene after the plain-fill demo goes through these.
// ---------------------------------------------------------------------------

void newScene(uint16_t bg) {
  // The page to prepare is the one after the panel's: nextPage() advances from
  // the write page, which the double buffered box keeps elsewhere, and
  // showNextPage() would flip the panel instead of preparing the hidden page.
  visiblePage = (uint8_t)((tft.getShownPage() + 1) % tft.availablePages());
  tft.setPage(visiblePage);
  tft.fillScreen(bg);
}

void presentScene(void) {
  tft.showPage(visiblePage);
}

// ---------------------------------------------------------------------------
// Text and marker helpers
// ---------------------------------------------------------------------------

void printCentered(const char *text, int16_t y, uint8_t size, uint16_t fg, uint16_t bg) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.setTextSize(size);
  tft.setTextColor(fg, bg);
  tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  tft.setCursor((tft.width() - (int16_t)w) / 2, y);
  tft.print(text);
}

// Rainbow palette used for the library title on the final screen.
static const uint16_t TITLE_COLORS[] = {
  0xF800, // red
  0xFD20, // orange
  0xFFE0, // yellow
  0xBFE0, // chartreuse
  0x07E0, // green
  0x07E8, // spring green
  0x07FF, // cyan
  0x05FF, // azure
  0x001F, // blue
  0x481F, // violet
  0x801F, // purple
  0xF81F, // magenta
  0xF80A, // rose
};

// Like printCentered(), but every character gets its own colour. Each glyph is
// drawn as its own cell with drawChar(), so the driver's single-window text path
// is still used: only the colour changes from one cell to the next.
void printCenteredRainbow(const char *text, int16_t y, uint8_t size, uint16_t bg) {
  const uint8_t count = sizeof(TITLE_COLORS) / sizeof(TITLE_COLORS[0]);

  int16_t x1, y1;
  uint16_t w, h;
  tft.setTextSize(size);
  tft.setTextColor(TITLE_COLORS[0], bg);
  tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);

  int16_t x = (tft.width() - (int16_t)w) / 2;
  for (uint8_t i = 0; text[i] != '\0'; i++, x += 6 * size) {
    tft.drawChar(x, y, (uint8_t)text[i], TITLE_COLORS[i % count], bg, size, size);
  }
}

/// Small filled tag with a centred label, used by the orientation marker.
static void drawTag(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t fill, const char *label) {
  int16_t x1, y1;
  uint16_t tw, th;

  tft.fillRect(x, y, w, h, fill);
  tft.setTextSize(1);
  tft.setTextColor(Color::White, fill);
  tft.getTextBounds(label, 0, 0, &x1, &y1, &tw, &th);
  tft.setCursor(x + (w - (int16_t)tw) / 2, y + (h - (int16_t)th) / 2);
  tft.print(label);
}

/// Asymmetric marker: a border, four coloured corner tags and a centre label.
/// Any rotation or mirror shows up at a glance.
void drawOrientationMarker(const char *label) {
  const int16_t w = tft.width();
  const int16_t h = tft.height();
  const int16_t tagW = 26;
  const int16_t tagH = 14;

  tft.drawRect(4, 4, w - 8, h - 8, Color::LightGray);
  drawTag(8, 8, tagW, tagH, Color::Red, "TL");
  drawTag(w - 8 - tagW, 8, tagW, tagH, Color::Green, "TR");
  drawTag(8, h - 8 - tagH, tagW, tagH, Color::Blue, "BL");
  drawTag(w - 8 - tagW, h - 8 - tagH, tagW, tagH, Color::Yellow, "BR");

  printCentered(label, h / 2 - 8, 2, Color::White, Color::Black);
}
