#include "nordictag_battery.h"

#include <zephyr/kernel.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(smarttag_batt, LOG_LEVEL_INF);

#ifdef DT_ALIAS_batt_adc
#define ADC_NODE DT_ALIAS(batt_adc)
#else
#define ADC_NODE DT_NODELABEL(adc)
#endif
#if !DT_NODE_HAS_STATUS(ADC_NODE, okay)
#error "ADC device not found in DeviceTree"
#endif

static const struct device *adc_dev = DEVICE_DT_GET(ADC_NODE);

#define ADC_CHANNEL_ID      2       // AIN2 at P0.04
#define ADC_RESOLUTION      12
#define ADC_GAIN            ADC_GAIN_1_6
#define ADC_REFERENCE       ADC_REF_INTERNAL
#define ADC_ACQ_TIME_US     ADC_ACQ_TIME_DEFAULT

static int16_t sample_buf;

#define DIVIDER_R_TOP_OHM        220000
#define DIVIDER_R_BOTTOM_OHM     91000

#define BATT_EMPTY_MV            3200
#define BATT_FULL_MV             4200
#define BATT_LOW_THRESHOLD_MV    3600

static int clamp_int(int v, int min_v, int max_v)
{
    if (v < min_v) return min_v;
    if (v > max_v) return max_v;
    return v;
}

void smarttag_battery_init(void)
{
    struct adc_channel_cfg cfg = {
        .gain = ADC_GAIN,
        .reference = ADC_REFERENCE,
        .acquisition_time = ADC_ACQ_TIME_US,
        .channel_id = ADC_CHANNEL_ID,
    };

    int err = adc_channel_setup(adc_dev, &cfg);
    if (err) {
        LOG_ERR("adc_channel_setup failed (%d)", err);
    } else {
        LOG_INF("Battery ADC initialized on P0.04 (AIN2)");
    }
}

static int adc_read_mv(void)
{
    struct adc_sequence seq = {
        .channels = BIT(ADC_CHANNEL_ID),
        .buffer = &sample_buf,
        .buffer_size = sizeof(sample_buf),
        .resolution = ADC_RESOLUTION,
    };

    int err = adc_read(adc_dev, &seq);
    if (err) {
        LOG_ERR("adc_read failed (%d)", err);
        return -1;
    }

    int32_t mv = sample_buf;
    mv = mv * 3600 / 4095;   

    return mv;
}

smarttag_battery_reading_t smarttag_battery_read(void)
{
    smarttag_battery_reading_t r = {
        .raw = -1,
        .adc_mv = -1,
        .batt_mv = -1,
        .percent = 0,
        .status = SMARTTAG_BATT_UNKNOWN
    };

    const int samples = 64;
    int sum = 0;

    k_sleep(K_MSEC(2));

    for (int i = 0; i < samples + 2; i++) {
        int mv = adc_read_mv();
        if (mv < 0) return r;
        if (i >= 2) sum += mv;
    }

    r.adc_mv = sum / samples;
    r.raw = r.adc_mv;   

    int64_t num = (int64_t)r.adc_mv * (DIVIDER_R_TOP_OHM + DIVIDER_R_BOTTOM_OHM);
    r.batt_mv = (int)(num / DIVIDER_R_BOTTOM_OHM);

    int pct = ((r.batt_mv - BATT_EMPTY_MV) * 100) / (BATT_FULL_MV - BATT_EMPTY_MV);
    pct = clamp_int(pct, 0, 100);
    r.percent = pct;

    if (r.batt_mv < BATT_EMPTY_MV) r.status = SMARTTAG_BATT_CRITICAL;
    else if (r.batt_mv < BATT_LOW_THRESHOLD_MV) r.status = SMARTTAG_BATT_LOW;
    else r.status = SMARTTAG_BATT_READY;

    return r;
}

const char *smarttag_battery_status_str(smarttag_battery_status_t status)
{
    switch (status) {
        case SMARTTAG_BATT_READY: return "ready";
        case SMARTTAG_BATT_LOW: return "low";
        case SMARTTAG_BATT_CRITICAL: return "critical";
        default: return "unknown";
    }
}
