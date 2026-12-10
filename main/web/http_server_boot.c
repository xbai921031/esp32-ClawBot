/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "http_server_boot.h"

#include "esp_log.h"
#include "http_server.h"
#include "app_fs.h"
#include "http_server_adapter.h"

static const char *TAG = "web";

esp_err_t web_service_start(void)
{
    esp_err_t ret;

    http_server_config_t cfg =
    {
        .storage_base_path = app_fs_storage_base_path(),
        .services          = http_server_adapter_get_services(),
    };

    ret = http_server_init(&cfg);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "http_server_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Starting HTTP server...");

    ret = http_server_start();
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "http_server_start failed: %s", esp_err_to_name(ret));
    }

    return ret;
}
