/*
 *    Autor: xbai
 *    Date: 2026/12/09
 */

#include "lcd.h"
#include "user_config.h"
#include <stdbool.h>
#include "esp_log.h"
#include "u8g2.h"
#include "u8g2_st7305.h"

static const char *TAG = "lcd";
static u8g2_st7305_t s_lcd;
static bool s_ready;

esp_err_t lcd_init(void)
{
    if(s_ready)
    {
        return ESP_OK;
    }

    u8g2_st7305_config_t cfg = u8g2_st7305_default_config();
    cfg.mosi_io  = RLCD_MOSI_PIN;
    cfg.sclk_io  = RLCD_SCK_PIN;
    cfg.dc_io    = RLCD_DC_PIN;
    cfg.cs_io    = RLCD_CS_PIN;
    cfg.reset_io = RLCD_RST_PIN;
    cfg.rotation = U8G2_R1;
    cfg.prefer_psram = false;

    esp_err_t err = u8g2_st7305_init(&s_lcd, &cfg);
    if(err != ESP_OK)
    {
        ESP_LOGE(TAG, "init failed: %s", esp_err_to_name(err));
        return err;
    }

    u8g2_t *u = u8g2_st7305_get_u8g2(&s_lcd);

    u8g2_ClearBuffer(u);
    u8g2_SetDrawColor(u, 1);

    u8g2_SetFont(u, u8g2_font_6x13_tf);
    u8g2_DrawStr(u, 16, 26, "ClawBot / ST7305 OK");
    u8g2_DrawFrame(u, 8, 8, 384, 284);

    u8g2_SetFont(u, u8g2_font_logisoso50_tn);
    u8g2_DrawStr(u, 70, 190, "Hello");

    u8g2_SendBuffer(u);

    s_ready = true;
    ESP_LOGI(TAG, "ST7305 ready");
    return ESP_OK;
}
