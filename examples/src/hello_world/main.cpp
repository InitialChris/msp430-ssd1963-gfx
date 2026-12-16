/*
 * hello_world - feature tour for the SSD1963 driver.
 *
 * The tour shows the same fills twice: first drawing straight to the visible
 * page (the classic way: on a 480x272 panel one fillScreen takes ~34 ms, so the
 * panel scans the frame while it is written and you see the fill sweep), then
 * with off-screen pages: the next frame is built on a hidden page and shown
 * with a single 0x37 command (8 us), so the panel never shows a partial frame.
 *
 * From there on every scene of the tour is drawn on a hidden page and flipped
 * in: primitives, text scaling, the four rotations, the four mirrors and the
 * final screen. The bouncing box at the end is double buffered across two
 * pages, for the same reason: the page on screen is never written, so the
 * panel cannot scan it while it changes.
 *
 * The scenes live in the other files of this folder:
 *   scene.cpp         page flipping and the shared drawing helpers
 *   demos.cpp         the demo scenes, in the order setup() plays them
 *   final_screen.cpp  the final screen and the bouncing box
 */

#include <Arduino.h>
#include "tour.h"

SSD1963_16bit tft;

#define BUILT_IN_LED   P1_4

void setup() {
  pinMode(BUILT_IN_LED, OUTPUT);
  digitalWrite(BUILT_IN_LED, HIGH);

  // Keep backlight off during init to hide uninitialized GRAM noise
  Serial.begin(9600);
  bool x = false;
  x = tft.begin();

  Serial.println("SSD1963 begin() returned: " + String(x ? "true" : "false"));
  Serial.print("pages available: ");
  Serial.println(tft.availablePages());

  tft.setRotation(0);       // the driver's standard orientation
  tft.setPage(0);
  tft.fillScreen(Color::Black);

  tft.setBacklight(255); // 100% brightness, 1kHz PWM

  demoPlainFill();      // 1: the classic way, drawing on the visible page
  demoPagedFill();      // 2: the same fills, flipped from an off-screen page
  demoColorBars();      // 3: primitives, one page flip per screen
  demoPrimitives();
  demoTextScaling();
  demoGradient();       // 4: RGB gradient, one scan line in RAM at a time
  demoRotation();       // 5: 0, 90, 180, 270
  demoMirror();         //    NONE, X, Y, XY at rotation 0
  showFinalScreen();    // 6: final screen
}

void loop() {
  static uint32_t lastBoxStep = 0;
  const uint32_t now = millis();
  if (now - lastBoxStep >= 25) {
    lastBoxStep = now;
    stepBox();
  }
}
