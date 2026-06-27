#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/logging/log.h>

#include "nordictag_ble.h"
#include "nordictag_config.h"

LOG_MODULE_REGISTER(smarttag_ble, LOG_LEVEL_INF);

#define BT_UUID_ST_SERVICE BT_UUID_DECLARE_128(0x3a,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_UID     BT_UUID_DECLARE_128(0x3b,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_BATT    BT_UUID_DECLARE_128(0x3c,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_BSTAT   BT_UUID_DECLARE_128(0x3d,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_PROV    BT_UUID_DECLARE_128(0x3e,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_PSTAT   BT_UUID_DECLARE_128(0x3f,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)
#define BT_UUID_ST_DIAG    BT_UUID_DECLARE_128(0x40,0x19,0x7b,0x61,0x90,0x1f,0x4e,0x2b,0xa1,0x44,0x9b,0x07,0x2e,0x11,0x4c,0x9f)

static char s_uid_str[32];
static uint8_t s_batt_percent = 0;
static uint8_t s_batt_status = 0;

static bool s_is_provisioned = false;
static char s_provision_status[64] = "UNPROVISIONED";
static char s_device_name[64] = "";
static char s_tenant_id[32] = "";
static uint8_t s_power_profile = 0;

static uint8_t s_mfg_data[32];
static uint8_t s_mfg_len = 0;

static void update_adv_payload(void)
{
    size_t serial_len = strlen(s_uid_str);
    if (serial_len > 24) serial_len = 24;

    s_mfg_data[0] = 0xFF;
    s_mfg_data[1] = 0xFF;
    s_mfg_data[2] = 0x01;

    memcpy(&s_mfg_data[3], s_uid_str, serial_len);
    s_mfg_data[3 + serial_len] = 0;
    s_mfg_data[4 + serial_len] = s_batt_percent;
    s_mfg_data[5 + serial_len] = s_batt_status;

    s_mfg_len = 6 + serial_len;
}

static void start_advertising(void)
{
    const struct bt_data ad[] = {
        BT_DATA(BT_DATA_FLAGS, (uint8_t[]){ BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR }, 1),
        BT_DATA(BT_DATA_MANUFACTURER_DATA, s_mfg_data, s_mfg_len),
    };

    int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), NULL, 0);
    if (err) {
        LOG_ERR("Advertising start failed (%d)", err);
    } else {
        LOG_INF("Advertising started uid=%s batt=%u status=%u",
                s_uid_str, s_batt_percent, s_batt_status);
    }
}

static void connected_cb(struct bt_conn *conn, uint8_t err)
{
    ARG_UNUSED(conn);
    if (err) {
        LOG_ERR("Connection failed (err %u)", err);
    } else {
        LOG_INF("Connected");
    }
}

static void disconnected_cb(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);
    LOG_INF("Disconnected (reason %u)", reason);
    start_advertising();
}

static int parse_kv_field(const char *src, const char *key, char *out, int out_len)
{
    const char *p = strstr(src, key);
    if (!p) return 0;
    p += strlen(key);

    const char *end = strchr(p, ';');
    if (!end) end = p + strlen(p);

    int len = (int)(end - p);
    if (len <= 0 || len >= out_len) return 0;

    memcpy(out, p, len);
    out[len] = '\0';
    return 1;
}

static int handle_provision_write(const uint8_t *data, uint16_t len)
{
    if (!data || len == 0) {
        snprintf(s_provision_status, sizeof(s_provision_status), "FAIL:EMPTY");
        return -EINVAL;
    }

    char buf[160];
    int copy_len = len < (int)(sizeof(buf) - 1) ? len : (int)(sizeof(buf) - 1);
    memcpy(buf, data, copy_len);
    buf[copy_len] = '\0';

    char name[64] = {0};
    char tenant[32] = {0};
    char power[16] = {0};

    int ok_name = parse_kv_field(buf, "name=", name, sizeof(name));
    int ok_tenant = parse_kv_field(buf, "tenant_id=", tenant, sizeof(tenant));
    int ok_power = parse_kv_field(buf, "power=", power, sizeof(power));

    if (!ok_name || !ok_tenant || !ok_power) {
        snprintf(s_provision_status, sizeof(s_provision_status), "FAIL:BAD_PAYLOAD");
        return -EIO;
    }

    snprintf(s_device_name, sizeof(s_device_name), "%s", name);
    snprintf(s_tenant_id, sizeof(s_tenant_id), "%s", tenant);
    s_power_profile = (uint8_t)atoi(power);
    s_is_provisioned = true;

    snprintf(s_provision_status, sizeof(s_provision_status), "OK");

    smarttag_config_t cfg = {
        .is_provisioned = s_is_provisioned,
        .power_profile = s_power_profile
    };
    snprintf(cfg.device_name, sizeof(cfg.device_name), "%s", s_device_name);
    snprintf(cfg.tenant_id, sizeof(cfg.tenant_id), "%s", s_tenant_id);

    if (!smarttag_config_save(&cfg)) {
        snprintf(s_provision_status, sizeof(s_provision_status), "FAIL:SAVE");
        return -EIO;
    }

    LOG_INF("Provision saved: provisioned=%d name=%s tenant_id=%s power=%u",
            s_is_provisioned, s_device_name, s_tenant_id, s_power_profile);

    return 0;
}

static ssize_t write_prov(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          const void *buf, uint16_t len, uint16_t offset,
                          uint8_t flags)
{
    int rc = handle_provision_write(buf, len);

    if (rc == 0) {
        snprintf(s_provision_status, sizeof(s_provision_status), "OK");
        s_is_provisioned = true;
    } else {
        snprintf(s_provision_status, sizeof(s_provision_status), "FAIL");
    }

    return rc == 0 ? len : BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
}

static ssize_t read_uid(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                        void *buf, uint16_t len, uint16_t offset)
{
    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             s_uid_str, strlen(s_uid_str));
}

static ssize_t read_batt(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                         void *buf, uint16_t len, uint16_t offset)
{
    char tmp[8];
    int n = snprintk(tmp, sizeof(tmp), "%u", s_batt_percent);
    return bt_gatt_attr_read(conn, attr, buf, len, offset, tmp, n);
}

static ssize_t read_bstat(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          void *buf, uint16_t len, uint16_t offset)
{
    const char *s = "ready";
    if (s_batt_status == 1) s = "charging";
    if (s_batt_status == 2) s = "low";

    return bt_gatt_attr_read(conn, attr, buf, len, offset, s, strlen(s));
}

static ssize_t read_pstat(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          void *buf, uint16_t len, uint16_t offset)
{
    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             s_provision_status, strlen(s_provision_status));
}

static ssize_t read_diag(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                        void *buf, uint16_t len, uint16_t offset)
{
    char diag[128];
    uint64_t uptime_s = k_uptime_get() / 1000ULL;
    size_t heap_bytes = 0; /* Zephyr doesn't expose a portable free-heap API */

    int n = snprintk(diag, sizeof(diag), "{\"uptime_s\":%llu,\"heap_bytes\":%u}",
                     (unsigned long long)uptime_s, (unsigned)heap_bytes);

    return bt_gatt_attr_read(conn, attr, buf, len, offset, diag, n);
}

BT_GATT_SERVICE_DEFINE(smarttag_svc,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_ST_SERVICE),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_UID,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_uid, NULL, NULL),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_BATT,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_batt, NULL, NULL),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_BSTAT,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_bstat, NULL, NULL),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_PROV,
                           BT_GATT_CHRC_WRITE,
                           BT_GATT_PERM_WRITE,
                           NULL, write_prov, NULL),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_PSTAT,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_pstat, NULL, NULL),

    BT_GATT_CHARACTERISTIC(BT_UUID_ST_DIAG,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_diag, NULL, NULL)
);

void smarttag_ble_init(void)
{
    int err = bt_enable(NULL);
    if (err) {
        LOG_ERR("Bluetooth enable failed: %d", err);
        return;
    }

    /* derive UID string from local address */
    bt_addr_le_t addrs[1];
    size_t count = 1;
    bt_id_get(addrs, &count);

    snprintf(s_uid_str, sizeof(s_uid_str),
             "ST26S-%02X%02X%02X",
             addrs[0].a.val[3], addrs[0].a.val[4], addrs[0].a.val[5]);

    smarttag_config_init();
    /* load any saved provisioning */
    smarttag_config_t cfg;
    if (smarttag_config_load(&cfg)) {
        s_is_provisioned = cfg.is_provisioned;
        snprintf(s_device_name, sizeof(s_device_name), "%s", cfg.device_name);
        snprintf(s_tenant_id, sizeof(s_tenant_id), "%s", cfg.tenant_id);
        s_power_profile = cfg.power_profile;
        if (s_is_provisioned) {
            snprintf(s_provision_status, sizeof(s_provision_status), "OK");
        } else {
            snprintf(s_provision_status, sizeof(s_provision_status), "UNPROVISIONED");
        }
    }

    update_adv_payload();

    start_advertising();

    /* register connection callbacks to restart advertising on disconnect */
    static struct bt_conn_cb conn_callbacks = {
        .connected = connected_cb,
        .disconnected = disconnected_cb,
    };
    bt_conn_cb_register(&conn_callbacks);
}

void smarttag_ble_update_battery(uint8_t percent, uint8_t status)
{
    s_batt_percent = percent;
    s_batt_status = status;

    update_adv_payload();
    bt_le_adv_stop();
    start_advertising();
}

const char *smarttag_ble_get_provision_status(void)
{
    return s_provision_status;
}

bool smarttag_ble_is_provisioned(void)
{
    return s_is_provisioned;
}

void smarttag_ble_get_uid_string(char *out, int out_len)
{
    if (!out || out_len <= 0) return;
    snprintf(out, out_len, "%s", s_uid_str);
}
