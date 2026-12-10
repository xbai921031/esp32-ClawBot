/*
 *    Autor: xbai
 *    Date: 2026/12/10
 */

#include "agent_boot.h"

#include <string.h>

#include "esp_log.h"
#include "app_config.h"
#include "app_claw.h"

static const char *TAG = "agent_boot";

static app_claw_config_t s_claw_config;

static void load_config_from_nvs(app_claw_config_t *config)
{
    app_config_t app_cfg = {0};

    if(app_config_load(&app_cfg) != ESP_OK)
    {
        ESP_LOGW(TAG, "no saved app config, using builtin defaults");
        return;
    }

    app_config_to_claw(&app_cfg, config);
}

static void apply_builtin_defaults(app_claw_config_t *config)
{
    if(config->llm_base_url[0] == '\0')
    {
        strlcpy(config->llm_backend_type, "openai", sizeof(config->llm_backend_type));
        strlcpy(config->llm_base_url, "https://api.openai.com/v1", sizeof(config->llm_base_url));
        strlcpy(config->llm_model, "gpt-4o-mini", sizeof(config->llm_model));
    }

    strlcpy(config->enabled_cap_groups, "cap_im_wechat", sizeof(config->enabled_cap_groups));
}

/* Called by the agent when config changes. */
static esp_err_t save_claw_config(const app_claw_config_t *config, void *user_ctx)
{
    app_config_t app_cfg;

    (void)user_ctx;

    app_config_load_defaults(&app_cfg);
    app_config_to_claw(&app_cfg, (app_claw_config_t *)config);

    return app_config_save(&app_cfg);
}

esp_err_t agent_boot_start(void)
{
    esp_err_t ret;

    memset(&s_claw_config, 0, sizeof(s_claw_config));

    load_config_from_nvs(&s_claw_config);
    apply_builtin_defaults(&s_claw_config);

    ret = app_claw_set_save_config_callback(save_claw_config, NULL);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "set save-config callback failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Starting agent...");

    ret = app_claw_start(&s_claw_config);
    if(ret != ESP_OK)
    {
        ESP_LOGE(TAG, "agent start failed: %s", esp_err_to_name(ret));
    }

    return ret;
}
