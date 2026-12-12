/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "sensor.h"

#include <stdbool.h>
#include <sdkconfig.h>
#include <esp_log.h>
#include "i2c_bsp.h"
#include "i2c_equipment.h"
#include "rtc_types.h"

static Pcf85063Port *s_rtc = NULL;

static const char *TAG = "sensor";

static I2cMasterBus *s_bus  = NULL;
static Shtc3Port    *s_shtc3 = NULL;
static bool          s_ready  = false;

esp_err_t sensor_init(void)
{
    if(s_ready)
    {
        return ESP_OK;
    }

    /* Bus and device handles are created once; repeated add_device returns INVALID_STATE. */
    if(s_bus == NULL)
    {
        s_bus = new I2cMasterBus(CONFIG_SENSOR_I2C_SCL_GPIO, CONFIG_SENSOR_I2C_SDA_GPIO, CONFIG_SENSOR_I2C_PORT);
    }

    if(s_shtc3 == NULL)
    {
        s_shtc3 = new Shtc3Port(*s_bus);
    }

    if(s_shtc3->Shtc3_GetShtc3Id() == 0)
    {
        ESP_LOGE(TAG, "SHTC3 not found");
        return ESP_FAIL;
    }

    if(s_rtc == NULL)
    {
        s_rtc = new Pcf85063Port(*s_bus);
    }

    if(s_rtc->Rtc_Init() != ESP_OK)
    {
        ESP_LOGW(TAG, "PCF85063 not ready");
    }

    s_ready = true;
    ESP_LOGI(TAG, "SHTC3 ready, id=0x%04x", s_shtc3->Shtc3_GetShtc3Id());
    return ESP_OK;
}

esp_err_t sensor_read(float *temp, float *humi)
{
    if(!s_ready || temp == NULL || humi == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    if(s_shtc3->Shtc3_ReadTempHumi(temp, humi) != 0)
    {
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t sensor_read_rtc(rtc_time_t *out)
{
    if(!s_ready || s_rtc == NULL || out == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return s_rtc->Rtc_Read(out);
}

esp_err_t sensor_write_rtc(const rtc_time_t *in)
{
    if(!s_ready || s_rtc == NULL || in == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    return s_rtc->Rtc_Write(in);
}
