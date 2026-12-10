/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* NVS + netif + default event loop. Must run before any network module. */
esp_err_t sys_boot(void);

#ifdef __cplusplus
}
#endif
