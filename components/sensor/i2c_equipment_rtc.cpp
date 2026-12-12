/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#include "i2c_equipment.h"

#include <esp_log.h>

/* PCF85063A registers used here */
#define RTC_REG_CTRL1       (0x00)
#define RTC_REG_TIME        (0x04)   /* seconds .. years, 7 bytes */
#define RTC_CTRL1_STOP      (0x20)   /* 1 = clock stopped */
#define RTC_CTRL1_12_24     (0x02)   /* 1 = 12-hour mode   */

uint8_t Pcf85063Port::BcdToDec(uint8_t value)
{
    return (uint8_t)(((value >> 4) * 10) + (value & 0x0F));
}

uint8_t Pcf85063Port::DecToBcd(uint8_t value)
{
    return (uint8_t)(((value / 10) << 4) | (value % 10));
}

Pcf85063Port::Pcf85063Port(I2cMasterBus &i2cbus) : i2cbus_(i2cbus)
{
    i2c_device_config_t dev_cfg = {};

    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.scl_speed_hz    = 400000;
    dev_cfg.device_address  = RtcAddress;

    ESP_ERROR_CHECK(i2c_master_bus_add_device(i2cbus.Get_I2cBusHandle(), &dev_cfg, &I2c_DevRtc));
}

Pcf85063Port::~Pcf85063Port()
{
    if(I2c_DevRtc != NULL)
    {
        i2c_master_bus_rm_device(I2c_DevRtc);
        I2c_DevRtc = NULL;
    }
}

esp_err_t Pcf85063Port::Rtc_Init(void)
{
    uint8_t ctrl1 = 0;

    if(i2cbus_.i2c_read_buff(I2c_DevRtc, RTC_REG_CTRL1, &ctrl1, 1) != 0)
    {
        ESP_LOGE(TAG, "ctrl1 read failed");
        return ESP_FAIL;
    }

    /* 24-hour mode, oscillator running. */
    ctrl1 &= (uint8_t)~RTC_CTRL1_STOP;
    ctrl1 &= (uint8_t)~RTC_CTRL1_12_24;

    if(i2cbus_.i2c_write_buff(I2c_DevRtc, RTC_REG_CTRL1, &ctrl1, 1) != 0)
    {
        ESP_LOGE(TAG, "ctrl1 write failed");
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t Pcf85063Port::Rtc_Read(rtc_time_t *out)
{
    uint8_t block[11];
    uint8_t reg = RTC_REG_CTRL1;

    if(out == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    /* One block read from 0x00 so every byte comes from the same transaction. */
    if(i2cbus_.i2c_master_write_read_dev(I2c_DevRtc, &reg, 1, block, sizeof(block)) != 0)
    {
        return ESP_FAIL;
    }

    out->second  = BcdToDec((uint8_t)(block[RTC_REG_TIME + 0] & 0x7F));
    out->minute  = BcdToDec((uint8_t)(block[RTC_REG_TIME + 1] & 0x7F));
    out->hour    = BcdToDec((uint8_t)(block[RTC_REG_TIME + 2] & 0x3F));
    out->day     = BcdToDec((uint8_t)(block[RTC_REG_TIME + 3] & 0x3F));
    out->weekday = (int)(block[RTC_REG_TIME + 4] & 0x07);
    out->month   = BcdToDec((uint8_t)(block[RTC_REG_TIME + 5] & 0x1F));
    out->year    = 2000 + BcdToDec(block[RTC_REG_TIME + 6]);

    return ESP_OK;
}

esp_err_t Pcf85063Port::Rtc_Write(const rtc_time_t *in)
{
    uint8_t buf[7];

    if(in == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    buf[0] = DecToBcd((uint8_t)in->second) & 0x7F;   /* bit 7 also clears the OS flag */
    buf[1] = DecToBcd((uint8_t)in->minute);
    buf[2] = DecToBcd((uint8_t)in->hour);
    buf[3] = DecToBcd((uint8_t)in->day);
    buf[4] = (uint8_t)(in->weekday & 0x07);
    buf[5] = DecToBcd((uint8_t)in->month);
    buf[6] = DecToBcd((uint8_t)(in->year % 100));

    /* Write the time block in one shot and leave the control registers alone.
     * The old version set bit 5 of 0x00 as a STOP flag; on this die that bit is
     * not confirmed, so touching it is unnecessary risk. */
    if(i2cbus_.i2c_write_buff(I2c_DevRtc, RTC_REG_TIME, buf, sizeof(buf)) != 0)
    {
        ESP_LOGE(TAG, "time block write failed");
        return ESP_FAIL;
    }

    return ESP_OK;
}

