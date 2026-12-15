// SSD1963_hw.h
// Pin and port descriptors for SSD1963_16bit, resolved at compile time.
//
// Driving a GPIO directly on an MSP430 takes four port registers plus a bit
// mask (BITn):
//
//   PxDIR  direction  (1 = output, 0 = input)
//   PxSEL  function   (0 = GPIO, 1 = peripheral function)
//   PxOUT  output     (1 = high, 0 = low)
//   PxIN   input      (1 = high, 0 = low)
//
// The whole mapping sits in a constant-initialised ::SSD1963Config, so every
// access folds to a direct register read or write. The project supplies it as
// @c SSD1963_Config from its include path (see examples/include):
//
//   static const SSD1963Config SSD1963_Config = {
//     SSD1963_PIN(P4, 6),   // RS   register select (0 = command, 1 = data)
//     SSD1963_PIN(P4, 7),   // WR   write strobe, active low
//     SSD1963_PIN(P8, 2),   // CS   chip select, active low
//     SSD1963_PIN(P5, 7),   // RST  hardware reset, active low
//     SSD1963_PIN(P8, 0),   // RD   read strobe, active low
//     SSD1963_PORT(P6),     // D0..D7
//     SSD1963_PORT(P7),     // D8..D15
//     480, 272              // panel size in its native orientation
//   };
//
// CS, RST and RD can be left out with ::SSD1963_NONE when they are hardwired:
// CS tied low, RST and RD tied high.
//
// Each data byte must map to one contiguous 8-bit port: a split bus is not
// supported, it would double the port writes per pixel.

#ifndef SSD1963_HW_H
#define SSD1963_HW_H

#include <stdint.h>

// Forces inlining of the innermost bus helpers; the toolchain has no LTO, so a
// call per pixel would cost more than the stores it saves.
#if defined(__GNUC__)
  #define SSD1963_INLINE __attribute__((always_inline))
#else
  #define SSD1963_INLINE
#endif

// Compile-time description of one GPIO pin, driven by direct register access.
struct SSD1963Pin {
  volatile uint8_t *dir;        // PxDIR: direction register.
  volatile uint8_t *sel;        // PxSEL: function select register.
  volatile uint8_t *out;        // PxOUT: output register.
  const volatile uint8_t *in;   // PxIN: input register, read path only.
  uint8_t           mask;       // BITn of the pin inside the port.

  // Dummy target for unconnected pins (::SSD1963_NONE) to avoid runtime null checks.
  static uint8_t sink;

  // Configures the pin as a GPIO output.
  void output()  const SSD1963_INLINE { *sel &= (uint8_t)~mask; *dir |= mask; }

  // Configures the pin as a GPIO input with no pull resistor.
  void input()   const SSD1963_INLINE { *sel &= (uint8_t)~mask; *dir &= (uint8_t)~mask; *out &= (uint8_t)~mask; }

  // Drives the pin to a level only known at runtime. 
  // For a constant level prefer high()/low(), which is folded.
  void set(bool level) const SSD1963_INLINE { level ? *out |= mask : *out &= (uint8_t)~mask;}

  // Drives the pin high.
  void high()    const SSD1963_INLINE { *out |=  mask; }

  // Drives the pin low.
  void low()     const SSD1963_INLINE { *out &= (uint8_t)~mask; }

  // Generates an active-low strobe pulse: drive low, then high.
  void strobe()  const SSD1963_INLINE { *out &= (uint8_t)~mask; *out |= mask; }

  // Reads the current level of the pin.
  bool read()    const SSD1963_INLINE { return (*in & mask) != 0; }

  // Reports whether the pin is wired.
  bool connected() const { return mask != 0; }
};

// Compile-time description of one whole 8-bit GPIO port.
struct SSD1963Port {
  volatile uint8_t *dir;        // PxDIR: direction register.
  volatile uint8_t *sel;        // PxSEL: function select register.
  volatile uint8_t *out;        // PxOUT: output register.
  const volatile uint8_t *in;   // PxIN: input register, read path only.

  // Configures all pins of the port as GPIO outputs and drives them low.
  void output() const SSD1963_INLINE { *sel = 0; *dir = 0xFF; *out = 0; }

  // Configures all pins of the port as GPIO inputs and clears the latch.
  void input()  const SSD1963_INLINE { *sel = 0; *dir = 0; *out = 0; }

  // Set the value of the port to the given 8-bit value.
  void set(uint8_t v) const SSD1963_INLINE { *out = v; }

  // Drives all pins of the port high.
  void high()   const SSD1963_INLINE { *out = 0xFF; }

  // Drives all pins of the port low.
  void low()    const SSD1963_INLINE { *out = 0; }

  // Reads back the whole port.
  uint8_t read() const SSD1963_INLINE { return *in; }
};


// HSYNC/VSYNC timing of the panel, as programmed by 0xB4 and 0xB6.
struct SSD1963Sync {
  uint16_t ht;   // 0xB4: total horizontal period.
  uint16_t hps;  // 0xB4: HSYNC start position.
  uint16_t hpw;  // 0xB4: HSYNC pulse width.
  uint16_t lps;  // 0xB4: LPS delay (non-overlap of the line pulse).
  uint16_t vt;   // 0xB6: total vertical period.
  uint16_t vps;  // 0xB6: VSYNC start position.
  uint16_t vpw;  // 0xB6: VSYNC pulse width.
  uint16_t fps;  // 0xB6: FPS delay (non-overlap of the frame pulse).
};

// Complete wiring and panel description of one SSD1963 module.
struct SSD1963Config {
  SSD1963Pin  rs;       // MANDATORY - register select  (0 = command, 1 = data).
  SSD1963Pin  wr;       // MANDATORY - write strobe     (active low).
  SSD1963Pin  cs;       // OPTIONAL  - chip select      (active low; ::SSD1963_NONE if tied low).
  SSD1963Pin  rst;      // OPTIONAL  - hardware reset   (active low; ::SSD1963_NONE if tied high).
  SSD1963Pin  rd;       // OPTIONAL  - read strobe      (active low; ::SSD1963_NONE if tied high).
  SSD1963Port lo;       // Data bus D0..D7.
  SSD1963Port hi;       // Data bus D8..D15.
  uint16_t    width;    // Panel width in its native orientation.
  uint16_t    height;   // Panel height in its native orientation.
};

/**
 * @def SSD1963_PIN
 * @brief Builds an ::SSD1963Pin from a port name and a bit number.
 * @param p Port name without the register suffix, e.g. @c P4.
 * @param b Bit number inside the port, 0 to 7.
 */
#define SSD1963_PIN(p, b)  { &p##DIR, &p##SEL, &p##OUT, &p##IN, (uint8_t)(1u << (b)) }

/**
 * @def SSD1963_PORT
 * @brief Builds an ::SSD1963Port from a port name.
 * @param p Port name without the register suffix, e.g. @c P6.
 */
#define SSD1963_PORT(p)    { &p##DIR, &p##SEL, &p##OUT, &p##IN }

/**
 * @def SSD1963_NONE
 * @brief Declares a control pin as not wired.
 */
#define SSD1963_NONE       { &SSD1963Pin::sink, &SSD1963Pin::sink, \
                             &SSD1963Pin::sink, &SSD1963Pin::sink, 0 }

#endif /* SSD1963_HW_H */
