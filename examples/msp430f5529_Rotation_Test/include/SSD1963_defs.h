/* ===========================================================================
 * SSD1963 16-bit Parallel Bus Configuration — MSP430 (Split / Unaligned Bus)
 *
 * Custom data bus mapping distributed across three non-contiguous ports), 
 * overriding SSD1963_DATA_INIT() and SSD1963_BUS_WRITE() while reusing 
 * standard control-pin primitives.
 * ========================================================================= */

#ifndef MSP_SSD1963_UNALIGNED_DEFS_H
#define MSP_SSD1963_UNALIGNED_DEFS_H

#define SSD1963_BUS_PRESENT 1
#define SSD1963_WIDTH  480
#define SSD1963_HEIGHT 272

/* Control signals (leave LCD_RD_PIN undefined when RD is tied to 3V3) */
#define LCD_RS_PIN        P4DIR, P4SEL, P4OUT, BIT6 // P4.6
#define LCD_WR_PIN        P4DIR, P4SEL, P4OUT, BIT7 // P4.7
// #define LCD_RD_PIN     P8DIR, P8SEL, P8OUT, BIT1
#define LCD_CS_PIN        P8DIR, P8SEL, P8OUT, BIT2 // P8.2
#define LCD_RST_PIN       P5DIR, P5SEL, P5OUT, BIT7 // P5.7

/* Split data bus ports and bit masks:
 *   DB0     -> P8.0
 *   DB1..7  -> P6.1..P6.7
 *   DB8..15 -> P7.0..P7.7 */
#define LCD_PORT_P6             P6DIR, P6SEL, P6OUT
#define LCD_PORT_P7             P7DIR, P7SEL, P7OUT
#define LCD_PORT_P8             P8DIR, P8SEL, P8OUT

#define LCD_P8_DB0_MASK         0x01
#define LCD_P6_DB1_7_DATA_MASK  0xFE

#define SSD1963_BUS_INIT()                                         \
  do {                                                              \
    SSD1963_PORT_INIT_OUT(LCD_PORT_P8, LCD_P8_DB0_MASK);            \
    SSD1963_PORT_INIT_OUT(LCD_PORT_P6, LCD_P6_DB1_7_DATA_MASK);     \
    SSD1963_PORT_INIT_OUT(LCD_PORT_P7, 0xFF);                       \
  } while (0)

#define SSD1963_BUS_WRITE(v)                                                                \
  do {                                                                                      \
    uint16_t _ssd_v = (uint16_t)(v);                                                        \
    P8OUT = (P8OUT & ~LCD_P8_DB0_MASK) | (_ssd_v & LCD_P8_DB0_MASK);                        \
    P6OUT = (P6OUT & ~LCD_P6_DB1_7_DATA_MASK) | (uint8_t)(_ssd_v & LCD_P6_DB1_7_DATA_MASK); \
    SSD1963_PORT_WRITE(LCD_PORT_P7, (uint8_t)(_ssd_v >> 8));                                \
  } while (0)

#endif /* MSP_SSD1963_UNALIGNED_DEFS_H */