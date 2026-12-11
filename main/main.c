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

    if(xTaskCreate(key_probe_task, "key_probe", 2048, NULL, 2, NULL) != pdPASS)
    {
        ESP_LOGW(TAG, "Key probe task create failed");
    }

    ESP_LOGI(TAG, "ESP-Claw started");
}
