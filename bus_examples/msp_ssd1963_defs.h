/* ===========================================================================
 * SSD1963 16-bit Parallel Bus Configuration — MSP430 (Aligned 2-Port Bus)
 *
 * Maps the 16-bit data bus across two contiguous 8-bit ports (DB0..7 on Port A,
 * DB8..15 on Port B) using built-in MSP430 primitives.
 * ========================================================================= */

#ifndef MSP_SSD1963_DEFS_H
#define MSP_SSD1963_DEFS_H

#define SSD1963_BUS_PRESENT 1
#define SSD1963_WIDTH  480
#define SSD1963_HEIGHT 272

/* Aligned 16-bit data bus: P6 = DB0..DB7, P7 = DB8..DB15 */
#define LCD_DATA_LO_PORT  P6DIR, P6SEL, P6OUT // P6.0..P6.7
#define LCD_DATA_HI_PORT  P7DIR, P7SEL, P7OUT // P7.0..P7.7

/* Control signals (4-tuple: DIR, SEL, OUT, MASK) */
#define LCD_RS_PIN        P4DIR, P4SEL, P4OUT, BIT0 // P4.0
#define LCD_WR_PIN        P4DIR, P4SEL, P4OUT, BIT1 // P4.1
#define LCD_RD_PIN        P4DIR, P4SEL, P4OUT, BIT2 // P4.2
#define LCD_CS_PIN        P4DIR, P4SEL, P4OUT, BIT3 // P4.3
#define LCD_RST_PIN       P4DIR, P4SEL, P4OUT, BIT4 // P4.4

#endif /* MSP_SSD1963_DEFS_H */