/*
 * 商家端串口屏交互控制器 (ESP32-S3 + UART HMI 串口屏)
 * 功能：
 *   1. 监听商家出餐串口屏 (115200 bps, 0xFF 0xFF 0xFF 帧尾) 的按键事件；
 *   2. 自动为待取餐订单分配高对比度 RGB 识别色；
 *   3. 回传串口屏 UI 状态指令，并通过无线网关同步至骑手 AR 眼镜与餐箱 LED 夹。
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "MERCHANT_SCREEN";

#define HMI_UART_PORT       UART_NUM_1
#define HMI_UART_TX_PIN     GPIO_NUM_17
#define HMI_UART_RX_PIN     GPIO_NUM_18
#define HMI_UART_BAUD       115200
#define HMI_BUF_SIZE        256

typedef struct {
    const char *name;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} order_color_slot_t;

static const order_color_slot_t COLOR_PALETTE[] = {
    {"RED",    255,   0,   0},
    {"GREEN",    0, 255,   0},
    {"BLUE",     0,  80, 255},
    {"YELLOW", 255, 180,   0},
    {"PURPLE", 200,   0, 255},
    {"CYAN",     0, 230, 230},
};

#define PALETTE_SIZE (sizeof(COLOR_PALETTE) / sizeof(COLOR_PALETTE[0]))
static size_t s_next_slot = 0;

static void hmi_send_cmd(const char *cmd)
{
    const uint8_t end_bytes[3] = {0xFF, 0xFF, 0xFF};
    uart_write_bytes(HMI_UART_PORT, cmd, strlen(cmd));
    uart_write_bytes(HMI_UART_PORT, (const char *)end_bytes, sizeof(end_bytes));
    ESP_LOGI(TAG, "HMI TX -> %s", cmd);
}

static void dispatch_new_order(uint8_t order_no)
{
    const order_color_slot_t *slot = &COLOR_PALETTE[s_next_slot % PALETTE_SIZE];
    s_next_slot++;

    char ui_cmd[96];
    snprintf(ui_cmd, sizeof(ui_cmd), "t_status.txt=\"#%02u -> %s (%u,%u,%u)\"",
             order_no, slot->name, slot->r, slot->g, slot->b);
    hmi_send_cmd(ui_cmd);

    // 输出标准无线同步载荷，供 BLE / Wi-Fi 转发模块广播至 AR 眼镜与餐箱 LED 夹
    ESP_LOGI(TAG, "[DISPATCH] Order #%02u assigned color %s -> Payload: "%u,%u,%u"",
             order_no, slot->name, slot->r, slot->g, slot->b);
}

static void hmi_rx_task(void *arg)
{
    uint8_t rx_buf[HMI_BUF_SIZE];
    while (1) {
        int len = uart_read_bytes(HMI_UART_PORT, rx_buf, sizeof(rx_buf) - 1, pdMS_TO_TICKS(100));
        if (len > 0) {
            rx_buf[len] = '\0';
            ESP_LOGI(TAG, "HMI RX (%d bytes)", len);
            // 解析串口屏简易按键帧: 0x55 <cmd> <order_id> 0xFF 0xFF 0xFF
            for (int i = 0; i + 2 < len; i++) {
                if (rx_buf[i] == 0x55) {
                    uint8_t cmd = rx_buf[i + 1];
                    uint8_t order_id = rx_buf[i + 2];
                    if (cmd == 0x01) {
                        dispatch_new_order(order_id);
                    } else if (cmd == 0x02) {
                        char done_cmd[64];
                        snprintf(done_cmd, sizeof(done_cmd), "t_status.txt=\"#%02u PICKED UP\"", order_id);
                        hmi_send_cmd(done_cmd);
                        ESP_LOGI(TAG, "[PICKUP] Order #%02u confirmed picked up", order_id);
                    }
                }
            }
        }
    }
}

void app_main(void)
{
    uart_config_t uart_cfg = {
        .baud_rate = HMI_UART_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(HMI_UART_PORT, HMI_BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(HMI_UART_PORT, &uart_cfg));
    ESP_ERROR_CHECK(uart_set_pin(HMI_UART_PORT, HMI_UART_TX_PIN, HMI_UART_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    hmi_send_cmd("page main");
    hmi_send_cmd("t_status.txt=\"READY\"");

    xTaskCreate(hmi_rx_task, "hmi_rx_task", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "Merchant Serial Screen controller started on UART%d", HMI_UART_PORT);
}
