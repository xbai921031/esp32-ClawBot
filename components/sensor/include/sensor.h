/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#ifndef SENSOR_H
#define SENSOR_H

#include "esp_err.h"
#include "rtc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Bring up SHTC3 on I2C0. Pins and clock come from Kconfig. */
esp_err_t sensor_init(void);

/* Single read. temp in Celsius, humi in %RH. */
esp_err_t sensor_read(float *temp, float *humi);

/* Reads year/month/day/hour/minute/second from the PCF85063. */
esp_err_t sensor_read_rtc(rtc_time_t *out);

/* Writes the RTC, use it once to set a correct time. */
esp_err_t sensor_write_rtc(const rtc_time_t *in);

#ifdef __cplusplus
}
#endif

#endif
