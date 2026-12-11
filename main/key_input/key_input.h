/*
 *    Autor: xbai
 *    Date: 2026/12/11
 */

#pragma once

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "user_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    KEY_EVENT_NONE = 0,
    KEY_EVENT_KEY_SHORT,
    KEY_EVENT_KEY_LONG,
    KEY_EVENT_BOOT_SHORT,
    KEY_EVENT_BOOT_LONG,
} key_event_t;

esp_err_t key_input_init(void);
key_event_t key_poll(void);

#ifdef __cplusplus
}
#endif
