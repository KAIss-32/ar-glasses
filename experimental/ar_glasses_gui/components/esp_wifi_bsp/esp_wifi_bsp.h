#ifndef ESP_WIFI_BSP_H
#define ESP_WIFI_BSP_H

#include <stdint.h>

// 回调函数类型定义
typedef void (*wifi_data_callback_t)(const char *data, int len);

// 函数声明
void espwifi_Init(void);
void espwifi_register_callback(wifi_data_callback_t callback);

#endif