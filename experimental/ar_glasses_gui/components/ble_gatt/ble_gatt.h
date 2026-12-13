/*
 * SPDX-FileCopyrightText: 2021 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#ifndef __BLE_GATT_H
#define __BLE_GATT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Attributes State Machine */
enum
{
    IDX_SVC,
    IDX_CHAR_LED,
    IDX_CHAR_VAL_LED,

    IDX_CHAR_TEMP,
    IDX_CHAR_VAL_TEMP,
    IDX_CHAR_CFG_TEMP,

    HRS_IDX_NB,
};

// 函数声明
void ble_gatt_init(void);

#endif /* __BLE_GATT_H */