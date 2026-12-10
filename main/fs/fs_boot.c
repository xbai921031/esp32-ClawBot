/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "fs_boot.h"

#include "esp_log.h"
#include "app_fs.h"
#include "claw_paths.h"

static const char *TAG = "fs_boot";

esp_err_t fs_boot(void)
{
    esp_err_t   ret;
    const char *data_root;
    const char *system_root;

    ret = app_fs_init();
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "FS mount failed: %s", esp_err_to_name(ret));
        return ret;
    }

    data_root   = app_fs_storage_base_path();
    system_root = app_fs_system_base_path();

    if(data_root == NULL || system_root == NULL)
    {
        ESP_LOGE(TAG, "FS base path is NULL");
        return ESP_FAIL;
    }

    ret = claw_paths_set(CLAW_PATH_DATA, data_root);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "set CLAW_PATH_DATA failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = claw_paths_set(CLAW_PATH_SYSTEM, system_root);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "set CLAW_PATH_SYSTEM failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "FS ready: data=%s system=%s", data_root, system_root);

    return ESP_OK;
}
