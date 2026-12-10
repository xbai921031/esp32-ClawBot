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

/* 初始化 SHTC3 温湿度传感器（I2C0，引脚由 Kconfig 配置） */
esp_err_t sensor_init(void);

/* 读取一次温湿度：temp 单位 °C，humi 单位 %RH */
esp_err_t sensor_read(float *temp, float *humi);

#ifdef __cplusplus
}
#endif

#endif
