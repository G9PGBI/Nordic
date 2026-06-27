#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool is_provisioned;
    char device_name[64];
    char tenant_id[32];
    uint8_t power_profile;
} smarttag_config_t;

void smarttag_config_init(void);
bool smarttag_config_load(smarttag_config_t *out);
bool smarttag_config_save(const smarttag_config_t *cfg);
bool smarttag_config_clear(void);

#ifdef __cplusplus
}
#endif