/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Max time to wait for an IP before carrying on. */
#define WIFI_CONNECT_TIMEOUT_MS (6000)

#define WIFI_AP_SSID            "ESP-ClawBot"
#define WIFI_AP_CHANNEL         (6)
#define WIFI_AP_MAX_CONN        (4)

/*
 * Credentials in NVS -> AP+STA, keeps the provisioning hotspot while online.
 * No credentials      -> AP only, waits for provisioning on 192.168.4.1.
 */
esp_err_t wifi_start(void);

/*
 * Blocks until STA has an IP. Returns ESP_OK right away in AP-only mode.
 * On timeout returns ESP_ERR_TIMEOUT; reconnect keeps running in background.
 */
esp_err_t wifi_wait_connected(uint32_t timeout_ms);

bool wifi_is_connected(void);

#ifdef __cplusplus
}
#endif
