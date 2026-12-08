/**
 * SSD1963_hw.h - Direct MSP430 GPIO port definitions to bypass digitalWrite() overhead
 * -----------------------------------------------------------------------------------
 *
 * To drive a GPIO pin directly on an MSP430, the driver requires four port registers
 * (PxDIR, PxSEL, PxOUT, PxIN) and a bit mask (BITn):
 *   - PxDIR : direction register       (1 = output, 0 = input)
 *   - PxSEL : function select register (0 = GPIO, 1 = peripheral function)
 *   - PxOUT : output register          (1 = high, 0 = low)
 *   - PxIN  : input register           (1 = high, 0 = low)
 *   - BITn  : bit mask for pin n       (1 << n)
 *
 * PxIN is included so pins and data ports can also be read back—needed for status
 * inputs (such as the panel's TE output) and 8080 bus read cycles—without adding
 * overhead to the write path.
 *
 * The entire pin mapping is stored as a constant-initialized aggregate, so it is
 * resolved at compile time.
 *
 * Example for a 480x272 panel — create a configuration header (e.g., SSD1963_Config.h)
 * in your include directory and define:
 * ---------------------------------------------------------------------------------------
 * #ifndef SSD1963_CONFIG_H
 * #define SSD1963_CONFIG_H
 * #include "SSD1963_hw.h" 
 * 
 * static const SSD1963Config SSD1963_Config = {
 *   SSD1963_PIN(P4, 1),   // RS   (register select: 0 = command, 1 = data)
 *   SSD1963_PIN(P4, 2),   // WR   (write strobe, active low)
 *   SSD1963_PIN(P4, 3),   // CS   (chip select, active low)
 *   SSD1963_PIN(P4, 4),   // RST  (reset, active low)
 *   SSD1963_PIN(P4, 5),   // RD   (read strobe, active low)
 *   SSD1963_PORT(P6),     // D0..D7
 *   SSD1963_PORT(P7),     // D8..D15
 *   480, 272              // Native panel resolution (width, height)
 * };
 * #endif
 * ---------------------------------------------------------------------------------------
 * 
 * Remember to add the configuration header to your include path (e.g., -Iinclude in platformio.ini).
 * 
 * Because the data bus is 16 bits wide, two full 8-bit ports are required. To maximize
 * throughput, split data buses are not supported; each byte of the bus must map to a
 * single, contiguous port.
 *
 * CS, RST, and RD can be omitted with SSD1963_NONE if hardwired to a fixed logic level:
 * CS must be tied low, whereas RST and RD must be tied high.
 */

#ifndef SSD1963_PINS_H
#define SSD1963_PINS_H

#include <stdint.h>

// These accessors are the innermost level of the driver: a bus cycle runs eight
// of them, so a call per accessor would cost more than the register write. At
// -Os GCC 4.6 emits an out-of-line copy and calls it, hence the forced inline.
#if defined(__GNUC__)
  #define SSD1963_PIN_INLINE __attribute__((always_inline))
#else
  #define SSD1963_PIN_INLINE
#endif

// Pin structure for manipulating GPIO pins directly on an MSP430.
struct SSD1963Pin {
  volatile uint8_t *dir;        // PxDIR
  volatile uint8_t *sel;        // PxSEL
  volatile uint8_t *out;        // PxOUT
  const volatile uint8_t *in;   // PxIN (read-only register, read path only)
  uint8_t           mask;       // BITn

  // Dummy target for unconnected pins (SSD1963_NONE) to avoid runtime null checks
  static uint8_t sink;

  // Configure pin as GPIO output
  void output()  const SSD1963_PIN_INLINE { *sel &= (uint8_t)~mask; *dir |= mask; }

  // Configure pin as GPIO input
  void input()   const SSD1963_PIN_INLINE { *sel &= (uint8_t)~mask; *dir &= (uint8_t)~mask; *out &= (uint8_t)~mask; }

  // Drive the pin to a level known only at runtime.
  // For a constant level use high()/low().
  void set(bool level) const SSD1963_PIN_INLINE { level ? *out |= mask : *out &= (uint8_t)~mask;}

  // Drive pin high
  void high()    const SSD1963_PIN_INLINE { *out |=  mask; }

  // Drive pin low
  void low()     const SSD1963_PIN_INLINE { *out &= (uint8_t)~mask; }

  // Generate an active-low strobe pulse (drive low, then high)
  void strobe()  const SSD1963_PIN_INLINE { *out &= (uint8_t)~mask; *out |= mask; }

  // Read the current level of the pin (requires it to be configured as input)
  bool read()    const SSD1963_PIN_INLINE { return (*in & mask) != 0; }

  // Check if the pin is connected (mask != 0)
  bool connected() const { return mask != 0; }
};

// Port structure for manipulating 8-bit GPIO ports directly on an MSP430.
struct SSD1963Port {
  volatile uint8_t *dir;        // PxDIR
  volatile uint8_t *sel;        // PxSEL
  volatile uint8_t *out;        // PxOUT
  const volatile uint8_t *in;   // PxIN (read-only register, read path only)

  // Configure all pins of the port as GPIO outputs and drive them low
  void output() const SSD1963_PIN_INLINE { *sel = 0; *dir = 0xFF; *out = 0; }

  // Configure all pins of the port as GPIO inputs, latch cleared
  void input()  const SSD1963_PIN_INLINE { *sel = 0; *dir = 0; *out = 0; }
  
  // Drive the whole byte
  void set(uint8_t v) const SSD1963_PIN_INLINE { *out = v; }

  // Drive all pins of the port high
  void high()   const SSD1963_PIN_INLINE { *out = 0xFF; }

  // Drive all pins of the port low
  void low()    const SSD1963_PIN_INLINE { *out = 0; }

  // Read back the whole byte (requires the port to be configured as input)
  uint8_t read() const SSD1963_PIN_INLINE { return *in; }
};

// SSD1963 hardware wiring and panel configuration
struct SSD1963Config {
  SSD1963Pin  rs;       // MANDATORY - register select  (0 = command, 1 = data)
  SSD1963Pin  wr;       // MANDATORY - write strobe     (active low)
  SSD1963Pin  cs;       // OPTIONAL  - chip select      (active low; use SSD1963_NONE if tied low)
  SSD1963Pin  rst;      // OPTIONAL  - hardware reset   (active low; use SSD1963_NONE if tied high)
  SSD1963Pin  rd;       // OPTIONAL  - read strobe      (active low; use SSD1963_NONE if tied high)
  SSD1963Port lo;       // Data Bus D0..D7
  SSD1963Port hi;       // Data Bus D8..D15 
  uint16_t    width;    // Panel Width in its native orientation
  uint16_t    height;   // Panel Height in its native orientation
};

// Define an MSP430 pin: p = port name (e.g. P4), b = bit number (0..7)
#define SSD1963_PIN(p, b)  { &p##DIR, &p##SEL, &p##OUT, &p##IN, (uint8_t)(1u << (b)) }

// Define an MSP430 8-bit port: p = port name (e.g. P6)
#define SSD1963_PORT(p)    { &p##DIR, &p##SEL, &p##OUT, &p##IN }

// Declare an optional control pin as unconnected
#define SSD1963_NONE       { &SSD1963Pin::sink, &SSD1963Pin::sink, \
                             &SSD1963Pin::sink, &SSD1963Pin::sink, 0 }

#endif /* SSD1963_PINS_H */
