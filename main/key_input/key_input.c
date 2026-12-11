/*
 *    Autor: xbai
 *    Date: 2026/12/11
 */

#include "key_input.h"

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "user_config.h"

static const char *TAG = "key_input";

/* A level must stay stable for this long before we accept it (50 ms window). */
#define KEY_DEBOUNCE_US         (50000)
/* Short press upper bound: release before 500 ms after press. */
#define KEY_SHORT_MAX_US        (500000)
/* Long press lower bound: release at or after 2000 ms after press. */
#define KEY_LONG_MIN_US         (2000000)
/* BOOT is a strapping pin; let the bootloader finish sampling it first. */
#define KEY_BOOT_SETTLE_MS      (300)
/* Enabled during bring-up. Set to 0 for release to keep the console quiet. */
#define KEY_INPUT_LOG_EVENTS    (1)

typedef struct
{
    gpio_num_t pin;
    int idle_level;         /* Level when released, from user_config.h */
    int active_level;       /* Level when pressed, from user_config.h */
    bool raw_pressed;       /* Last raw reading, mapped to "pressed" */
    bool stable_pressed;    /* Debounced state */
    bool edge_armed;        /* True between press edge and release edge */
    int64_t last_change_us; /* Timestamp of the last raw level change */
    int64_t press_start_us; /* Timestamp of the debounced press edge */
} key_ctx_t;

static key_ctx_t s_key;
static key_ctx_t s_boot;
static bool s_ready;

static bool key_read_pressed(const key_ctx_t *ctx)
{
    return gpio_get_level(ctx->pin) == ctx->active_level;
}

/*
 * Configure one pin as an input biased toward its idle level:
 * idle 0 gets a pull-down, idle 1 gets a pull-up.
 */
static esp_err_t key_gpio_config_one(gpio_num_t pin, int idle_level)
{
    gpio_config_t conf = {
        .pin_bit_mask = (1ULL << pin),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = (idle_level != 0) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = (idle_level == 0) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };

    esp_err_t err = gpio_config(&conf);
    if(err != ESP_OK)
    {
        ESP_LOGE(TAG, "gpio_config(%d) failed: %s", (int)pin, esp_err_to_name(err));
    }

    return err;
}

static void key_ctx_reset(key_ctx_t *ctx, gpio_num_t pin, int idle_level, int active_level)
{
    ctx->pin            = pin;
    ctx->idle_level     = idle_level;
    ctx->active_level   = active_level;
    ctx->raw_pressed    = key_read_pressed(ctx);
    ctx->stable_pressed = ctx->raw_pressed;
    ctx->edge_armed     = ctx->raw_pressed;
    ctx->last_change_us = esp_timer_get_time();
    ctx->press_start_us = 0;
}

/*
 * Single-key state machine. Returns KEY_EVENT_NONE when nothing happened.
 * A long press is reported on release, so it can never repeat.
 */
static key_event_t key_poll_one(key_ctx_t *ctx, key_event_t ev_short, key_event_t ev_long, int64_t now)
{
    bool raw = key_read_pressed(ctx);

    /* Raw level changed: restart the debounce timer. */
    if(raw != ctx->raw_pressed)
    {
        ctx->raw_pressed    = raw;
        ctx->last_change_us = now;
    }

    /* Only accept the transition once the level survived the window. */
    if(ctx->raw_pressed != ctx->stable_pressed && (now - ctx->last_change_us) >= KEY_DEBOUNCE_US)
    {
        ctx->stable_pressed = ctx->raw_pressed;

        if(ctx->stable_pressed)
        {
            /* Press edge: remember when it started. */
            ctx->press_start_us = now;
            ctx->edge_armed     = true;
            ESP_LOGD(TAG, "gpio %d down", (int)ctx->pin);
            return KEY_EVENT_NONE;
        }

        /* Release edge: measure how long the key was held. */
        if(!ctx->edge_armed)
        {
            /* Held at power-up, so there was never a press edge. Ignore it. */
            return KEY_EVENT_NONE;
        }

        ctx->edge_armed = false;

        int64_t dur_us = now - ctx->press_start_us;
        if(dur_us < 0)
        {
            dur_us = 0;
        }

        ESP_LOGD(TAG, "gpio %d up, held %d ms", (int)ctx->pin, (int)(dur_us / 1000));

        if(dur_us < KEY_SHORT_MAX_US)
        {
            return ev_short;
        }

        if(dur_us >= KEY_LONG_MIN_US)
        {
            return ev_long;
        }

        /* 500 ms to 2000 ms is the dead zone: intentionally no event. */
        return KEY_EVENT_NONE;
    }

    return KEY_EVENT_NONE;
}

/*
 * Report a configuration mistake instead of failing silently: if a pin does not
 * sit at its expected idle level, the idle/active values in user_config.h do not
 * match the board.
 */
static void key_check_idle_level(const char *name, const key_ctx_t *ctx)
{
    int level = gpio_get_level(ctx->pin);

    if(level != ctx->idle_level)
    {
        ESP_LOGW(TAG, "%s (gpio %d) idles at %d, but user_config.h expects %d",
                 name, (int)ctx->pin, level, ctx->idle_level);
    }
}

esp_err_t key_input_init(void)
{
    if(s_ready)
    {
        return ESP_OK;
    }

    esp_err_t err = key_gpio_config_one(KEY_PIN, KEY_BTN_DEACTIVE);
    if(err != ESP_OK)
    {
        return err;
    }

    err = key_gpio_config_one(BOOT_PIN, BOOT_BTN_DEACTIVE);
    if(err != ESP_OK)
    {
        return err;
    }

    /* Stay clear of the window where the strapping pin is sampled at boot. */
    vTaskDelay(pdMS_TO_TICKS(KEY_BOOT_SETTLE_MS));

    key_ctx_reset(&s_key, KEY_PIN, KEY_BTN_DEACTIVE, KEY_BTN_ACTIVE);
    key_ctx_reset(&s_boot, BOOT_PIN, BOOT_BTN_DEACTIVE, BOOT_BTN_ACTIVE);

    s_ready = true;

    ESP_LOGI(TAG, "ready: key=%d idle=%d active=%d level=%d | boot=%d idle=%d active=%d level=%d",
             (int)KEY_PIN, KEY_BTN_DEACTIVE, KEY_BTN_ACTIVE, gpio_get_level(KEY_PIN),
             (int)BOOT_PIN, BOOT_BTN_DEACTIVE, BOOT_BTN_ACTIVE, gpio_get_level(BOOT_PIN));

    key_check_idle_level("KEY", &s_key);
    key_check_idle_level("BOOT", &s_boot);

    return ESP_OK;
}

key_event_t key_poll(void)
{
    if(!s_ready)
    {
        return KEY_EVENT_NONE;
    }

    int64_t now = esp_timer_get_time();
    key_event_t ev;

    /* KEY takes priority: at most one event per call. */
    ev = key_poll_one(&s_key, KEY_EVENT_KEY_SHORT, KEY_EVENT_KEY_LONG, now);
    if(ev == KEY_EVENT_NONE)
    {
        ev = key_poll_one(&s_boot, KEY_EVENT_BOOT_SHORT, KEY_EVENT_BOOT_LONG, now);
    }

#if KEY_INPUT_LOG_EVENTS
    if(ev != KEY_EVENT_NONE)
    {
        const char *name = "UNKNOWN";

        switch(ev)
        {
            case KEY_EVENT_KEY_SHORT:  name = "KEY_SHORT";  break;
            case KEY_EVENT_KEY_LONG:   name = "KEY_LONG";   break;
            case KEY_EVENT_BOOT_SHORT: name = "BOOT_SHORT"; break;
            case KEY_EVENT_BOOT_LONG:  name = "BOOT_LONG";  break;
            default:                   name = "UNKNOWN";    break;
        }

        ESP_LOGI(TAG, "event: %s", name);
    }
#endif

    return ev;
}
