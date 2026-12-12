/*
 *    Autor: xbai
 *    Date: 2026/12/09
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Ink is dark and background is light on this RLCD panel.
   Swap these two values to invert the whole UI. */
#define LCD_BG_COLOR    (1)
#define LCD_INK_COLOR   (0)

typedef enum
{
    LCD_FONT_SMALL = 0,   /* 6x13_tf,  footer and hints */
    LCD_FONT_BODY,        /* 8x13B_tf, labels and quotes */
    LCD_FONT_TITLE,       /* 10x20_tf, screen headers */
    LCD_FONT_DIGIT,       /* logisoso50_tn, digits only */
    LCD_FONT_DIGIT_M      /* logisoso42_tn, clock digits */
} lcd_font_t;

esp_err_t lcd_init(void);

/* Clear the whole buffer and reset the draw color to foreground. */
void lcd_clear(void);

/* Draw the 4-pixel inset border shared by all screens. */
void lcd_frame(void);

void lcd_set_font(lcd_font_t font);

/* y is the text baseline, not the top edge. */
void lcd_text(int x, int y, const char *text);

/* Horizontally centered on the 400 px width. */
void lcd_text_center(int y, const char *text);

/* Push the buffer to the panel. Always call this last. */
void lcd_flush(void);

/* Pixel width of text in the current font. */
int lcd_text_width(const char *text);

/* Filled rectangle, used for hand-drawn glyphs like the clock colon. */
void lcd_fill_box(int x, int y, int w, int h);

/* Draw an XBM bitmap (bit set = ink) at the given position. */
void lcd_bitmap(int x, int y, const uint8_t *xbm, int w, int h);

/* Outline circle, used for hand drawn symbols like the degree sign. */
void lcd_ring(int cx, int cy, int r);

/* Set the drawing color explicitly: LCD_INK_COLOR or LCD_BG_COLOR. */
void lcd_set_color(int color);


#ifdef __cplusplus
}
#endif
