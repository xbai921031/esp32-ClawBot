/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "sys_boot.h"

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"

static const char *TAG = "sys";

static esp_err_t nvs_boot(void)
{
    esp_err_t ret = nvs_flash_init();

    if(ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_LOGW(TAG, "NVS needs erase, reinitializing...");

        ret = nvs_flash_erase();
        if(ret != ESP_OK)
        {
            ESP_LOGE(TAG, "NVS erase failed: %s", esp_err_to_name(ret));
            return ret;
        }

        ret = nvs_flash_init();
    }

    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(ret));
    }

    return ret;
}

esp_err_t sys_boot(void)
{
    esp_err_t ret = nvs_boot();
    if(ret != ESP_OK)
    {
        return ret;
    }

    ret = esp_netif_init();
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "netif init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Already created returns INVALID_STATE, treat as ready. */
    ret = esp_event_loop_create_default();
    if(ret != ESP_OK && ret != ESP_ERR_INVALID_STATE)
    {
        ESP_LOGE(TAG, "event loop create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}
