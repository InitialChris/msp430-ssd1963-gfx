/* ===========================================================================
 * SSD1963 16-bit Parallel Bus Configuration — AVR (Aligned 2-Port Bus)
 *
 * Maps the 16-bit data bus across two contiguous 8-bit ports (e.g., ATmega2560
 * PORTA/PORTC TFT shield pinout) using built-in pin primitives.
 * ========================================================================= */

#ifndef AVR_SSD1963_H
#define AVR_SSD1963_H

#define SSD1963_BUS_PRESENT 1
#define SSD1963_WIDTH  480
#define SSD1963_HEIGHT 272

/* Aligned 16-bit data bus (2-tuple: DDR, PORT) */
#define LCD_DATA_LO_PORT  DDRA, PORTA
#define LCD_DATA_HI_PORT  DDRC, PORTC

/* Control signals (3-tuple: DDR, PORT, MASK) */
#define LCD_RS_PIN        DDRG, PORTG, (1 << PG0)
#define LCD_WR_PIN        DDRG, PORTG, (1 << PG1)
#define LCD_RD_PIN        DDRG, PORTG, (1 << PG2)
#define LCD_CS_PIN        DDRD, PORTD, (1 << PD7)
#define LCD_RST_PIN       DDRL, PORTL, (1 << PL0)

#endif /* AVR_SSD1963_H */