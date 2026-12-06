#ifndef SSD1963_16BIT_HW_H
#define SSD1963_16BIT_HW_H

#include <stdint.h>

/* ===========================================================================
 * Built-in architecture primitives (auto-detected, still overridable)
 * ========================================================================= */
#if defined(__MSP430__)
  #include <msp430.h>
  #define SSD1963_AVAILABLE

  /* 4-tuple pin: (DIR, SEL, OUT, MASK) | 3-tuple port: (DIR, SEL, OUT) */
  #define _SSD_MSP_PIN_INIT_OUT(dir, sel, out, mask) \
    do { (sel) &= ~(mask); (dir) |= (mask); (out) |= (mask); } while (0)
  #define _SSD_MSP_PIN_HIGH(dir, sel, out, mask)      ((out) |=  (mask))
  #define _SSD_MSP_PIN_LOW(dir, sel, out, mask)       ((out) &= ~(mask))
  #define _SSD_MSP_PIN_OUT_REG(dir, sel, out, mask)   (out)
  #define _SSD_MSP_PIN_MASK_VAL(dir, sel, out, mask)  (mask)

  #define _SSD_MSP_PORT_INIT_OUT(dir, sel, out, mask) \
    do { (sel) &= ~(mask); (dir) |= (mask); (out) &= ~(mask); } while (0)
  #define _SSD_MSP_PORT_WRITE(dir, sel, out, val)     ((out) = (uint8_t)(val))

  #ifndef SSD1963_PIN_INIT_OUT
    #define SSD1963_PIN_INIT_OUT(pin)         _SSD_MSP_PIN_INIT_OUT(pin)
  #endif
  #ifndef SSD1963_PIN_HIGH
    #define SSD1963_PIN_HIGH(pin)             _SSD_MSP_PIN_HIGH(pin)
  #endif
  #ifndef SSD1963_PIN_LOW
    #define SSD1963_PIN_LOW(pin)              _SSD_MSP_PIN_LOW(pin)
  #endif
  #ifndef SSD1963_PORT_INIT_OUT
    #define SSD1963_PORT_INIT_OUT(port, mask) _SSD_MSP_PORT_INIT_OUT(port, mask)
  #endif
  #ifndef SSD1963_PORT_WRITE
    #define SSD1963_PORT_WRITE(port, val)     _SSD_MSP_PORT_WRITE(port, val)
  #endif

  #define _SSD_MSP_EXPAND_OUT_REG(pin)   _SSD_MSP_PIN_OUT_REG(pin)
  #define _SSD_MSP_EXPAND_MASK_VAL(pin)  _SSD_MSP_PIN_MASK_VAL(pin)

  #define _SSD_WR_OUT_REG()   _SSD_MSP_EXPAND_OUT_REG(LCD_WR_PIN)
  #define _SSD_WR_MASK_VAL()  _SSD_MSP_EXPAND_MASK_VAL(LCD_WR_PIN)

#elif defined(__AVR__)
  #include <avr/io.h>
  #define SSD1963_AVAILABLE

  /* 3-tuple pin: (DDR, PORT, MASK) | 2-tuple port: (DDR, PORT) */
  #define _SSD_AVR_PIN_INIT_OUT(ddr, port, mask) \
    do { (ddr) |= (mask); (port) |= (mask); } while (0)
  #define _SSD_AVR_PIN_HIGH(ddr, port, mask)      ((port) |=  (mask))
  #define _SSD_AVR_PIN_LOW(ddr, port, mask)       ((port) &= ~(mask))
  #define _SSD_AVR_PIN_OUT_REG(ddr, port, mask)   (port)
  #define _SSD_AVR_PIN_MASK_VAL(ddr, port, mask)  (mask)

  #define _SSD_AVR_PORT_INIT_OUT(ddr, port, mask) \
    do { (ddr) |= (mask); (port) &= ~(mask); } while (0)
  #define _SSD_AVR_PORT_WRITE(ddr, port, val)     ((port) = (uint8_t)(val))

  #ifndef SSD1963_PIN_INIT_OUT
    #define SSD1963_PIN_INIT_OUT(pin)         _SSD_AVR_PIN_INIT_OUT(pin)
  #endif
  #ifndef SSD1963_PIN_HIGH
    #define SSD1963_PIN_HIGH(pin)             _SSD_AVR_PIN_HIGH(pin)
  #endif
  #ifndef SSD1963_PIN_LOW
    #define SSD1963_PIN_LOW(pin)              _SSD_AVR_PIN_LOW(pin)
  #endif
  #ifndef SSD1963_PORT_INIT_OUT
    #define SSD1963_PORT_INIT_OUT(port, mask) _SSD_AVR_PORT_INIT_OUT(port, mask)
  #endif
  #ifndef SSD1963_PORT_WRITE
    #define SSD1963_PORT_WRITE(port, val)     _SSD_AVR_PORT_WRITE(port, val)
  #endif

  #define _SSD_AVR_EXPAND_OUT_REG(pin)   _SSD_AVR_PIN_OUT_REG(pin)
  #define _SSD_AVR_EXPAND_MASK_VAL(pin)  _SSD_AVR_PIN_MASK_VAL(pin)

  #define _SSD_WR_OUT_REG()   _SSD_AVR_EXPAND_OUT_REG(LCD_WR_PIN)
  #define _SSD_WR_MASK_VAL()  _SSD_AVR_EXPAND_MASK_VAL(LCD_WR_PIN)
#endif

#if !defined(SSD1963_AVAILABLE)
  #error "Unsupported MCU: define SSD1963_PIN_INIT_OUT, SSD1963_PIN_HIGH, and SSD1963_PIN_LOW manually."
#endif

/* ---------------------------------------------------------------------------
 * Mandatory control signals (RS, WR)
 * ------------------------------------------------------------------------- */
#ifdef LCD_RS_PIN
  #define SSD1963_RS_INIT()     do { SSD1963_PIN_INIT_OUT(LCD_RS_PIN); SSD1963_PIN_LOW(LCD_RS_PIN); } while (0)
  #define SSD1963_RS_COMMAND()  SSD1963_PIN_LOW(LCD_RS_PIN)
  #define SSD1963_RS_DATA()     SSD1963_PIN_HIGH(LCD_RS_PIN)
#else
  #error "LCD_RS_PIN must be defined."
#endif

#ifdef LCD_WR_PIN
  #define SSD1963_WR_INIT()     SSD1963_PIN_INIT_OUT(LCD_WR_PIN)
  #define SSD1963_WR_STROBE()             \
    do {                                  \
      SSD1963_PIN_LOW(LCD_WR_PIN);        \
      SSD1963_PIN_HIGH(LCD_WR_PIN);       \
    } while (0)
#else
  #error "LCD_WR_PIN must be defined."
#endif

/* ---------------------------------------------------------------------------
 * Optional control signals (CS, RD, RST)
 * ------------------------------------------------------------------------- */

#ifdef LCD_CS_PIN
  #define SSD1963_CS_INIT()     SSD1963_PIN_INIT_OUT(LCD_CS_PIN)
  #define SSD1963_CS_LOW()      SSD1963_PIN_LOW(LCD_CS_PIN)
  #define SSD1963_CS_HIGH()     SSD1963_PIN_HIGH(LCD_CS_PIN)
#else
  #warning "LCD_CS_PIN is not defined. Assuming CS# is tied low."
  #define SSD1963_CS_INIT()     do {} while (0)
  #define SSD1963_CS_LOW()      do {} while (0)
  #define SSD1963_CS_HIGH()     do {} while (0)
#endif

#ifdef LCD_RD_PIN
  #define SSD1963_RD_INIT()     SSD1963_PIN_INIT_OUT(LCD_RD_PIN)
  #define SSD1963_RD_LOW()      SSD1963_PIN_LOW(LCD_RD_PIN)
  #define SSD1963_RD_HIGH()     SSD1963_PIN_HIGH(LCD_RD_PIN)
#else
  #warning "LCD_RD_PIN is not defined. Assuming RD# is tied high."
  #define SSD1963_RD_INIT()     do {} while (0)
  #define SSD1963_RD_LOW()      do {} while (0)
  #define SSD1963_RD_HIGH()     do {} while (0)
#endif

#ifdef LCD_RST_PIN
  #define SSD1963_RST_INIT()    SSD1963_PIN_INIT_OUT(LCD_RST_PIN)
  #define SSD1963_RST_LOW()     SSD1963_PIN_LOW(LCD_RST_PIN)
  #define SSD1963_RST_HIGH()    SSD1963_PIN_HIGH(LCD_RST_PIN)
#else
  #warning "LCD_RST_PIN is not defined. Assuming RST# is tied high."
  #define SSD1963_RST_INIT()    do {} while (0)
  #define SSD1963_RST_LOW()     do {} while (0)
  #define SSD1963_RST_HIGH()    do {} while (0)
#endif


/* ---------------------------------------------------------------------------
 * Control-pin initializer (usable standalone inside custom SSD1963_BUS_INIT)
 * ------------------------------------------------------------------------- */
#ifndef SSD1963_CTRL_INIT
  #define SSD1963_CTRL_INIT()                                                 \
    do {                                                                      \
      SSD1963_WR_INIT();                                                      \
      SSD1963_RS_INIT();                                                      \
      SSD1963_CS_INIT();                                                     \
      SSD1963_RD_INIT();                                                     \
      SSD1963_RST_INIT();                                                    \
    } while (0)
#endif

/* ---------------------------------------------------------------------------
 * Default 16-bit aligned 2-port data bus (overridable by user header)
 * ------------------------------------------------------------------------- */
#ifndef SSD1963_BUS_WRITE
  #if defined(LCD_DATA_LO_PORT) && defined(LCD_DATA_HI_PORT) && defined(SSD1963_PORT_WRITE)
    #define SSD1963_BUS_WRITE(v)                                  \
      do {                                                        \
        uint16_t _ssd_v = (uint16_t)(v);                          \
        SSD1963_PORT_WRITE(LCD_DATA_LO_PORT, (uint8_t)(_ssd_v));  \
        SSD1963_PORT_WRITE(LCD_DATA_HI_PORT, (uint8_t)(_ssd_v >> 8)); \
      } while (0)
  #else
    #error "Define LCD_DATA_LO/HI_PORT + SSD1963_PORT_WRITE, or custom SSD1963_BUS_WRITE(v)."
  #endif
#endif

#ifndef SSD1963_BUS_INIT
  #if defined(LCD_DATA_LO_PORT) && defined(LCD_DATA_HI_PORT) && defined(SSD1963_PORT_INIT_OUT)
    #define SSD1963_BUS_INIT()                                   \
      do {                                                        \
        SSD1963_PORT_INIT_OUT(LCD_DATA_LO_PORT, 0xFF);            \
        SSD1963_PORT_INIT_OUT(LCD_DATA_HI_PORT, 0xFF);            \
      } while (0)
  #else
    #error "Define LCD_DATA_LO/HI_PORT + SSD1963_PORT_INIT_OUT, or custom SSD1963_DATA_INIT()."
  #endif
#endif

/* ===========================================================================
 * Fast solid-color pixel stream
 * Note: No ISR may modify other pins on the same WR port while this macro runs,
 * as _wr0 and _wr1 snapshot the port state upon entry.
 * ========================================================================= */
#ifndef SSD1963_STREAM_SOLID
  #if defined(_SSD_WR_OUT_REG) && defined(_SSD_WR_MASK_VAL)
    #define SSD1963_STREAM_SOLID(n)                                             \
      do {                                                                      \
        uint32_t _left = (n);                                                   \
        uint8_t  _wr0 = (uint8_t)(_SSD_WR_OUT_REG() & ~_SSD_WR_MASK_VAL());     \
        uint8_t  _wr1 = (uint8_t)(_wr0 | _SSD_WR_MASK_VAL());                   \
        while (_left) {                                                         \
          uint16_t _chunk = (_left > 0xFFFFUL) ? 0xFFFF : (uint16_t)_left;      \
          _left -= _chunk;                                                      \
          while (_chunk >= 8) {                                                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _SSD_WR_OUT_REG() = _wr0; _SSD_WR_OUT_REG() = _wr1;                 \
            _chunk -= 8;                                                        \
          }                                                                     \
          while (_chunk--) {                                                    \
            _SSD_WR_OUT_REG() = _wr0;                                           \
            _SSD_WR_OUT_REG() = _wr1;                                           \
          }                                                                     \
        }                                                                       \
      } while (0)
  #endif
#endif

#endif /* SSD1963_16BIT_HW_H */