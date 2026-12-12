#ifndef WEATHER_BG_H
#define WEATHER_BG_H

#include <stdint.h>

/* 400x300 1-bit background layer, bit set = ink (draw with LCD_INK_COLOR). */
#define WEATHER_BG_WIDTH     (400)
#define WEATHER_BG_HEIGHT    (300)

extern const uint8_t weather_bg_xbm[];

#endif
