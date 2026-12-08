/*
 * SSD1963_Config.h - board wiring for this example
 *
 * MSP430F5529 LaunchPad, data bus on two whole ports:
 *   D0..D7   -> P6
 *   D8..D15  -> P7
 *
 * This header is included by the driver itself, so it must be reachable from
 * the include path (-Iinclude in platformio.ini). Keep it a constant object:
 * being visible when the driver is compiled is what lets the compiler fold
 * every register access into an absolute-address instruction.
 */

#ifndef SSD1963_Config_H
#define SSD1963_Config_H

#include "SSD1963_hw.h"

static const SSD1963Config SSD1963_Config = {
  SSD1963_PIN(P4, 6),   // RS   (register select: 0 = command, 1 = data)
  SSD1963_PIN(P4, 7),   // WR   (write strobe, active low)
  SSD1963_PIN(P8, 2),   // CS   (chip select, active low)
  SSD1963_PIN(P5, 7),   // RST  (reset, active low)
  SSD1963_NONE,         // RD   (tied high: the driver only writes)
  SSD1963_PORT(P6),     // D0..D7
  SSD1963_PORT(P7),     // D8..D15
  480, 272              // panel size in its native orientation
};

#endif /* SSD1963_Config_H */
