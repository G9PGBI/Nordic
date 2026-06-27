#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SMARTTAG_BATT_READY = 0,
    SMARTTAG_BATT_CHARGING = 1,
    SMARTTAG_BATT_LOW = 2,
    SMARTTAG_BATT_CRITICAL = 3,
    SMARTTAG_BATT_UNKNOWN = 4
} smarttag_battery_status_t;

typedef struct {
    int raw;
    int adc_mv;
    int batt_mv;
    uint8_t percent;
    smarttag_battery_status_t status;
} smarttag_battery_reading_t;

void smarttag_battery_init(void);
smarttag_battery_reading_t smarttag_battery_read(void);

int smarttag_battery_raw(void);
int smarttag_battery_adc_mv(void);
int smarttag_battery_voltage_mv(void);
uint8_t smarttag_battery_percent(void);
smarttag_battery_status_t smarttag_battery_status(void);
const char *smarttag_battery_status_str(smarttag_battery_status_t status);

#ifdef __cplusplus
}
#endif