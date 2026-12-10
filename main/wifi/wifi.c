/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "wifi.h"

#include <string.h>

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi";

#define WIFI_CONNECTED_BIT BIT0

static EventGroupHandle_t s_events;
static bool               s_sta_enabled;

static void load_saved_credentials(char *ssid, size_t ssid_size, char *pass, size_t pass_size)
{
    nvs_handle_t handle;
    size_t       len;

    ssid[0] = '\0';
    pass[0] = '\0';

    if(nvs_open("app", NVS_READONLY, &handle) != ESP_OK)
    {
        return;
    }

    len = ssid_size;
    nvs_get_str(handle, "wifi_ssid", ssid, &len);

    len = pass_size;
    nvs_get_str(handle, "wifi_password", pass, &len);

    nvs_close(handle);
}

static void apply_ap_config(uint8_t channel)
{
    wifi_config_t ap_cfg = {0};

    strlcpy((char *)ap_cfg.ap.ssid, WIFI_AP_SSID, sizeof(ap_cfg.ap.ssid));
    ap_cfg.ap.ssid_len       = strlen(WIFI_AP_SSID);
    ap_cfg.ap.channel        = channel;
    ap_cfg.ap.max_connection = WIFI_AP_MAX_CONN;
    ap_cfg.ap.authmode       = WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
}

static void on_got_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    char ip[16] = {0};

    esp_ip4addr_ntoa(&((ip_event_got_ip_t *)data)->ip_info.ip, ip, sizeof(ip));
    ESP_LOGI(TAG, "STA connected, IP: %s", ip);
    ESP_LOGI(TAG, "Web UI: http://%s", ip);

    if(s_events)
    {
        xEventGroupSetBits(s_events, WIFI_CONNECTED_BIT);
    }

    (void)arg;
    (void)base;
    (void)id;
}

static void on_disconnected(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    wifi_event_sta_disconnected_t *evt = (wifi_event_sta_disconnected_t *)data;

    ESP_LOGW(TAG, "STA disconnected, reason=%d, retrying...", evt ? evt->reason : -1);

    if(s_events)
    {
        xEventGroupClearBits(s_events, WIFI_CONNECTED_BIT);
    }

    esp_wifi_connect();

    (void)arg;
    (void)base;
    (void)id;
}

esp_err_t wifi_start(void)
{
    char ssid[64] = {0};
    char pass[128] = {0};

    if(s_events == NULL)
    {
        s_events = xEventGroupCreate();
        if(s_events == NULL)
        {
            ESP_LOGE(TAG, "event group alloc failed");
            return ESP_ERR_NO_MEM;
        }
    }

    load_saved_credentials(ssid, sizeof(ssid), pass, sizeof(pass));

    esp_netif_create_default_wifi_sta();
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &on_got_ip, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &on_disconnected, NULL));

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));

    if(ssid[0] != '\0')
    {
        wifi_config_t sta_cfg = {0};

        strlcpy((char *)sta_cfg.sta.ssid, ssid, sizeof(sta_cfg.sta.ssid));
        strlcpy((char *)sta_cfg.sta.password, pass, sizeof(sta_cfg.sta.password));
        sta_cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

        esp_netif_create_default_wifi_ap();
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
        apply_ap_config(0); /* channel 0 = follow STA */
        ESP_ERROR_CHECK(esp_wifi_start());

        s_sta_enabled = true;
        esp_wifi_connect();
        ESP_LOGI(TAG, "Connecting to \"%s\" (AP+STA mode)...", ssid);
    }
    else
    {
        esp_netif_create_default_wifi_ap();
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        apply_ap_config(WIFI_AP_CHANNEL);
        ESP_ERROR_CHECK(esp_wifi_start());
        ESP_LOGI(TAG, "No credentials, SoftAP \"%s\" at http://192.168.4.1", WIFI_AP_SSID);
    }

    return ESP_OK;
}

esp_err_t wifi_wait_connected(uint32_t timeout_ms)
{
    EventBits_t bits;

    if(!s_sta_enabled)
    {
        return ESP_OK; /* AP-only, nothing to wait for */
    }

    bits = xEventGroupWaitBits(s_events,
                               WIFI_CONNECTED_BIT,
                               pdFALSE,
                               pdTRUE,
                               pdMS_TO_TICKS(timeout_ms));

    if((bits & WIFI_CONNECTED_BIT) == 0)
    {
        ESP_LOGW(TAG, "STA not connected within %u ms, continuing", (unsigned)timeout_ms);
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

bool wifi_is_connected(void)
{
    if(s_events == NULL)
    {
        return false;
    }

    return (xEventGroupGetBits(s_events) & WIFI_CONNECTED_BIT) != 0;
}
