#pragma once
#include <stdint.h>
#define BLE_HS_CONN_HANDLE_NONE 0xffff
#define BLE_ERR_REM_USER_CONN_TERM 0x13
int ble_gap_terminate(uint16_t, uint8_t);
