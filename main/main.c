/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "esp_log.h"
#include "esp_err.h"

#include "app_config.h"

#include "sys_boot.h"
#include "fs_boot.h"
#include "wifi.h"
#include "http_server_boot.h"
#include "agent_boot.h"
#include "lcd.h"
#include "sensor.h"

static const char *TAG = "app";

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

    ESP_LOGI(TAG, "ESP-Claw started");
}
