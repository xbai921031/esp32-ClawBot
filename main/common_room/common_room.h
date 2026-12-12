/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#ifndef COMMON_ROOM_H
#define COMMON_ROOM_H

#include <stdbool.h>

#include "esp_err.h"
#include "key_input.h"

/* Reset the focus session to READY. Call before the UI task starts. */
esp_err_t common_room_init(void);

/* Called when the screen becomes visible, redraws from the current state. */
void common_room_enter(void);

/* Call once per UI tick. Returns true when the visible second changed, so the
 * caller decides whether to redraw. The session keeps running while hidden. */
bool common_room_tick(void);

/* Forward KEY events while this screen is visible. */
void common_room_handle_key(key_event_t ev);

/* Full redraw from the current state. */
void common_room_draw(void);

#endif
