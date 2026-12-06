#include <Arduino.h>
#include "SSD1963_16bit.h"

SSD1963_16bit tft;
#define BUILT_IN_LED   P1_4
#define SSD1963_BACKLIGHT_PIN  P8_1

namespace Color {
  constexpr uint16_t Black  = 0x0000;
  constexpr uint16_t White  = 0xFFFF;
  constexpr uint16_t Red    = 0xF800;
  constexpr uint16_t Green  = 0x07E0;
  constexpr uint16_t Blue   = 0x001F;
  constexpr uint16_t Yellow = 0xFFE0;
  constexpr uint16_t Cyan   = 0x07FF;
}

static const char *const ROT_NAMES[4] = {
  "ROT_0 (0 deg)",
  "ROT_1 (90 deg)",
  "ROT_2 (180 deg)",
  "ROT_3 (270 deg)"
};

static const char *const MIRROR_NAMES[4] = {
  "NONE (0)",
  "MIRROR_X (1)",
  "MIRROR_Y (2)",
  "MIRROR_XY (3)"
};

static uint8_t currentRot = 0;
static uint8_t currentMirror = 0;

static void drawCornerBox(int16_t x, int16_t y, int16_t w, int16_t h,
                          uint16_t fill, uint16_t textCol, const char *label) {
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

static void drawCenteredText(int16_t centerY, const char *text, uint8_t size, uint16_t fg) {
  int16_t x1, y1;
  uint16_t tw, th;

  tft.setFont();
  tft.setTextSize(size);
  tft.setTextColor(fg);
  tft.getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);

  tft.setCursor((tft.width() - static_cast<int16_t>(tw)) / 2 - x1,
                centerY - static_cast<int16_t>(th) / 2 - y1);
  tft.print(text);
}

static void renderPattern() {
  const int16_t w = tft.width();
  const int16_t h = tft.height();
  constexpr int16_t boxW = 86;
  constexpr int16_t boxH = 26;

  // Blank panel during full-screen clear to avoid visible wipe
  tft.enableDisplay(false);
  tft.fillScreen(Color::Black);

  drawCornerBox(0,        0,        boxW, boxH, Color::Red,    Color::White, "TOP_LEFT");
  drawCornerBox(w - boxW, 0,        boxW, boxH, Color::Green,  Color::Black, "TOP_RIGHT");
  drawCornerBox(0,        h - boxH, boxW, boxH, Color::Blue,   Color::White, "BOTTOM_LEFT");
  drawCornerBox(w - boxW, h - boxH, boxW, boxH, Color::Yellow, Color::Black, "BOTTOM_RIGHT");

  const int16_t cx = w / 2;
  const int16_t cy = h / 2;

  // Asymmetric L-stem + UP arrow to detect both rotation and axis mirroring unambiguously
  tft.fillTriangle(cx, cy - 58, cx - 10, cy - 42, cx + 10, cy - 42, Color::Cyan);
  tft.fillRect(cx - 3, cy - 42, 6, 20, Color::Cyan);
  tft.fillRect(cx - 3, cy - 25, 18, 5, Color::Cyan);

  drawCenteredText(cy - 8,  ROT_NAMES[currentRot],       2, Color::White);
  drawCenteredText(cy + 16, MIRROR_NAMES[currentMirror], 2, Color::Yellow);

  char info[24];
  snprintf(info, sizeof(info), "%dx%d", w, h);
  drawCenteredText(cy + 40, info, 1, Color::Cyan);

  tft.enableDisplay(true);
}

static void printStatus() {
  Serial.print("Active -> ");
  Serial.print(ROT_NAMES[currentRot]);
  Serial.print(" | ");
  Serial.print(MIRROR_NAMES[currentMirror]);
  Serial.print(" (");
  Serial.print(tft.width());
  Serial.print('x');
  Serial.print(tft.height());
  Serial.println(')');
}

static void handleCommand(const char *cmd) {
  const char op = cmd[0];
  const char arg = cmd[1];

  if ((op == 'r' || op == 'R') && arg >= '0' && arg <= '3' && cmd[2] == '\0') {
    currentRot = static_cast<uint8_t>(arg - '0');
    tft.setRotation(currentRot);
    renderPattern();
    printStatus();
    return;
  }

  if ((op == 'm' || op == 'M') && arg >= '0' && arg <= '3' && cmd[2] == '\0') {
    currentMirror = static_cast<uint8_t>(arg - '0');
    tft.setMirror(currentMirror);
    renderPattern();
    printStatus();
    return;
  }

  if ((op == 'f' || op == 'F') && arg >= '0' && arg <= '3' && cmd[2] == '\0') {
    currentMirror = static_cast<uint8_t>(arg - '0');
    tft.setMirror(currentMirror);
    Serial.print("Live flip (no redraw) -> ");
    printStatus();
    return;
  }

  if ((op == 'd' || op == 'D') && arg == '\0') {
    renderPattern();
    Serial.println("Redrawn.");
    return;
  }

  Serial.println("Unknown command. Use: r0..r3, m0..m3, f0..f3, or d");
}

void setup() {
  pinMode(BUILT_IN_LED, OUTPUT);
  pinMode(SSD1963_BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BUILT_IN_LED, HIGH);
  Serial.begin(9600);
  tft.begin();

  tft.setRotation(currentRot);
  tft.setMirror(currentMirror);
  renderPattern();

  Serial.println("\n--- SSD1963 Rotation & Mirror Testbench ---");
  Serial.println("Commands: r0..r3 (rotation), m0..m3 (mirror + redraw), f0..f3 (live flip), d (redraw)");
  printStatus();
  digitalWrite(SSD1963_BACKLIGHT_PIN, HIGH);

  for (currentMirror=0; currentMirror < 3; currentMirror++) {
    tft.setMirror(currentMirror);
    for (currentRot=0; currentRot < 4; currentRot++) {
      tft.setRotation(currentRot);
      renderPattern();
      delay(500);
    }
  }
  
  tft.setRotation(0);
  tft.setMirror(0);
  
  tft.fillScreen(Color::Black);
  drawCenteredText(tft.height() / 2, "Waiting for Serial commands", 2, Color::White);
  tft.setTextSize(1);
  tft.setTextColor(Color::Cyan, Color::Black);
  tft.setCursor(10, tft.height()/2 + 24);
  tft.print("Commands:");
  int16_t currentX = tft.getCursorX() + 10;
  tft.setCursor(currentX, tft.height()/2 + 24);
  tft.print("r0..r3 (rotation)");
  tft.setCursor(currentX, tft.height()/2 + 36);
  tft.print("m0..m3 (mirror + redraw)");
  tft.setCursor(currentX, tft.height()/2 + 48);
  tft.print("f0..f3 (live flip)");
  tft.setCursor(currentX, tft.height()/2 + 60);
  tft.print("d (redraw)");
}

void loop() {
  static char buf[8];
  static uint8_t idx = 0;

  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (idx > 0) {
        buf[idx] = '\0';
        handleCommand(buf);
        idx = 0;
      }
    } else if (idx < sizeof(buf) - 1) {
      buf[idx++] = c;
    }
  }
}