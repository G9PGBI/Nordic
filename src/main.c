#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "nordictag_ble.h"
#include "nordictag_battery.h"
#include "nordictag_config.h"

LOG_MODULE_REGISTER(smarttag_main, LOG_LEVEL_INF);

void main(void)
{
    LOG_INF("=== SmartTag Boot (Zephyr) ===");

    // 1) Config betöltése (flash-bõl)
    smarttag_config_init();

    // 2) Battery modul inicializálása (ADC setup)
    smarttag_battery_init();

    // 3) Elsõ mérés
    smarttag_battery_reading_t batt = smarttag_battery_read();

    // 4) BLE modul inicializálása + elsõ battery érték beállítása
    smarttag_ble_update_battery(batt.percent, batt.status);
    smarttag_ble_init();

    // 5) Fõ ciklus
    while (1) {

        batt = smarttag_battery_read();
        smarttag_ble_update_battery(batt.percent, batt.status);

        LOG_INF("Battery raw=%d adc=%dmV batt=%dmV pct=%u status=%u (%s)",
                batt.raw,
                batt.adc_mv,
                batt.batt_mv,
                batt.percent,
                batt.status,
                smarttag_battery_status_str(batt.status));

        k_sleep(K_SECONDS(5));
    }
}
