/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#include "weather_tower.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

#include "lcd.h"
#include "rtc_types.h"
#include "sensor.h"
#include "weather_bg.h"

static const char *TAG = "weather_tower";

/* Geometry of the erased windows inside weather_bg.png. If the background image
 * is regenerated these must be measured again, otherwise live text lands on top
 * of the baked-in decoration. */
#define WT_CLOCK_X          (136)
#define WT_CLOCK_BASE       (106)
#define WT_DATE_X           (140)
#define WT_DATE_BASE        (134)
#define WT_TEMP_RIGHT       (360)
#define WT_TEMP_BASE        (106)
#define WT_HUM_RIGHT        (360)
#define WT_HUM_BASE         (134)
#define WT_PHRASE_BASE      (188)
#define WT_SKY_BASE         (210)
#define WT_TIP_BASE         (230)
#define WT_OBS_BASE         (283)

#define WT_BANNER_X         (24)
#define WT_BANNER_Y         (170)
#define WT_BANNER_W         (352)
#define WT_BANNER_H         (28)

/* logisoso50_tn only carries digit glyphs, so '.' and ':' are hand drawn. */
#define WT_DOT_W            (12)
#define WT_COLON_W          (16)
#define WT_DOT_SIZE         (5)
#define WT_RING_R           (2)
#define WT_RING_GAP         (3)

/* Sampling and alert policy. */
#define WT_POLL_US          (30LL * 1000 * 1000)
#define WT_COOLDOWN_US      (30LL * 60 * 1000 * 1000)
#define WT_ALERT_HOLD_US    (5LL * 1000 * 1000)
#define WT_TICK_US          (1000LL * 1000)
#define WT_TEMP_HIGH_C      (30.0f)
#define WT_HUM_LOW_PCT      (30.0f)

/* Own namespace: settings_store only stores strings, so the counter lives here. */
#define WT_NVS_NS           "wizarding_desk"
#define WT_NVS_COUNT        "obs_count"
#define WT_NVS_WEEK         "obs_week"

static float      s_temp;
static float      s_humi;
static bool       s_sample_ok;

static rtc_time_t s_time;
static bool       s_time_ok;

static int32_t    s_obs_count;
static int32_t    s_obs_week;

static int64_t    s_last_poll_us;
static int64_t    s_last_alert_us;
static int64_t    s_alert_until_us;
static int64_t    s_next_tick_us;
static bool       s_alert;
static int        s_alert_kind;

/* Weekday index 1..7, Monday first: 2026-12-12 is a Saturday and the RTC was
 * seeded with weekday = 6. */
static const char *const WT_WEEKDAYS[8] =
{
    "---", "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN",
};

static const char *const WT_MONTHS[13] =
{
    "---", "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
    "JUL", "AUG", "SEP", "OCT", "NOV", "DEC",
};

typedef struct
{
    float       t_min;
    const char *desc;
} wt_temp_map_t;

/* First entry whose t_min is <= the measured temperature wins. All strings use
 * ASCII '-' as separator: the u8g2 fonts have no U+00B7 middle dot. */
static const wt_temp_map_t WT_TEMP_MAP[] =
{
    { 28.0f, "Unusually warm - check ventilation" },
    { 20.0f, "Pleasant chill - good for observing" },
    { 12.0f, "Tower breeze - sort your notes" },
    { -99.0f, "Frost outside - stay by the fire" },
};

static const char *const WT_TIPS[] =
{
    "Data recorded - log it in the tower ledger",
    "Observation logged - humidity in range",
    "Reading complete - check the tower logbook",
    "Flitwick: well documented, five points to Ravenclaw",
    "Luna: the nargles are calm today, safe to observe",
};

static const char *const WT_ALERTS[2] =
{
    "HIGH TEMP - VENTILATE THE TOWER",
    "DRY AIR - HYDRATION CHARM ADVISED",
};

/* Simple week-of-year bucket. Good enough to reset the counter and it avoids
 * the ISO week edge cases around New Year. */
static int32_t wt_week_bucket(const rtc_time_t *t)
{
    static const int day_of_year_start[13] =
    {
        0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334,
    };
    int  doy;
    bool leap;

    if(t->month < 1 || t->month > 12)
    {
        return 0;
    }

    doy  = day_of_year_start[t->month] + t->day;
    leap = (((t->year % 4) == 0) && ((t->year % 100) != 0)) || ((t->year % 400) == 0);

    if(leap && (t->month > 2))
    {
        doy++;
    }

    return (int32_t)t->year * 100 + (doy - 1) / 7 + 1;
}

static void wt_counter_load(void)
{
    nvs_handle_t h;

    if(nvs_open(WT_NVS_NS, NVS_READONLY, &h) != ESP_OK)
    {
        return;
    }

    (void)nvs_get_i32(h, WT_NVS_COUNT, &s_obs_count);
    (void)nvs_get_i32(h, WT_NVS_WEEK, &s_obs_week);
    nvs_close(h);
}

static void wt_counter_store(void)
{
    nvs_handle_t h;

    if(nvs_open(WT_NVS_NS, NVS_READWRITE, &h) != ESP_OK)
    {
        ESP_LOGW(TAG, "nvs open failed");
        return;
    }

    (void)nvs_set_i32(h, WT_NVS_COUNT, s_obs_count);
    (void)nvs_set_i32(h, WT_NVS_WEEK, s_obs_week);
    (void)nvs_commit(h);
    nvs_close(h);
}

static void wt_refresh_time(void)
{
    int32_t week;

    s_time_ok = (sensor_read_rtc(&s_time) == ESP_OK);

    if(!s_time_ok)
    {
        return;
    }

    week = wt_week_bucket(&s_time);

    if(week != s_obs_week)
    {
        s_obs_week  = week;
        s_obs_count = 0;
        wt_counter_store();
        ESP_LOGI(TAG, "new week, counter reset");
    }
}

static void wt_sample(void)
{
    float t;
    float h;

    if(sensor_read(&t, &h) != ESP_OK)
    {
        return;
    }

    s_temp      = t;
    s_humi      = h;
    s_sample_ok = true;
}

static const char *wt_phrase(void)
{
    size_t i;

    if(!s_sample_ok)
    {
        return "Reading the instruments";
    }

    /* Humidity overrides temperature: fog and dry air change the whole mood. */
    if(s_humi >= 70.0f)
    {
        return "Heavy fog - telescope limited";
    }

    if(s_humi <= 35.0f)
    {
        return "Dry as parchment - hydrate";
    }

    for(i = 0; i < sizeof(WT_TEMP_MAP) / sizeof(WT_TEMP_MAP[0]); i++)
    {
        if(s_temp >= WT_TEMP_MAP[i].t_min)
        {
            return WT_TEMP_MAP[i].desc;
        }
    }

    return "Frost outside - stay by the fire";
}

static const char *wt_stargazing(void)
{
    if(s_time_ok && (s_time.hour >= 6) && (s_time.hour < 18))
    {
        return "Daylight - organize your notes";
    }

    if(s_humi >= 70.0f)
    {
        return "Heavy fog - telescope limited";
    }

    if(s_humi <= 35.0f)
    {
        return "Clear skies - Jupiter's moons visible";
    }

    return "Light cloud - try the Moon's edge";
}

static const char *wt_tip(void)
{
    size_t count = sizeof(WT_TIPS) / sizeof(WT_TIPS[0]);

    int32_t idx = s_obs_count % (int32_t)count;

    if(idx < 0)
    {
        idx = -idx;
    }

    return WT_TIPS[(size_t)idx];

}

static void wt_draw_temp(void)
{
    char num[16];
    int  t10;
    int  w_num;
    int  w_c;
    int  x;

    if(!s_sample_ok)
    {
        return;
    }

    /* Work in tenths so the decimal digit can be printed separately. */
    t10 = (int)((s_temp >= 0.0f) ? (s_temp * 10.0f + 0.5f) : (s_temp * 10.0f - 0.5f));

    if((t10 < 0) && (t10 > -10))
    {
        /* Keep the minus sign for values between -1 and 0. */
        snprintf(num, sizeof(num), "-0.%d", -t10);
    }
    else
    {
        snprintf(num, sizeof(num), "%d.%d", t10 / 10, (t10 % 10 < 0) ? -(t10 % 10) : (t10 % 10));
    }

    lcd_set_font(LCD_FONT_TITLE);
    w_num = lcd_text_width(num);
    w_c   = lcd_text_width("C");

    /* number + gap + degree ring + gap + 'C', right aligned to WT_TEMP_RIGHT */
    x = WT_TEMP_RIGHT - (w_num + WT_RING_GAP + (2 * WT_RING_R + 1) + 2 + w_c);

    lcd_text(x, WT_TEMP_BASE, num);
    x += w_num + WT_RING_GAP;

    lcd_ring(x + WT_RING_R, WT_TEMP_BASE - 11, WT_RING_R);
    x += (2 * WT_RING_R) + 1 + 2;

    lcd_text(x, WT_TEMP_BASE, "C");
}

static void wt_draw_hum(void)
{
    char buf[24];

    if(!s_sample_ok)
    {
        return;
    }

    snprintf(buf, sizeof(buf), "%d%% RH", (int)(s_humi + 0.5f));

    lcd_set_font(LCD_FONT_TITLE);
    lcd_text(WT_HUM_RIGHT - lcd_text_width(buf), WT_HUM_BASE, buf);
}

static void wt_draw_clock(void)
{
    char hh[16];
    char mm[16];
    int  w_hh;
    int  x;

    if(!s_time_ok)
    {
        return;
    }

    snprintf(hh, sizeof(hh), "%02d", s_time.hour);
    snprintf(mm, sizeof(mm), "%02d", s_time.minute);

    lcd_set_font(LCD_FONT_DIGIT_M);

    w_hh = lcd_text_width(hh);
    x    = WT_CLOCK_X;

    lcd_text(x, WT_CLOCK_BASE, hh);
    x += w_hh;

    lcd_fill_box(x + 5, WT_CLOCK_BASE - 24, WT_DOT_SIZE, WT_DOT_SIZE);
    lcd_fill_box(x + 5, WT_CLOCK_BASE - 8, WT_DOT_SIZE, WT_DOT_SIZE);

    lcd_text(x + WT_COLON_W, WT_CLOCK_BASE, mm);
}

static void wt_draw_date(void)
{
    char buf[32];
    int  wd;
    int  mon;

    if(!s_time_ok)
    {
        return;
    }

    wd  = ((s_time.weekday >= 1) && (s_time.weekday <= 7)) ? s_time.weekday : 0;
    mon = ((s_time.month >= 1) && (s_time.month <= 12)) ? s_time.month : 0;

    snprintf(buf, sizeof(buf), "%s %02d %s", WT_WEEKDAYS[wd], s_time.day, WT_MONTHS[mon]);

    lcd_set_font(LCD_FONT_TITLE);
    lcd_text(WT_DATE_X, WT_DATE_BASE, buf);
}

void weather_tower_draw(bool alert)
{
    char buf[64];
    int  week_no;

    lcd_clear();
    lcd_bitmap(0, 0, weather_bg_xbm, WEATHER_BG_WIDTH, WEATHER_BG_HEIGHT);

    wt_draw_temp();
    wt_draw_hum();
    wt_draw_clock();
    wt_draw_date();

    lcd_set_font(LCD_FONT_TITLE);

    if(alert)
    {
        /* Solid banner over the phrase window, white text inside. */
        lcd_set_color(LCD_INK_COLOR);
        lcd_fill_box(WT_BANNER_X, WT_BANNER_Y, WT_BANNER_W, WT_BANNER_H);
        lcd_set_color(LCD_BG_COLOR);
        lcd_text_center(WT_PHRASE_BASE, WT_ALERTS[s_alert_kind]);
        lcd_set_color(LCD_INK_COLOR);
    }
    else
    {
        lcd_text_center(WT_PHRASE_BASE, wt_phrase());
    }

    lcd_set_font(LCD_FONT_BODY);
    lcd_text_center(WT_SKY_BASE, wt_stargazing());

    lcd_set_font(LCD_FONT_SMALL);
    lcd_text_center(WT_TIP_BASE, wt_tip());

    week_no = (int)(s_obs_week % 100);
    snprintf(buf, sizeof(buf), "OBSERVATIONS - WK%02d - %02d", week_no, (int)s_obs_count);

    lcd_set_font(LCD_FONT_TITLE);
    lcd_text_center(WT_OBS_BASE, buf);

    lcd_flush();
}

void weather_tower_enter(void)
{
    wt_sample();
    wt_refresh_time();

    s_obs_count++;
    wt_counter_store();

    ESP_LOGI(TAG, "query %.1f C %.1f %% count %d", s_temp, s_humi, (int)s_obs_count);

    weather_tower_draw(false);
}

bool weather_tower_poll(void)
{
    int64_t now = esp_timer_get_time();
    bool    too_warm;
    bool    too_dry;

    /* Retire an expired banner first, the caller redraws on true. */
    if(s_alert && (now >= s_alert_until_us))
    {
        s_alert = false;
        return true;
    }

    if((now - s_last_poll_us) < WT_POLL_US)
    {
        return false;
    }

    s_last_poll_us = now;
    wt_sample();

    if(!s_sample_ok)
    {
        return false;
    }

    too_warm = (s_temp > WT_TEMP_HIGH_C);
    too_dry  = (s_humi < WT_HUM_LOW_PCT);

    if(!too_warm && !too_dry)
    {
        return false;
    }

    if((now - s_last_alert_us) < WT_COOLDOWN_US)
    {
        return false;
    }

    s_last_alert_us  = now;
    s_alert_until_us = now + WT_ALERT_HOLD_US;
    s_alert          = true;
    s_alert_kind     = too_warm ? 0 : 1;

    ESP_LOGW(TAG, "alert %s: %.1f C %.1f %%", too_warm ? "warm" : "dry", s_temp, s_humi);

    return true;
}

void weather_tower_tick(void)
{
    int64_t now = esp_timer_get_time();

    if(now < s_next_tick_us)
    {
        return;
    }

    s_next_tick_us = now + WT_TICK_US;

    if(sensor_read_rtc(&s_time) == ESP_OK)
    {
        s_time_ok = true;
    }

    weather_tower_draw(weather_tower_alert_active());
}

bool weather_tower_alert_active(void)
{
    return s_alert;
}

esp_err_t weather_tower_init(void)
{
    s_temp           = 0.0f;
    s_humi           = 0.0f;
    s_sample_ok      = false;
    s_time_ok        = false;
    s_obs_count      = 0;
    s_obs_week       = 0;
    s_alert          = false;
    s_alert_kind     = 0;
    s_last_poll_us   = esp_timer_get_time();
    s_last_alert_us  = -WT_COOLDOWN_US;
    s_alert_until_us = 0;
    s_next_tick_us   = 0;

    wt_counter_load();
    wt_refresh_time();
    wt_sample();

    ESP_LOGI(TAG, "ready, week %d count %d", (int)(s_obs_week % 100), (int)s_obs_count);

    return ESP_OK;
}