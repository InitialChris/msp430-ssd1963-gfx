#include <Arduino.h>
#include "SSD1963_16bit.h"
SSD1963_16bit tft;

#include "logo.h"
#define LCD_LED_A_PIN  P8_1
#define BUILT_IN_LED   P1_4

void enableRefresh(bool enable) {
  if (enable) {
    delay(32);
    tft.enableDisplay(true);
  } else {
    tft.enableDisplay(false);
    delay(32);
  }
}

namespace Color {
  const uint16_t Black     = 0x0000;
  const uint16_t White     = 0xFFFF;
  const uint16_t Red       = 0xF800;
  const uint16_t Green     = 0x07E0;
  const uint16_t Blue      = 0x001F;
  const uint16_t Cyan      = 0x07FF;
  const uint16_t Magenta   = 0xF81F;
  const uint16_t Yellow    = 0xFFE0;
  const uint16_t DarkGray  = 0x2104;
  const uint16_t LightGray = 0xC618;
}

static void printCentered(const char *text, int16_t y, uint8_t size, uint16_t fg, uint16_t bg) {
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
static void printCenteredRainbow(const char *text, int16_t y, uint8_t size, uint16_t bg) {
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

static void drawCornerBox(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t fill, uint16_t textCol, const char *label) {
  int16_t x1, y1;
  uint16_t tw, th;

  tft.fillRect(x, y, w, h, fill);
  // Outer 1px border checks that edge pixels are not clipped by panel porch timings
  tft.drawRect(x, y, w, h, Color::White);

  tft.setFont();
  tft.setTextSize(1);
  tft.setTextColor(textCol);
  tft.getTextBounds(label, 0, 0, &x1, &y1, &tw, &th);

  tft.setCursor(x + (w - static_cast<int16_t>(tw)) / 2 - x1,
                y + (h - static_cast<int16_t>(th)) / 2 - y1);
  tft.print(label);
}

static void demoSolidFills_WithoutTearing() {
    const uint16_t palette[] = {
        Color::Red, Color::Green, Color::Blue, Color::White, Color::Black
    };
    for (uint8_t i = 0; i < sizeof(palette) / sizeof(palette[0]); i++) {
        const uint16_t c = palette[i];
        // Disable display refresh to avoid tearing during fill
        tft.enableDisplay(false);
        // Wait that the command has been processed by the controller before filling the screen (after VSYNC)
        delay(32);
        tft.fillScreen(c);
        printCentered("Fill without tearing", tft.height() / 2 - 8, 2, ~c, c);
        tft.enableDisplay(true);
        delay(250);
    }
    
}


static void demoSolidFills() {
    const uint16_t palette[] = {
        Color::Red, Color::Green, Color::Blue, Color::White, Color::Black
    };
    for (uint8_t i = 0; i < sizeof(palette) / sizeof(palette[0]); i++) {
        const uint16_t c = palette[i];
        tft.fillScreen(c);
        printCentered("Solid fill", tft.height() / 2 - 8, 2, ~c, c);
        delay(32);
        delay(250);
    }

}

static void demoColorBars() {
  const uint16_t bars[] = {
    Color::White, Color::Yellow, Color::Cyan, Color::Green,
    Color::Magenta, Color::Red, Color::Blue, Color::Black
  };
  const uint8_t count = sizeof(bars) / sizeof(bars[0]);
  const int16_t barWidth = tft.width() / count;
  tft.enableDisplay(false);
  for (uint8_t i = 0; i < count; i++) {
    
    tft.fillRect(i * barWidth, 0, barWidth, tft.height(), bars[i]);
    
  }
  tft.enableDisplay(true);
  delay(800);
}

static void demoPrimitives() {
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  tft.fillScreen(Color::Black);

  // Diagonal rays to verify line drawing and address window boundaries
  for (int16_t x = 0; x < w; x += 24) {
    tft.drawLine(0, 0, x, h - 1, Color::Cyan);
  }
  for (int16_t y = 0; y < h; y += 24) {
    tft.drawLine(w - 1, 0, 0, y, Color::Magenta);
  }
  delay(600);

  tft.fillScreen(Color::Black);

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

  delay(1000);
}

static void demoTextScaling() {
  tft.fillScreen(Color::Black);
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
  delay(900);
}

static void showFinalScreen() {
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  tft.fillScreen(Color::Black);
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

  tft.drawBitmap(startX, urlY, logo16x16, iconSize, iconSize, Color::White);
  tft.setCursor(startX + iconSize + iconGap, urlY);
  tft.print(ghUrl);

  // Footer
  printCentered("Powered by Adafruit GFX", h - 28, 1, Color::LightGray, Color::Black);
}

static void updateBouncingBox() {
  static const int16_t boxW = 29;
  static const int16_t boxH = 15;

  static const uint16_t colors[] = {
    Color::Cyan, Color::Magenta, Color::Yellow,
    Color::Green, Color::Red, Color::Blue, Color::White
  };
  static const uint8_t colorCount = sizeof(colors) / sizeof(colors[0]);

  const int16_t minX = 12;
  const int16_t maxX = tft.width() - 12 - boxW;
  const int16_t minY = 166;
  const int16_t maxY = tft.height() - 34 - boxH;

  static int16_t oldX = minX;
  static int16_t oldY = minY;
  static int16_t vx = 2;
  static int16_t vy = 1;
  static uint8_t colorIdx = 0;

  int16_t newX = oldX + vx;
  int16_t newY = oldY + vy;

  bool bounced = false;
  if (newX <= minX) {
    newX = minX;
    vx = -vx;
    bounced = true;
  } else if (newX >= maxX) {
    newX = maxX;
    vx = -vx;
    bounced = true;
  }

  if (newY <= minY) {
    newY = minY;
    vy = -vy;
    bounced = true;
  } else if (newY >= maxY) {
    newY = maxY;
    vy = -vy;
    bounced = true;
  }

  if (bounced) {
    colorIdx = (colorIdx + 1) % colorCount;
  }

  const uint16_t bg = colors[colorIdx];
  const uint16_t fg = ~bg;

  // Draw the new box before erasing trailing strips so it never disappears from GRAM
  tft.fillRect(newX, newY, boxW, boxH, bg);
  tft.setTextSize(1);
  tft.setTextColor(fg, bg);
  tft.setCursor(newX + 6, newY + 4);
  tft.print("GFX");

  // Erase only the uncovered strips left behind by the previous frame
  if (newX > oldX) {
    tft.fillRect(oldX, oldY, newX - oldX, boxH, Color::Black);
  } else if (newX < oldX) {
    tft.fillRect(newX + boxW, oldY, oldX - newX, boxH, Color::Black);
  }

  if (newY > oldY) {
    tft.fillRect(oldX, oldY, boxW, newY - oldY, Color::Black);
  } else if (newY < oldY) {
    tft.fillRect(oldX, newY + boxH, boxW, oldY - newY, Color::Black);
  }

  oldX = newX;
  oldY = newY;
}

void setup() {
  pinMode(BUILT_IN_LED, OUTPUT);
  digitalWrite(BUILT_IN_LED, HIGH);

  // Keep backlight off during init to hide uninitialized GRAM noise
  pinMode(LCD_LED_A_PIN, OUTPUT);
  digitalWrite(LCD_LED_A_PIN, LOW);

  tft.begin();
  tft.setRotation(2);
  tft.fillScreen(Color::Black);

  digitalWrite(LCD_LED_A_PIN, HIGH);

  demoSolidFills();
  demoSolidFills_WithoutTearing();
  demoColorBars();
  demoPrimitives();
  demoTextScaling();
  showFinalScreen();
}

void loop() {
  static uint32_t lastBoxStep = 0;
  const uint32_t now = millis();
  if (now - lastBoxStep >= 25) {
    lastBoxStep = now;
    updateBouncingBox();
  }
}