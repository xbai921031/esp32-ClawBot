/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Load Claw config and start the agent. app_claw spawns the worker task. */
esp_err_t agent_boot_start(void);

#ifdef __cplusplus
}
#endif
