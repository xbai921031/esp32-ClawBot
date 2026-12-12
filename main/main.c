/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "esp_log.h"
#include "esp_err.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "app_config.h"

#include "sys_boot.h"
#include "fs_boot.h"
#include "wifi.h"
#include "http_server_boot.h"
#include "agent_boot.h"
#include "lcd.h"
#include "sensor.h"
#include "key_input.h"
#include "magic_center.h"
#include "rtc_types.h"

static const char *TAG = "app";

/*
 * Temporary bring-up task: polls the keys so we can verify the driver while
 * the ClawBot path keeps running. Delete this once magic_center takes over.
 * Priority 2 keeps it well below the WiFi and agent tasks.
 */
static void key_probe_task(void *arg)
{
    (void)arg;

    while(1)
    {
        /* key_input.c logs the event name itself while KEY_INPUT_LOG_EVENTS is 1. */
        (void)key_poll();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "ESP-Claw Starting...");

    ESP_ERROR_CHECK(sys_boot());
    app_config_init();

    if(lcd_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "LCD init failed, continuing");
    }

    if(sensor_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "Sensor init failed, continuing");
    }

    rtc_time_t now = { 0 };
    bool       valid;

    valid = (sensor_read_rtc(&now) == ESP_OK) &&
            (now.year >= 2024) && (now.month >= 1) && (now.month <= 12) &&
            (now.day >= 1) && (now.day <= 31) &&
            (now.hour <= 23) && (now.minute <= 59) && (now.second <= 59);

    if(!valid)
    {
        rtc_time_t set = { 2026, 12, 12, 17, 0, 0, 6 };

        ESP_LOGW(TAG, "RTC invalid, seeding default time");
        (void)sensor_write_rtc(&set);
    }
    else
    {
        ESP_LOGI(TAG, "RTC kept: %04d-%02d-%02d %02d:%02d:%02d",
                    now.year, now.month, now.day, now.hour, now.minute, now.second);
    }

    if(key_input_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "Key input init failed, continuing");
    }

    if(fs_boot() != ESP_OK)
    {
        ESP_LOGW(TAG, "Filesystem init failed, continuing");
    }

    ESP_ERROR_CHECK(wifi_start());

    if(wifi_wait_connected(WIFI_CONNECT_TIMEOUT_MS) != ESP_OK)
    {
        ESP_LOGW(TAG, "WiFi not connected, continuing");
    }

    if(web_service_start() != ESP_OK)
    {
        ESP_LOGW(TAG, "HTTP server start failed, continuing");
    }

    if(agent_boot_start() != ESP_OK)
    {
        ESP_LOGW(TAG, "Agent start failed, continuing");
    }

    // if(xTaskCreate(key_probe_task, "key_probe", 2048, NULL, 2, NULL) != pdPASS)
    // {
    //     ESP_LOGW(TAG, "Key probe task create failed");
    // }

    if(magic_center_init() != ESP_OK)
    {
        ESP_LOGW(TAG, "Magic center start failed, continuing");
    }


    ESP_LOGI(TAG, "ESP-Claw started");
}
