/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Bring up the HTTP server: static frontend + REST API. */
esp_err_t web_service_start(void);

#ifdef __cplusplus
}
#endif
