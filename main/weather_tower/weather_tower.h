/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#ifndef WEATHER_TOWER_H
#define WEATHER_TOWER_H

#include <stdbool.h>

#include "esp_err.h"

/* Load the weekly counter and take the first sample. Call before the UI task. */
esp_err_t weather_tower_init(void);

/* Manual query: sample, bump the weekly counter, redraw. */
void weather_tower_enter(void);

/* Call once per UI tick. Samples every 30 s, raises at most one alert per 30 min.
 * Returns true when the screen needs to be redrawn. */
bool weather_tower_poll(void);

/* Call once per UI tick while the weather screen is visible. Redraws every
 * second so the clock keeps running. */
void weather_tower_tick(void);

/* True while the alert banner should be shown. */
bool weather_tower_alert_active(void);

/* Full redraw from the last sample. */
void weather_tower_draw(bool alert);

#endif
