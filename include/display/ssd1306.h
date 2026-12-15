/**
 * @file ssd1306.h
 * @author jma
 * @date 2026-11-30
 * @brief Text driver for a 128x64 SSD1306 OLED display on TWI0 (I2C)
 *
 * The display is divided into 8 pages (rows) of 8 pixels each, and 128 columns.
 * Normal text uses a 5x7 font in 6x8 pixel cells: 21 characters x 8 lines.
 * Large text is the same font scaled 2x: 10 characters per line, 2 pages high.
 * Only ASCII 0x20-0x7E can be shown, plus a degree sign at 0x7F (SSD1306_DEGREE_CHAR).
 * Other characters are shown as '?'.
 */
#ifndef SSD1306_H
#define SSD1306_H

#include <stdint.h>

#define SSD1306_I2C_ADDRESS 0x3C    // 7-bit address (0x78 when written as an 8-bit address)
#define SSD1306_WIDTH       128
#define SSD1306_PAGES       8       // 64 pixels / 8 pixels per page

// The font has its own degree sign glyph on 0x7F (not part of ASCII).
// Use it with %c in snprintf - "\x7FC" in a string literal would be read as one hex escape.
#define SSD1306_DEGREE_CHAR ((char)0x7F)

// Initializes TWI0 and the display and clears the screen.
// Returns 1 if the display answered, otherwise 0. If the display does not answer,
// all other functions do nothing, so the rest of the program keeps running.
uint8_t Ssd1306_Init(void);

// Clears the whole screen
void Ssd1306_Clear(void);

// Writes text in the normal font. Column = 0-127 (pixels), Page = 0-7 (lines).
void Ssd1306_WriteString(uint8_t Column, uint8_t Page, const char *Text);

// Writes text in the 2x font. Uses Page and Page + 1.
void Ssd1306_WriteStringLarge(uint8_t Column, uint8_t Page, const char *Text);

#endif // SSD1306_H
