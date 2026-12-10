/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#ifndef SENSOR_H
#define SENSOR_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Bring up SHTC3 on I2C0. Pins and clock come from Kconfig. */
esp_err_t sensor_init(void);

/* Single read. temp in Celsius, humi in %RH. */
esp_err_t sensor_read(float *temp, float *humi);

#ifdef __cplusplus
}
#endif

#endif
