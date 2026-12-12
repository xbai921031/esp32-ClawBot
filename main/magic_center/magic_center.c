/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#include "magic_center.h"

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "common_room.h"
#include "key_input.h"
#include "lcd.h"
#include "weather_tower.h"

static const char *TAG = "magic_center";

#define MAGIC_CENTER_TICK_MS    (20)

typedef enum
{
    SCREEN_WEATHER = 0,
    SCREEN_COMMON_ROOM,
    SCREEN_CHAT,
    SCREEN_COUNT,
} screen_t;

static screen_t s_screen = SCREEN_WEATHER;
static bool s_ready;

static void magic_center_show(screen_t screen)
{
    s_screen = screen;

    switch(screen)
    {
        case SCREEN_WEATHER:
            weather_tower_enter();
            break;

        case SCREEN_COMMON_ROOM:
            common_room_enter();
            break;

        case SCREEN_CHAT:
        default:
            /* Lounge chat placeholder, replace when that screen exists. */
            lcd_clear();
            lcd_frame();
            lcd_set_font(LCD_FONT_TITLE);
            lcd_text_center(150, "LOUNGE CHAT");
            lcd_set_font(LCD_FONT_SMALL);
            lcd_text_center(200, "Under construction");
            lcd_flush();
            break;
    }
}

static void magic_center_task(void *arg)
{
    bool room_redraw;

    (void)arg;

    weather_tower_draw(false);

    while(1)
    {
        key_event_t ev = key_poll();

        if(ev == KEY_EVENT_BOOT_SHORT)
        {
            magic_center_show((screen_t)(((int)s_screen + 1) % (int)SCREEN_COUNT));
        }
        else if((ev != KEY_EVENT_NONE) && (s_screen == SCREEN_COMMON_ROOM))
        {
            common_room_handle_key(ev);
        }

        /* Keep sampling in the background so the tower is fresh when shown. */
        if(weather_tower_poll() && (s_screen == SCREEN_WEATHER))
        {
            weather_tower_draw(weather_tower_alert_active());
        }

        /* The session keeps counting on every screen, only the redraw is gated. */
        room_redraw = common_room_tick();

        if(s_screen == SCREEN_WEATHER)
        {
            weather_tower_tick();
        }
        else if((s_screen == SCREEN_COMMON_ROOM) && room_redraw)
        {
            common_room_draw();
        }

        vTaskDelay(pdMS_TO_TICKS(MAGIC_CENTER_TICK_MS));
    }
}

esp_err_t magic_center_init(void)
{
    if(s_ready)
    {
        return ESP_OK;
    }

    if(weather_tower_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "weather tower init failed");
    }

    if(common_room_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "common room init failed");
    }

    if(xTaskCreate(magic_center_task, "magic_center", 4096, NULL, 3, NULL) != pdPASS)
    {
        ESP_LOGE(TAG, "task create failed");
        return ESP_FAIL;
    }

    s_ready = true;
    ESP_LOGI(TAG, "ready");

    return ESP_OK;
}
