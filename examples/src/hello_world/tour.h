// tour.h
// Shared declarations of the hello_world feature tour.

#ifndef HELLO_WORLD_TOUR_H
#define HELLO_WORLD_TOUR_H

#include <Arduino.h>
#include "SSD1963_16bit.h"

/// The panel driver, defined in main.cpp.
extern SSD1963_16bit tft;

/// Page currently on the panel (kept in step with showPage()), in scene.cpp.
extern uint8_t visiblePage;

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

// scene.cpp
void newScene(uint16_t bg);
void presentScene(void);

void printCentered(const char *text, int16_t y, uint8_t size, uint16_t fg, uint16_t bg);
void printCenteredRainbow(const char *text, int16_t y, uint8_t size, uint16_t bg);
void drawOrientationMarker(const char *label);

// demos.cpp
void demoPlainFill(void);
void demoPagedFill(void);
void demoColorBars(void);
void demoPrimitives(void);
void demoTextScaling(void);
void demoGradient(void);
void demoRotation(void);
void demoMirror(void);

// final_screen.cpp
void showFinalScreen(void);
void stepBox(void);

#endif /* HELLO_WORLD_TOUR_H */
