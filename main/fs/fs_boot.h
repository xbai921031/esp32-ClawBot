/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Mount the filesystem and bind the Claw logical roots (DATA / SYSTEM). */
esp_err_t fs_boot(void);

#ifdef __cplusplus
}
#endif
