#pragma once

#include <stdint.h>
#include <stdbool.h>

void smarttag_ble_init(void);
void smarttag_ble_update_battery(uint8_t percent, uint8_t status);

void smarttag_ble_get_uid_string(char *out, int out_len);
bool smarttag_ble_is_provisioned(void);
const char *smarttag_ble_get_provision_status(void);
