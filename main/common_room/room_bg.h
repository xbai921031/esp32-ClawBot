#ifndef ROOM_BG_XBM_H
#define ROOM_BG_XBM_H

#include <stdint.h>

/* 400x300 1-bit background layer, bit set = ink (draw with LCD_INK_COLOR). */
#define ROOM_BG_WIDTH     (400)
#define ROOM_BG_HEIGHT    (300)

extern const uint8_t room_bg_xbm[];

#endif
