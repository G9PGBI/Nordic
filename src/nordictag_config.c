#include "nordictag_config.h"

#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(smarttag_cfg, LOG_LEVEL_INF);

static smarttag_config_t s_cfg;
static bool s_cfg_loaded = false;

static int settings_handler(const char *key, size_t len,
                            settings_read_cb read_cb, void *cb_arg)
{
    if (strcmp(key, "prov") == 0) {
        uint8_t v;
        if (read_cb(cb_arg, &v, sizeof(v)) >= 0) {
            s_cfg.is_provisioned = (v != 0);
            s_cfg_loaded = true;
        }
        return 0;
    }

    if (strcmp(key, "name") == 0) {
        read_cb(cb_arg, s_cfg.device_name, sizeof(s_cfg.device_name));
        return 0;
    }

    if (strcmp(key, "tenant") == 0) {
        read_cb(cb_arg, s_cfg.tenant_id, sizeof(s_cfg.tenant_id));
        return 0;
    }

    if (strcmp(key, "power") == 0) {
        uint8_t v;
        if (read_cb(cb_arg, &v, sizeof(v)) >= 0) {
            s_cfg.power_profile = v;
            s_cfg_loaded = true;
        }
        return 0;
    }

    return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(smarttag, "smarttag", NULL,
                               settings_handler, NULL, NULL);

void smarttag_config_init(void)
{
    memset(&s_cfg, 0, sizeof(s_cfg));
    s_cfg_loaded = false;

    int err = settings_subsys_init();
    if (err) {
        LOG_ERR("settings_subsys_init failed (%d)", err);
        return;
    }

    err = settings_load();
    if (err) {
        LOG_ERR("settings_load failed (%d)", err);
    }

    LOG_INF("Config loaded: prov=%d name=%s tenant=%s power=%u",
            s_cfg.is_provisioned,
            s_cfg.device_name,
            s_cfg.tenant_id,
            s_cfg.power_profile);
}

bool smarttag_config_load(smarttag_config_t *out)
{
    if (!out) return false;
    memcpy(out, &s_cfg, sizeof(*out));
    return s_cfg_loaded;
}

bool smarttag_config_save(const smarttag_config_t *cfg)
{
    if (!cfg) return false;

    memcpy(&s_cfg, cfg, sizeof(s_cfg));

    int err;

    uint8_t prov = cfg->is_provisioned ? 1 : 0;
    err = settings_save_one("smarttag/prov",
                            &prov,
                            sizeof(prov));
    if (err) return false;

    err = settings_save_one("smarttag/name",
                            cfg->device_name,
                            strlen(cfg->device_name) + 1);
    if (err) return false;

    err = settings_save_one("smarttag/tenant",
                            cfg->tenant_id,
                            strlen(cfg->tenant_id) + 1);
    if (err) return false;

    err = settings_save_one("smarttag/power",
                            &cfg->power_profile,
                            sizeof(uint8_t));
    if (err) return false;

    LOG_INF("Saved config: prov=%d name=%s tenant=%s power=%u",
            cfg->is_provisioned,
            cfg->device_name,
            cfg->tenant_id,
            cfg->power_profile);

    return true;
}

bool smarttag_config_clear(void)
{
    int err = settings_delete("smarttag");
    return (err == 0);
}
