/*
 *    Autor: xbai
 *    Date: 2026/12/09
 */

#include "lcd.h"

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "u8g2.h"
#include "u8g2_st7305.h"
#include "user_config.h"

static const char *TAG = "lcd";
static u8g2_st7305_t s_lcd;
static bool s_ready;

static u8g2_t *lcd_u8g2(void)
{
    return u8g2_st7305_get_u8g2(&s_lcd);
}

static const uint8_t *lcd_font_data(lcd_font_t font)
{
    switch(font)
    {
        case LCD_FONT_BODY:
            return u8g2_font_8x13B_tf;
        case LCD_FONT_TITLE:
            return u8g2_font_10x20_tf;
        case LCD_FONT_DIGIT_M:
            return u8g2_font_logisoso42_tn;
        case LCD_FONT_DIGIT:
            return u8g2_font_logisoso50_tn;
        case LCD_FONT_SMALL:
        default:
            return u8g2_font_6x13_tf;
    }
}

esp_err_t lcd_init(void)
{
    if(s_ready)
    {
        return ESP_OK;
    }

    u8g2_st7305_config_t cfg = u8g2_st7305_default_config();
    cfg.mosi_io      = RLCD_MOSI_PIN;
    cfg.sclk_io      = RLCD_SCK_PIN;
    cfg.dc_io        = RLCD_DC_PIN;
    cfg.cs_io        = RLCD_CS_PIN;
    cfg.reset_io     = RLCD_RST_PIN;
    cfg.rotation     = U8G2_R1;
    cfg.prefer_psram = false;

    esp_err_t err = u8g2_st7305_init(&s_lcd, &cfg);
    if(err != ESP_OK)
    {
        ESP_LOGE(TAG, "init failed: %s", esp_err_to_name(err));
        return err;
    }

    lcd_clear();
    lcd_frame();
    lcd_set_font(LCD_FONT_BODY);
    lcd_text_center(150, "Wizarding Desk");
    lcd_flush();

    s_ready = true;
    ESP_LOGI(TAG, "ST7305 ready");

    return ESP_OK;
}

void lcd_clear(void)
{
    u8g2_t *u = lcd_u8g2();

    u8g2_ClearBuffer(u);
    u8g2_SetDrawColor(u, LCD_BG_COLOR);
    u8g2_DrawBox(u, 0, 0, LCD_WIDTH, LCD_HEIGHT);
    u8g2_SetDrawColor(u, LCD_INK_COLOR);
}

void lcd_frame(void)
{
    u8g2_DrawFrame(lcd_u8g2(), 4, 4, LCD_WIDTH - 8, LCD_HEIGHT - 8);
}

void lcd_set_font(lcd_font_t font)
{
    u8g2_SetFont(lcd_u8g2(), lcd_font_data(font));
}

void lcd_text(int x, int y, const char *text)
{
    u8g2_DrawStr(lcd_u8g2(), x, y, text);
}

void lcd_text_center(int y, const char *text)
{
    u8g2_t *u = lcd_u8g2();
    //int width = (int)u8g2_GetStrWidth(u, text);
    int width = lcd_text_width(text);

    u8g2_DrawStr(u, (LCD_WIDTH - width) / 2, y, text);
}

void lcd_flush(void)
{
    u8g2_SendBuffer(lcd_u8g2());
}

int lcd_text_width(const char *text)
{
    return (int)u8g2_GetStrWidth(lcd_u8g2(), text);
}

void lcd_fill_box(int x, int y, int w, int h)
{
    u8g2_DrawBox(lcd_u8g2(), x, y, w, h);
}

void lcd_bitmap(int x, int y, const uint8_t *xbm, int w, int h)
{
    int stride = (w + 7) / 8;
    int row;
    int col;
    int run;

    for(row = 0; row < h; row++)
    {
        const uint8_t *line = xbm + (row * stride);

        col = 0;

        while(col < w)
        {
            /* Skip cleared pixels. */
            while((col < w) && (((line[col >> 3] >> (col & 7)) & 1) == 0))
            {
                col++;
            }

            run = col;

            /* Merge the run of set pixels into one horizontal line. */
            while((col < w) && (((line[col >> 3] >> (col & 7)) & 1) != 0))
            {
                col++;
            }

            if(col > run)
            {
                u8g2_DrawHLine(lcd_u8g2(), x + run, y + row, col - run);
            }
        }
    }
}

void lcd_ring(int cx, int cy, int r)
{
    u8g2_DrawCircle(lcd_u8g2(), cx, cy, r, U8G2_DRAW_ALL);
}

void lcd_set_color(int color)
{
    u8g2_SetDrawColor(lcd_u8g2(), color);
}

