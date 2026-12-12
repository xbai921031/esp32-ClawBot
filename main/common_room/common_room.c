/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#include "common_room.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "esp_log.h"
#include "esp_timer.h"

#include "lcd.h"
#include "room_bg.h"
#include "user_config.h"

static const char *TAG = "common_room";

/* Set to 1 to shorten every stage for the state machine test, 0 for real. */
#define ROOM_FAST_TEST          (0)

static const int32_t FOCUS_MS       = ROOM_FAST_TEST ? 10000 : 1500000;
static const int32_t SHORT_BREAK_MS = ROOM_FAST_TEST ?  5000 :  300000;
static const int32_t LONG_BREAK_MS  = ROOM_FAST_TEST ?  8000 :  900000;

#define ROOM_ROUNDS_PER_LONG    (4)

/* Baselines matched to the plaque cut out of room_bg.c. */
#define ROOM_STATE_BASE         (118)
#define ROOM_CLOCK_BASE         (180)
#define ROOM_QUOTE_BASE         (220)
#define ROOM_TODAY_BASE         (277)
#define ROOM_COLON_W            (20)
#define ROOM_COLON_DOT          (4)

typedef enum
{
    ROOM_IDLE = 0,
    ROOM_FOCUS,
    ROOM_SHORT_BREAK,
    ROOM_LONG_BREAK,
} room_state_t;

typedef struct
{
    room_state_t state;
    bool running;
    int32_t remaining_ms;
    int64_t last_tick_us;
    int round_index;        /* Which focus round we are in, 1..4 */
    int today_count;        /* Focus rounds finished today */
    int last_drawn_sec;     /* Redraw only when the second changes */
    const char *quote;
} room_t;

static room_t s_room;

static const char *FOCUS_QUOTES[] = {
    "Logic is the foundation of wisdom; focus is its whetstone.",
    "Professor Flitwick: Mastery comes from repetition.",
    "The stars do not rush you, but your notes will.",
};

static const char *room_state_label(room_state_t state)
{
    switch(state)
    {
        case ROOM_FOCUS:
            return "FOCUS";

        case ROOM_SHORT_BREAK:
            return "SHORT BREAK";

        case ROOM_LONG_BREAK:
            return "LONG BREAK";

        case ROOM_IDLE:
        default:
            return "READY";
    }
}

static const char *room_pick_quote(int round_index)
{
    int count = (int)(sizeof(FOCUS_QUOTES) / sizeof(FOCUS_QUOTES[0]));

    return FOCUS_QUOTES[(round_index - 1) % count];
}

static void room_draw_clock(int32_t remaining_ms)
{
    char mm[12];
    char ss[12];
    int total_sec;
    int w_digit;
    int x;
    int colon_x;

    total_sec = (remaining_ms + 999) / 1000;

    if(total_sec < 0)
    {
        total_sec = 0;
    }

    if(total_sec > 99 * 60 + 59)
    {
        total_sec = 99 * 60 + 59;
    }

    snprintf(mm, sizeof(mm), "%02d", total_sec / 60);
    snprintf(ss, sizeof(ss), "%02d", total_sec % 60);

    lcd_set_font(LCD_FONT_DIGIT);

    /* Two digit cells plus the colon, centred as one fixed-width block, so a
       narrow glyph like '1' never shifts the whole line. */
    w_digit = lcd_text_width("00");
    x = (LCD_WIDTH - (2 * w_digit + ROOM_COLON_W)) / 2;

    lcd_text(x, ROOM_CLOCK_BASE, mm);

    colon_x = x + w_digit + (ROOM_COLON_W / 2) - 2;
    lcd_fill_box(colon_x, ROOM_CLOCK_BASE - 34, ROOM_COLON_DOT, ROOM_COLON_DOT);
    lcd_fill_box(colon_x, ROOM_CLOCK_BASE - 16, ROOM_COLON_DOT, ROOM_COLON_DOT);

    lcd_text(x + w_digit + ROOM_COLON_W, ROOM_CLOCK_BASE, ss);
}

void common_room_draw(void)
{
    char today[24];
    const char *hint;

    lcd_clear();
    lcd_bitmap(0, 0, room_bg_xbm, ROOM_BG_WIDTH, ROOM_BG_HEIGHT);

    lcd_set_font(LCD_FONT_TITLE);
    lcd_text_center(ROOM_STATE_BASE, room_state_label(s_room.state));

    room_draw_clock(s_room.remaining_ms);

    lcd_set_font(LCD_FONT_SMALL);

    if(s_room.state == ROOM_IDLE)
    {
        hint = "Press KEY to start";
    }
    else if(!s_room.running)
    {
        hint = "Paused";
    }
    else
    {
        hint = s_room.quote;
    }

    lcd_text_center(ROOM_QUOTE_BASE, hint);

    snprintf(today, sizeof(today), "Today: %d", s_room.today_count);
    lcd_text_center(ROOM_TODAY_BASE, today);

    lcd_flush();
}

static void room_switch_to(room_state_t state, int32_t duration_ms)
{
    s_room.state          = state;
    s_room.remaining_ms   = duration_ms;
    s_room.running        = true;
    s_room.last_tick_us   = esp_timer_get_time();
    s_room.last_drawn_sec = -1;

    ESP_LOGI(TAG, "enter %s, %d ms", room_state_label(state), (int)duration_ms);
}

static void room_advance(void)
{
    switch(s_room.state)
    {
        case ROOM_FOCUS:
            s_room.today_count++;

            if(s_room.round_index >= ROOM_ROUNDS_PER_LONG)
            {
                room_switch_to(ROOM_LONG_BREAK, LONG_BREAK_MS);
            }
            else
            {
                s_room.round_index++;
                room_switch_to(ROOM_SHORT_BREAK, SHORT_BREAK_MS);
            }

            break;

        case ROOM_SHORT_BREAK:
        case ROOM_LONG_BREAK:
            if(s_room.state == ROOM_LONG_BREAK)
            {
                s_room.round_index = 1;
            }

            room_switch_to(ROOM_FOCUS, FOCUS_MS);
            s_room.quote = room_pick_quote(s_room.round_index);
            break;

        case ROOM_IDLE:
        default:
            s_room.round_index = 1;
            room_switch_to(ROOM_FOCUS, FOCUS_MS);
            s_room.quote = room_pick_quote(s_room.round_index);
            break;
    }
}

bool common_room_tick(void)
{
    int64_t now_us = esp_timer_get_time();
    int64_t delta_ms;
    int sec;

    if(!s_room.running)
    {
        s_room.last_tick_us = now_us;
        return false;
    }

    delta_ms = (now_us - s_room.last_tick_us) / 1000;
    if(delta_ms <= 0)
    {
        return false;
    }

    /* Advance the reference point by the consumed time, so tick jitter
       never accumulates into drift. */
    s_room.last_tick_us += delta_ms * 1000;
    s_room.remaining_ms -= (int32_t)delta_ms;

    if(s_room.remaining_ms <= 0)
    {
        room_advance();
        s_room.last_drawn_sec = -1;
        return true;
    }

    sec = (s_room.remaining_ms + 999) / 1000;
    if(sec != s_room.last_drawn_sec)
    {
        s_room.last_drawn_sec = sec;
        return true;
    }

    return false;
}

void common_room_handle_key(key_event_t ev)
{
    switch(ev)
    {
        case KEY_EVENT_KEY_SHORT:
            if(s_room.state == ROOM_IDLE)
            {
                s_room.round_index = 1;
                s_room.quote = room_pick_quote(s_room.round_index);
                room_switch_to(ROOM_FOCUS, FOCUS_MS);
            }
            else
            {
                s_room.running = !s_room.running;
                s_room.last_tick_us = esp_timer_get_time();
                s_room.last_drawn_sec = -1;
                ESP_LOGI(TAG, "%s", s_room.running ? "resume" : "pause");
            }

            common_room_draw();
            break;

        case KEY_EVENT_KEY_LONG:
            s_room.state          = ROOM_IDLE;
            s_room.running        = false;
            s_room.remaining_ms   = FOCUS_MS;
            s_room.round_index    = 1;
            s_room.last_drawn_sec = -1;
            ESP_LOGI(TAG, "reset to READY");
            common_room_draw();
            break;

        case KEY_EVENT_BOOT_SHORT:
        case KEY_EVENT_BOOT_LONG:
        case KEY_EVENT_NONE:
        default:
            break;
    }
}

esp_err_t common_room_init(void)
{
    s_room.state          = ROOM_IDLE;
    s_room.running        = false;
    s_room.remaining_ms   = FOCUS_MS;
    s_room.last_tick_us   = esp_timer_get_time();
    s_room.round_index    = 1;
    s_room.today_count    = 0;
    s_room.last_drawn_sec = -1;
    s_room.quote          = room_pick_quote(s_room.round_index);

    ESP_LOGI(TAG, "ready, fast_test=%d", ROOM_FAST_TEST);

    return ESP_OK;
}

void common_room_enter(void)
{
    s_room.last_drawn_sec = -1;
    common_room_draw();
}
