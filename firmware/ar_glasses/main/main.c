/*
 * 完整整合代码：LCD显示(LVGL) + WiFi SoftAP + BLE GATT服务
 * - 英文显示界面
 * - 屏幕旋转180度
 * - 使用图片显示大图标（箭头）
 * - 添加蓝牙断开/超时自动待机功能
 * - 添加RGB颜色显示功能（WiFi接收RGB数据后屏幕变色）
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include <math.h>

// LCD相关头文件
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"
#include "esp_lcd_sh8601.h"

// WiFi相关头文件
#include "esp_wifi.h"
#include "esp_event.h"
#include "lwip/err.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include <errno.h>

// BLE相关头文件
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gatt_common_api.h"

// 包含箭头图片
#include "images/arrow_up.c"
#include "images/arrow_left.c"
#include "images/arrow_right.c"

// ==================== LCD配置 ====================
#define EXAMPLE_LCD_H_RES 240
#define EXAMPLE_LCD_V_RES 240
#define EXAMPLE_LCD_DMA_Line (EXAMPLE_LCD_V_RES / 2)

#define PIN_NUM_MOSI 41
#define PIN_NUM_CLK  40
#define PIN_NUM_CS   39
#define PIN_NUM_RST  42
#define PIN_NUM_DC   38
#define PIN_NUM_BL   4

#define EXAMPLE_LVGL_TICK_PERIOD_MS 2

// ==================== WiFi配置 ====================
#define EXAMPLE_ESP_WIFI_SSID          "sc2"
#define EXAMPLE_ESP_WIFI_PASSWORD      "66666666"
#define EXAMPLE_ESP_WIFI_CHANNEL       1
#define EXAMPLE_MAX_STA_CONN           4
#define TCP_SERVER_PORT                8888

// ==================== BLE配置 ====================
#define GATTS_TABLE_TAG "GATTS_TABLE_DEMO"
#define PROFILE_NUM                 1
#define PROFILE_APP_IDX             0
#define ESP_APP_ID                  0x55
#define SAMPLE_DEVICE_NAME          "ALIENTEK"
#define SVC_INST_ID                 0
#define GATTS_DEMO_CHAR_VAL_LEN_MAX 500
#define PREPARE_BUF_MAX_SIZE        1024
#define CHAR_DECLARATION_SIZE       (sizeof(uint8_t))

#define ADV_CONFIG_FLAG             (1 << 0)
#define SCAN_RSP_CONFIG_FLAG        (1 << 1)

// ==================== 超时配置 ====================
#define COMMAND_TIMEOUT_MS          10000  // 5秒超时

// ==================== BLE GATT配置 ====================
#define HRS_IDX_SVC       0
#define HRS_IDX_CHAR_LED  1
#define HRS_IDX_CHAR_VAL_LED 2
#define HRS_IDX_CHAR_TEMP 3
#define HRS_IDX_CHAR_VAL_TEMP 4
#define HRS_IDX_CHAR_CFG_TEMP 5
#define HRS_IDX_NB        6

static const uint16_t GATTS_SERVICE_UUID_TEST      = 0x00FF;
static const uint16_t GATTS_CHAR_UUID_TEST_LED     = 0xFF01;
static const uint16_t GATTS_CHAR_UUID_TEST_TEMP    = 0xFF02;

static const uint16_t primary_service_uuid         = ESP_GATT_UUID_PRI_SERVICE;
static const uint16_t character_declaration_uuid   = ESP_GATT_UUID_CHAR_DECLARE;
static const uint16_t character_client_config_uuid = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
static const uint8_t char_prop_read_notify         = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY;
static const uint8_t char_prop_read_write_notify   = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY;
static const uint8_t heart_measurement_ccc[2]      = {0x00, 0x00};
static const uint8_t led_value[1]                  = {0x00};
static const uint8_t temp_value[1]                 = {0x00};

static const esp_gatts_attr_db_t gatt_db[HRS_IDX_NB] =
{
    [HRS_IDX_SVC]        =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&primary_service_uuid, ESP_GATT_PERM_READ,
      sizeof(uint16_t), sizeof(GATTS_SERVICE_UUID_TEST), (uint8_t *)&GATTS_SERVICE_UUID_TEST}},

    [HRS_IDX_CHAR_LED] =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&character_declaration_uuid, ESP_GATT_PERM_READ, 
     CHAR_DECLARATION_SIZE, CHAR_DECLARATION_SIZE, (uint8_t *)&char_prop_read_write_notify}},

    [HRS_IDX_CHAR_VAL_LED] =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&GATTS_CHAR_UUID_TEST_LED, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
     GATTS_DEMO_CHAR_VAL_LEN_MAX, sizeof(led_value), (uint8_t *)led_value}},

    [HRS_IDX_CHAR_TEMP] =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&character_declaration_uuid, ESP_GATT_PERM_READ, 
     CHAR_DECLARATION_SIZE, CHAR_DECLARATION_SIZE, (uint8_t *)&char_prop_read_notify}},

    [HRS_IDX_CHAR_VAL_TEMP] =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&GATTS_CHAR_UUID_TEST_TEMP, ESP_GATT_PERM_READ, 
     GATTS_DEMO_CHAR_VAL_LEN_MAX, sizeof(temp_value), (uint8_t *)temp_value}},

    [HRS_IDX_CHAR_CFG_TEMP] =
    {{ESP_GATT_AUTO_RSP}, {ESP_UUID_LEN_16, (uint8_t *)&character_client_config_uuid, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 
     sizeof(uint16_t), sizeof(heart_measurement_ccc), (uint8_t *)heart_measurement_ccc}},
};

// ==================== 全局变量 ====================
static const char *TAG = "MAIN";

// LCD相关
static lv_disp_draw_buf_t disp_buf;
static lv_disp_drv_t disp_drv;
static bool lcd_initialized = false;
static lv_obj_t *label_command = NULL;
static lv_obj_t *icon_container = NULL;
static lv_obj_t *icon_img = NULL;
static lv_obj_t *label_status = NULL;
static lv_obj_t *main_screen = NULL;
static lv_obj_t *color_overlay = NULL;  // 全屏颜色覆盖层

// 显示模式类型
typedef enum {
    DISPLAY_MODE_IDLE = 0,
    DISPLAY_MODE_COMMAND,
    DISPLAY_MODE_COLOR
} display_mode_t;

// 命令相关
typedef enum {
    CMD_NONE = 0,
    CMD_STRAIGHT,
    CMD_RIGHT,
    CMD_LEFT
} command_type_t;

// RGB颜色结构
typedef struct {
    uint16_t red;
    uint16_t green;
    uint16_t blue;
} rgb_color_t;

typedef struct {
    display_mode_t mode;
    command_type_t cmd;
    rgb_color_t color;
} display_message_t;

static display_mode_t current_display_mode = DISPLAY_MODE_IDLE;
static QueueHandle_t display_queue = NULL;
static TimerHandle_t display_timeout_timer = NULL;

// BLE相关
typedef struct {
    uint8_t                 *prepare_buf;
    int                     prepare_len;
} prepare_type_env_t;

static uint8_t adv_config_done = 0;
uint16_t heart_rate_handle_table[HRS_IDX_NB];
static prepare_type_env_t prepare_write_env;
static uint8_t service_uuid[16] = {0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00};
static TaskHandle_t temp_task_handle = NULL;
static volatile bool temp_notification_enabled = false;
static bool ble_initialized = false;
static bool ble_connected = false;

// 屏幕方向配置
#ifndef Direction
#define Direction Normal
#endif

#if (Direction == Normal) 
  #define LCD_DIRECTION_CMD 0xC0
#elif (Direction == Rotate)
  #define LCD_DIRECTION_CMD 0x70
#endif

// ==================== LCD初始化命令 ====================
static const sh8601_lcd_init_cmd_t lcd_init_cmds[] = 
{
#if (Direction == Normal) 
  {0x36, (uint8_t []){0xC0}, 1, 0},
#elif (Direction == Rotate)
  {0x36, (uint8_t []){0x70}, 1, 0},	
#endif
  {0x3A, (uint8_t []){0x05}, 1, 0},	
  {0xB2, (uint8_t []){0x0C,0x0C,0x00,0x33,0x33}, 5, 0},	
  {0xB4, (uint8_t []){0x01}, 1, 0},	
  {0xC0, (uint8_t []){0x2C,0x2D}, 2, 0},
  {0xC5, (uint8_t []){0x2E}, 1, 0},
  {0x21, (uint8_t []){0x2E}, 0, 0},
  {0x2A, (uint8_t []){0x00,0x00,0x00,0xEF}, 4, 0},
  {0x2B, (uint8_t []){0x00,0x00,0x00,0xEF}, 4, 0},
  {0x2C, (uint8_t []){0x00}, 0, 0},
  {0x11, (uint8_t []){0x00}, 0, 120},
  {0x29, (uint8_t []){0x29}, 0, 0},
};

struct gatts_profile_inst {
    esp_gatts_cb_t gatts_cb;
    uint16_t gatts_if;
    uint16_t app_id;
    uint16_t conn_id;
    uint16_t service_handle;
    esp_gatt_srvc_id_t service_id;
    uint16_t char_handle;
    esp_bt_uuid_t char_uuid;
    esp_gatt_perm_t perm;
    esp_gatt_char_prop_t property;
    uint16_t descr_handle;
    esp_bt_uuid_t descr_uuid;
};

static void gatts_profile_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);

static struct gatts_profile_inst heart_rate_profile_tab[PROFILE_NUM] = {
    [PROFILE_APP_IDX] = {
        .gatts_cb = gatts_profile_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,
    },
};

// ==================== LCD回调函数 ====================
static bool example_notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t panel_io, 
                                            esp_lcd_panel_io_event_data_t *edata, 
                                            void *user_ctx)
{
    lv_disp_drv_t *disp_driver = (lv_disp_drv_t *)user_ctx;
    lv_disp_flush_ready(disp_driver);
    return false;
}

static void example_increase_lvgl_tick(void *arg)
{
    lv_tick_inc(EXAMPLE_LVGL_TICK_PERIOD_MS);
}

static void example_lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_handle_t panel_handle = (esp_lcd_panel_handle_t) drv->user_data;
    
#if (Direction == Normal) 
    int offsetx1 = area->x1;
    int offsetx2 = area->x2;
    int offsety1 = area->y1 + 80;
    int offsety2 = area->y2 + 80;
#elif (Direction == Rotate)
    int offsetx1 = area->x1;
    int offsetx2 = area->x2;
    int offsety1 = area->y1;
    int offsety2 = area->y2;
#endif
    
    esp_lcd_panel_draw_bitmap(panel_handle, offsetx1, offsety1, 
                              offsetx2 + 1, offsety2 + 1, color_map);
}

// ==================== 超时处理函数 ====================
static void display_timeout_callback(TimerHandle_t xTimer)
{
    ESP_LOGI(TAG, "Display timeout, entering idle state");
    display_message_t msg = {
        .mode = DISPLAY_MODE_IDLE
    };
    xQueueSend(display_queue, &msg, 0);
}

static void reset_display_timeout(void)
{
    if (display_timeout_timer != NULL) {
        xTimerStop(display_timeout_timer, 0);
        xTimerStart(display_timeout_timer, 0);
    }
}

// ==================== UI更新函数 ====================
static void update_display(display_message_t *msg)
{
    if (main_screen == NULL) return;
    
    switch(msg->mode) {
        case DISPLAY_MODE_IDLE:
            // 删除颜色覆盖层
            if (color_overlay != NULL) {
                lv_obj_del(color_overlay);
                color_overlay = NULL;
            }
            
            // 恢复深色背景
            lv_obj_set_style_bg_color(main_screen, lv_color_hex(0x0a0a0a), 0);
            
            // 隐藏图标容器（待机状态不显示箭头）
            lv_obj_add_flag(icon_container, LV_OBJ_FLAG_HIDDEN);
            
            // 显示文字标签
            lv_obj_clear_flag(label_command, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(label_status, LV_OBJ_FLAG_HIDDEN);
            
            lv_label_set_text(label_command, "System Ready");
            lv_obj_set_style_text_color(label_command, lv_color_hex(0x00FF00), 0);
            lv_label_set_text(label_status, "Status: Standby");
            lv_obj_set_style_text_color(label_status, lv_color_hex(0x808080), 0);
            
            current_display_mode = DISPLAY_MODE_IDLE;
            break;
            
        case DISPLAY_MODE_COMMAND:
            // 删除颜色覆盖层
            if (color_overlay != NULL) {
                lv_obj_del(color_overlay);
                color_overlay = NULL;
            }
            
            // 恢复深色背景
            lv_obj_set_style_bg_color(main_screen, lv_color_hex(0x0a0a0a), 0);
            
            // 显示图标容器（命令模式需要显示箭头）
            lv_obj_clear_flag(icon_container, LV_OBJ_FLAG_HIDDEN);
            
            // 显示文字标签
            lv_obj_clear_flag(label_command, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(label_status, LV_OBJ_FLAG_HIDDEN);
            
            switch(msg->cmd) {
                case CMD_STRAIGHT:
                    lv_img_set_src(icon_img, &arrow_up);
                    lv_label_set_text(label_command, "GO STRAIGHT");
                    lv_obj_set_style_text_color(label_command, lv_color_hex(0x00FF00), 0);
                    break;
                case CMD_RIGHT:
                    lv_img_set_src(icon_img, &arrow_right);
                    lv_label_set_text(label_command, "TURN RIGHT");
                    lv_obj_set_style_text_color(label_command, lv_color_hex(0xFF6600), 0);
                    break;
                case CMD_LEFT:
                    lv_img_set_src(icon_img, &arrow_left);
                    lv_label_set_text(label_command, "TURN LEFT");
                    lv_obj_set_style_text_color(label_command, lv_color_hex(0xFF6600), 0);
                    break;
                default:
                    break;
            }
            lv_label_set_text(label_status, "Status: Command Mode");
            lv_obj_set_style_text_color(label_status, lv_color_hex(0x00FF00), 0);
            
            current_display_mode = DISPLAY_MODE_COMMAND;
            break;
            
            case DISPLAY_MODE_COLOR:
                if (color_overlay != NULL) {
                    lv_obj_del(color_overlay);
                }
                
                lv_obj_add_flag(icon_container, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(label_command, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(label_status, LV_OBJ_FLAG_HIDDEN);
                
                // 将LED的13位RGB值(0-8191)转换为8位(0-255)
                uint8_t r = (msg->color.red * 255) / 8191;
                uint8_t g = (msg->color.green * 255) / 8191;
                uint8_t b = (msg->color.blue * 255) / 8191;
                
                // 使用gamma 0.45，保持色相但整体提亮
                // 这个gamma值会让暗部明显变亮，亮部略微变亮
                float gamma = 0.35f;
                r = (uint8_t)(powf(r / 255.0f, gamma) * 255);
                g = (uint8_t)(powf(g / 255.0f, gamma) * 255);
                b = (uint8_t)(powf(b / 255.0f, gamma) * 255);
                
                ESP_LOGI(TAG, "Display RGB: R=%d, G=%d, B=%d (LED: %d,%d,%d)", 
                        r, g, b, msg->color.red, msg->color.green, msg->color.blue);
                
                color_overlay = lv_obj_create(main_screen);
                lv_obj_set_size(color_overlay, EXAMPLE_LCD_H_RES, EXAMPLE_LCD_V_RES);
                lv_obj_set_style_bg_color(color_overlay, lv_color_make(r, g, b), 0);
                lv_obj_set_style_border_width(color_overlay, 0, 0);
                lv_obj_set_style_radius(color_overlay, 0, 0);
                lv_obj_set_style_pad_all(color_overlay, 0, 0);
                lv_obj_align(color_overlay, LV_ALIGN_TOP_LEFT, 0, 0);
                lv_obj_move_foreground(color_overlay);
                
                current_display_mode = DISPLAY_MODE_COLOR;
                break;
    }
}
// LVGL UI更新任务
static void lvgl_update_task(void *pvParameters)
{
    display_message_t msg;
    
    while (1) {
        if (xQueueReceive(display_queue, &msg, portMAX_DELAY) == pdTRUE) {
            update_display(&msg);
        }
    }
}

// ==================== 解析RGB数据 ====================
static bool parse_rgb_data(const char *data, rgb_color_t *color)
{
    int r, g, b;
    if (sscanf(data, "%d,%d,%d", &r, &g, &b) == 3) {
        if (r >= 0 && r <= 65535 && g >= 0 && g <= 65535 && b >= 0 && b <= 65535) {
            color->red = r;
            color->green = g;
            color->blue = b;
            return true;
        }
    }
    return false;
}

// ==================== LCD初始化函数 ====================
void lcd_init(void)
{
    ESP_LOGI(TAG, "Initializing LCD...");
    
    gpio_config_t gpio_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = ((uint64_t)0X01 << PIN_NUM_BL) | ((uint64_t)0X01 << PIN_NUM_RST),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&gpio_conf));
    
    gpio_set_level(PIN_NUM_BL, 1);
    gpio_set_level(PIN_NUM_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120));
    
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EXAMPLE_LCD_H_RES * EXAMPLE_LCD_DMA_Line * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));
    
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = PIN_NUM_DC,
        .cs_gpio_num = PIN_NUM_CS,
        .pclk_hz = 20 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
        .on_color_trans_done = example_notify_lvgl_flush_ready,
        .user_ctx = &disp_drv,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &io_handle));
    
    sh8601_vendor_config_t vendor_config = {
        .init_cmds = lcd_init_cmds,
        .init_cmds_size = sizeof(lcd_init_cmds) / sizeof(lcd_init_cmds[0]),
    };
    
    esp_lcd_panel_handle_t panel_handle = NULL;
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_config,
    };
    
    ESP_ERROR_CHECK(esp_lcd_new_panel_sh8601(io_handle, &panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    
    lv_init();
    
    lv_color_t *buf1 = heap_caps_malloc(EXAMPLE_LCD_H_RES * EXAMPLE_LCD_DMA_Line * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    lv_color_t *buf2 = NULL;
    assert(buf1);
    
    lv_disp_draw_buf_init(&disp_buf, buf1, buf2, EXAMPLE_LCD_H_RES * EXAMPLE_LCD_DMA_Line);
    
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = EXAMPLE_LCD_H_RES;
    disp_drv.ver_res = EXAMPLE_LCD_V_RES;
    disp_drv.flush_cb = example_lvgl_flush_cb;
    disp_drv.draw_buf = &disp_buf;
    disp_drv.user_data = panel_handle;
    lv_disp_drv_register(&disp_drv);
    
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &example_increase_lvgl_tick,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t lvgl_tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_tick_timer, EXAMPLE_LVGL_TICK_PERIOD_MS * 1000));
    
    // 创建UI - 英文界面
    main_screen = lv_disp_get_scr_act(NULL);
    lv_obj_set_style_bg_color(main_screen, lv_color_hex(0x0a0a0a), 0);
    
    // Title bar
    lv_obj_t *header = lv_obj_create(main_screen);
    lv_obj_set_size(header, EXAMPLE_LCD_H_RES, 35);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x1a1a2e), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    
    lv_obj_t *label_title = lv_label_create(header);
    lv_label_set_text(label_title, "ESP32-S3 Controller");
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label_title, lv_color_white(), 0);
    lv_obj_center(label_title);
    
    // Status bar
    lv_obj_t *status_bar = lv_obj_create(main_screen);
    lv_obj_set_size(status_bar, EXAMPLE_LCD_H_RES, 60);
    lv_obj_set_style_bg_color(status_bar, lv_color_hex(0x0a0a0a), 0);
    lv_obj_set_style_border_width(status_bar, 0, 0);
    lv_obj_set_style_radius(status_bar, 0, 0);
    lv_obj_align(status_bar, LV_ALIGN_TOP_MID, 0, 35);
    
    lv_obj_t *label_wifi = lv_label_create(status_bar);
    lv_label_set_text(label_wifi, "WiFi: sc2");
    lv_obj_set_style_text_font(label_wifi, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label_wifi, lv_color_hex(0x00FF00), 0);
    lv_obj_align(label_wifi, LV_ALIGN_TOP_LEFT, 10, 5);
    
    lv_obj_t *label_ble = lv_label_create(status_bar);
    lv_label_set_text(label_ble, "Bluetooth: ALIENTEK");
    lv_obj_set_style_text_font(label_ble, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label_ble, lv_color_hex(0x00FF00), 0);
    lv_obj_align(label_ble, LV_ALIGN_TOP_LEFT, 10, 25);
    
    lv_obj_t *label_ip = lv_label_create(status_bar);
    lv_label_set_text(label_ip, "IP: 192.168.4.1");
    lv_obj_set_style_text_font(label_ip, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label_ip, lv_color_hex(0x00FFFF), 0);
    lv_obj_align(label_ip, LV_ALIGN_TOP_RIGHT, -10, 15);
    
    // Status label
    label_status = lv_label_create(status_bar);
    lv_label_set_text(label_status, "Status: Standby");
    lv_obj_set_style_text_font(label_status, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label_status, lv_color_hex(0x808080), 0);
    lv_obj_align(label_status, LV_ALIGN_BOTTOM_LEFT, 10, -5);
    
    // Icon container
    icon_container = lv_obj_create(main_screen);
    lv_obj_set_size(icon_container, 160, 160);
    lv_obj_set_style_bg_color(icon_container, lv_color_hex(0x1a1a2e), 0);
    lv_obj_set_style_border_width(icon_container, 3, 0);
    lv_obj_set_style_border_color(icon_container, lv_color_hex(0x16213e), 0);
    lv_obj_set_style_radius(icon_container, 30, 0);
    lv_obj_align(icon_container, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(icon_container, LV_OBJ_FLAG_HIDDEN);
    
    // Icon image
    icon_img = lv_img_create(icon_container);
    lv_img_set_src(icon_img, &arrow_up);
    lv_obj_center(icon_img);
    
    // Command text label
    label_command = lv_label_create(main_screen);
    lv_label_set_text(label_command, "System Ready");
    lv_obj_set_style_text_font(label_command, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(label_command, lv_color_hex(0x00FF00), 0);
    lv_obj_align(label_command, LV_ALIGN_BOTTOM_MID, 0, -40);
    
    // Hint label
    lv_obj_t *label_hint = lv_label_create(main_screen);
    lv_label_set_text(label_hint, "Commands: 1=Straight  2=Right  3=Left  RGB=R,G,B");
    lv_obj_set_style_text_font(label_hint, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(label_hint, lv_color_hex(0x808080), 0);
    lv_obj_align(label_hint, LV_ALIGN_BOTTOM_MID, 0, -10);
    
    lcd_initialized = true;
    ESP_LOGI(TAG, "LCD initialized successfully");
}

// ==================== WiFi TCP服务器 ====================
static void tcp_server_task(void *pvParameters)
{
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        ESP_LOGE(TAG, "socket create failed");
        vTaskDelete(NULL);
        return;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in dest_addr = {0};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    dest_addr.sin_port = htons(TCP_SERVER_PORT);

    int err = bind(listen_sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
    if (err < 0) {
        ESP_LOGE(TAG, "bind failed");
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }

    err = listen(listen_sock, 4);
    if (err < 0) {
        ESP_LOGE(TAG, "listen failed");
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "TCP Server started on port %d", TCP_SERVER_PORT);
    ESP_LOGI(TAG, "Supported commands:");
    ESP_LOGI(TAG, "  - Command: '1', '2', '3' for direction");
    ESP_LOGI(TAG, "  - RGB format: 'R,G,B' (e.g., '1000,2000,5000' or '255,128,64')");

    while (1) {
        struct sockaddr_in source_addr;
        socklen_t addr_len = sizeof(source_addr);
        int sock = accept(listen_sock, (struct sockaddr *)&source_addr, &addr_len);
        
        if (sock < 0) {
            ESP_LOGE(TAG, "accept failed");
            continue;
        }

        char buffer[64] = {0};
        int len = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (len > 0) {
            buffer[len] = '\0';
            char *newline = strchr(buffer, '\n');
            if (newline) *newline = '\0';
            newline = strchr(buffer, '\r');
            if (newline) *newline = '\0';
            
            ESP_LOGI(TAG, "Received: '%s'", buffer);
            
            rgb_color_t rgb;
            if (parse_rgb_data(buffer, &rgb)) {
                ESP_LOGI(TAG, "RGB received: R=%d, G=%d, B=%d", rgb.red, rgb.green, rgb.blue);
                display_message_t msg = {
                    .mode = DISPLAY_MODE_COLOR,
                    .color = rgb
                };
                xQueueSend(display_queue, &msg, 0);
                reset_display_timeout();
            }
            else if (strcmp(buffer, "1") == 0) {
                display_message_t msg = {
                    .mode = DISPLAY_MODE_COMMAND,
                    .cmd = CMD_STRAIGHT
                };
                xQueueSend(display_queue, &msg, 0);
                reset_display_timeout();
            } 
            else if (strcmp(buffer, "2") == 0) {
                display_message_t msg = {
                    .mode = DISPLAY_MODE_COMMAND,
                    .cmd = CMD_RIGHT
                };
                xQueueSend(display_queue, &msg, 0);
                reset_display_timeout();
            } 
            else if (strcmp(buffer, "3") == 0) {
                display_message_t msg = {
                    .mode = DISPLAY_MODE_COMMAND,
                    .cmd = CMD_LEFT
                };
                xQueueSend(display_queue, &msg, 0);
                reset_display_timeout();
            }
            else {
                ESP_LOGW(TAG, "Unknown command: %s", buffer);
            }
        }

        close(sock);
    }

    close(listen_sock);
    vTaskDelete(NULL);
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "Station joined, AID=%d", event->aid);
    } 
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "Station left, AID=%d", event->aid);
    }
}

void wifi_init_softap(void)
{
    ESP_LOGI(TAG, "Initializing WiFi SoftAP...");
    
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    wifi_config_t wifi_config = {
        .ap = {
            .ssid = EXAMPLE_ESP_WIFI_SSID,
            .password = EXAMPLE_ESP_WIFI_PASSWORD,
            .ssid_len = strlen(EXAMPLE_ESP_WIFI_SSID),
            .channel = EXAMPLE_ESP_WIFI_CHANNEL,
            .max_connection = EXAMPLE_MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    xTaskCreate(tcp_server_task, "tcp_server", 4096, NULL, 5, NULL);
    
    ESP_LOGI(TAG, "WiFi SoftAP started");
}

// ==================== BLE GATT函数 ====================
static void example_prepare_write_event_env(esp_gatt_if_t gatts_if, prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param)
{
    ESP_LOGI(GATTS_TABLE_TAG, "prepare write, handle = %d, value len = %d", param->write.handle, param->write.len);
    esp_gatt_status_t status = ESP_GATT_OK;
    if (param->write.offset > PREPARE_BUF_MAX_SIZE) {
        status = ESP_GATT_INVALID_OFFSET;
    } else if ((param->write.offset + param->write.len) > PREPARE_BUF_MAX_SIZE) {
        status = ESP_GATT_INVALID_ATTR_LEN;
    }
    if (status == ESP_GATT_OK && prepare_write_env->prepare_buf == NULL) {
        prepare_write_env->prepare_buf = (uint8_t *)malloc(PREPARE_BUF_MAX_SIZE * sizeof(uint8_t));
        prepare_write_env->prepare_len = 0;
        if (prepare_write_env->prepare_buf == NULL) {
            ESP_LOGE(GATTS_TABLE_TAG, "%s, Gatt_server prep no mem", __func__);
            status = ESP_GATT_NO_RESOURCES;
        }
    }

    if (param->write.need_rsp){
        esp_gatt_rsp_t *gatt_rsp = (esp_gatt_rsp_t *)malloc(sizeof(esp_gatt_rsp_t));
        if (gatt_rsp != NULL){
            gatt_rsp->attr_value.len = param->write.len;
            gatt_rsp->attr_value.handle = param->write.handle;
            gatt_rsp->attr_value.offset = param->write.offset;
            gatt_rsp->attr_value.auth_req = ESP_GATT_AUTH_REQ_NONE;
            memcpy(gatt_rsp->attr_value.value, param->write.value, param->write.len);
            esp_err_t response_err = esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, status, gatt_rsp);
            if (response_err != ESP_OK) {
               ESP_LOGE(GATTS_TABLE_TAG, "Send response error");
            }
            free(gatt_rsp);
        }else{
            ESP_LOGE(GATTS_TABLE_TAG, "%s, malloc failed", __func__);
            status = ESP_GATT_NO_RESOURCES;
        }
    }
    if (status != ESP_GATT_OK){
        return;
    }
    memcpy(prepare_write_env->prepare_buf + param->write.offset, param->write.value, param->write.len);
    prepare_write_env->prepare_len += param->write.len;
}

static void example_exec_write_event_env(prepare_type_env_t *prepare_write_env, esp_ble_gatts_cb_param_t *param){
    if (param->exec_write.exec_write_flag == ESP_GATT_PREP_WRITE_EXEC && prepare_write_env->prepare_buf){
        ESP_LOG_BUFFER_HEX(GATTS_TABLE_TAG, prepare_write_env->prepare_buf, prepare_write_env->prepare_len);
    }else{
        ESP_LOGI(GATTS_TABLE_TAG,"ESP_GATT_PREP_WRITE_CANCEL");
    }
    if (prepare_write_env->prepare_buf) {
        free(prepare_write_env->prepare_buf);
        prepare_write_env->prepare_buf = NULL;
    }
    prepare_write_env->prepare_len = 0;
}

static void temperature_task(void *arg)
{
     while (1) 
     {
        uint32_t notification_value;

        if (xTaskNotifyWait(0, 0, &notification_value, pdMS_TO_TICKS(2000)) == pdTRUE) 
        {
            if (notification_value == 1) 
            {
                break;
            }
        }
        
        if (temp_notification_enabled) 
        {
            uint8_t temperature = 20 + (rand() % 11);
            ESP_LOGI(GATTS_TABLE_TAG, "Sending temperature: %d°C", temperature);
            
            esp_ble_gatts_set_attr_value(heart_rate_handle_table[HRS_IDX_CHAR_VAL_TEMP], sizeof(temperature), &temperature);
            esp_ble_gatts_send_indicate(heart_rate_profile_tab[0].gatts_if, heart_rate_profile_tab[0].conn_id, heart_rate_handle_table[HRS_IDX_CHAR_VAL_TEMP], sizeof(temperature), &temperature, false);
        }
    }
    
    ESP_LOGI(GATTS_TABLE_TAG, "Temperature task exiting");
    temp_task_handle = NULL;
    vTaskDelete(NULL);
}

static void gatts_profile_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event) {
        case ESP_GATTS_REG_EVT:{
            esp_err_t set_dev_name_ret = esp_ble_gap_set_device_name(SAMPLE_DEVICE_NAME);
            if (set_dev_name_ret){
                ESP_LOGE(GATTS_TABLE_TAG, "set device name failed, error code = %x", set_dev_name_ret);
            }
            
            esp_ble_adv_data_t adv_data = {
                .set_scan_rsp        = false,
                .include_name        = true,
                .include_txpower     = true,
                .min_interval        = 0x0006,
                .max_interval        = 0x0010,
                .appearance          = 0x00,
                .manufacturer_len    = 0,
                .p_manufacturer_data = NULL, 
                .service_data_len    = 0,
                .p_service_data      = NULL,
                .service_uuid_len    = sizeof(service_uuid),
                .p_service_uuid      = service_uuid,
                .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
            };
            
            esp_ble_adv_data_t scan_rsp_data = {
                .set_scan_rsp        = true,
                .include_name        = true,
                .include_txpower     = true,
                .min_interval        = 0x0006,
                .max_interval        = 0x0010,
                .appearance          = 0x00,
                .manufacturer_len    = 0,
                .p_manufacturer_data = NULL, 
                .service_data_len    = 0,
                .p_service_data      = NULL,
                .service_uuid_len    = sizeof(service_uuid),
                .p_service_uuid      = service_uuid,
                .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
            };
            
            esp_err_t ret = esp_ble_gap_config_adv_data(&adv_data);
            if (ret){
                ESP_LOGE(GATTS_TABLE_TAG, "config adv data failed, error code = %x", ret);
            }
            adv_config_done |= ADV_CONFIG_FLAG;
            ret = esp_ble_gap_config_adv_data(&scan_rsp_data);
            if (ret){
                ESP_LOGE(GATTS_TABLE_TAG, "config scan response data failed, error code = %x", ret);
            }
            adv_config_done |= SCAN_RSP_CONFIG_FLAG;
            esp_err_t create_attr_ret = esp_ble_gatts_create_attr_tab(gatt_db, gatts_if, HRS_IDX_NB, SVC_INST_ID);
            if (create_attr_ret){
                ESP_LOGE(GATTS_TABLE_TAG, "create attr table failed, error code = %x", create_attr_ret);
            }
        }
       	    break;
        case ESP_GATTS_READ_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_READ_EVT");
       	    break;
        case ESP_GATTS_WRITE_EVT:
            if (!param->write.is_prep)
            {
                ESP_LOGI(GATTS_TABLE_TAG, "GATT_WRITE_EVT, handle = %d, value len = %d", param->write.handle, param->write.len);
                ESP_LOG_BUFFER_HEX(GATTS_TABLE_TAG, param->write.value, param->write.len);
                if (heart_rate_handle_table[HRS_IDX_CHAR_VAL_LED] == param->write.handle)
                {
                    uint8_t received = param->write.value[0];
                    ESP_LOGI(GATTS_TABLE_TAG, "Received byte: 0x%02x (%c)", received, received);
                    
                    display_message_t msg;
                    
                    if (received == '1')
                    {
                        msg.mode = DISPLAY_MODE_COMMAND;
                        msg.cmd = CMD_STRAIGHT;
                        ESP_LOGI(GATTS_TABLE_TAG, "Go straight");
                        xQueueSend(display_queue, &msg, 0);
                        reset_display_timeout();
                    }
                    else if (received == '2')
                    {
                        msg.mode = DISPLAY_MODE_COMMAND;
                        msg.cmd = CMD_RIGHT;
                        ESP_LOGI(GATTS_TABLE_TAG, "Turn right");
                        xQueueSend(display_queue, &msg, 0);
                        reset_display_timeout();
                    }
                    else if (received == '3')
                    {
                        msg.mode = DISPLAY_MODE_COMMAND;
                        msg.cmd = CMD_LEFT;
                        ESP_LOGI(GATTS_TABLE_TAG, "Turn left");
                        xQueueSend(display_queue, &msg, 0);
                        reset_display_timeout();
                    }
                    else
                    {
                        char rgb_str[32];
                        if (param->write.len < sizeof(rgb_str)) {
                            memcpy(rgb_str, param->write.value, param->write.len);
                            rgb_str[param->write.len] = '\0';
                            rgb_color_t rgb;
                            if (parse_rgb_data(rgb_str, &rgb)) {
                                msg.mode = DISPLAY_MODE_COLOR;
                                msg.color = rgb;
                                xQueueSend(display_queue, &msg, 0);
                                reset_display_timeout();
                            }
                        }
                    }
                }
                if (heart_rate_handle_table[HRS_IDX_CHAR_CFG_TEMP] == param->write.handle && param->write.len == 2)
                {
                    uint16_t descr_value = param->write.value[1] << 8 | param->write.value[0];
                    if (descr_value == 0x0001)
                    {
                        ESP_LOGI(GATTS_TABLE_TAG, "notify enable");
                        xTaskCreate(temperature_task, "temperature_task", 8192, NULL, 10, &temp_task_handle);
                        temp_notification_enabled = true;
                    }
                    else if (descr_value == 0x0000)
                    {
                        ESP_LOGI(GATTS_TABLE_TAG, "notify/indicate disable ");
                        temp_notification_enabled = false;
                    }
                    else
                    {
                        ESP_LOGE(GATTS_TABLE_TAG, "unknown descr value");
                        ESP_LOG_BUFFER_HEX(GATTS_TABLE_TAG, param->write.value, param->write.len);
                    }
                }
                if (param->write.need_rsp)
                {
                    esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
                }
            }
            else
            {
                example_prepare_write_event_env(gatts_if, &prepare_write_env, param);
            }
      	    break;
        case ESP_GATTS_EXEC_WRITE_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_EXEC_WRITE_EVT");
            example_exec_write_event_env(&prepare_write_env, param);
            break;
        case ESP_GATTS_MTU_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_MTU_EVT, MTU %d", param->mtu.mtu);
            break;
        case ESP_GATTS_CONF_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_CONF_EVT, status = %d, attr_handle %d", param->conf.status, param->conf.handle);
            break;
        case ESP_GATTS_START_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "SERVICE_START_EVT, status %d, service_handle %d", param->start.status, param->start.service_handle);
            break;
        case ESP_GATTS_CONNECT_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_CONNECT_EVT, conn_id = %d", param->connect.conn_id);
            ESP_LOG_BUFFER_HEX(GATTS_TABLE_TAG, param->connect.remote_bda, 6);
            heart_rate_profile_tab[0].conn_id = param->connect.conn_id;
            ble_connected = true;
            display_message_t msg_connect = {.mode = DISPLAY_MODE_IDLE};
            xQueueSend(display_queue, &msg_connect, 0);
            break;
        case ESP_GATTS_DISCONNECT_EVT:
            ESP_LOGI(GATTS_TABLE_TAG, "ESP_GATTS_DISCONNECT_EVT, reason = 0x%x", param->disconnect.reason);
            ble_connected = false;
            if (display_timeout_timer != NULL) {
                xTimerStop(display_timeout_timer, 0);
            }
            display_message_t msg_disconnect = {.mode = DISPLAY_MODE_IDLE};
            xQueueSend(display_queue, &msg_disconnect, 0);
            {
                esp_ble_adv_params_t adv_params = {
                    .adv_int_min         = 0x20,
                    .adv_int_max         = 0x40,
                    .adv_type            = ADV_TYPE_IND,
                    .own_addr_type       = BLE_ADDR_TYPE_PUBLIC,
                    .channel_map         = ADV_CHNL_ALL,
                    .adv_filter_policy   = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
                };
                esp_ble_gap_start_advertising(&adv_params);
            }
            break;
        case ESP_GATTS_CREAT_ATTR_TAB_EVT:{
            if (param->add_attr_tab.status != ESP_GATT_OK){
                ESP_LOGE(GATTS_TABLE_TAG, "create attribute table failed, error code=0x%x", param->add_attr_tab.status);
            }
            else if (param->add_attr_tab.num_handle != HRS_IDX_NB){
                ESP_LOGE(GATTS_TABLE_TAG, "create attribute table abnormally, num_handle (%d) doesn't equal to HRS_IDX_NB(%d)", param->add_attr_tab.num_handle, HRS_IDX_NB);
            }
            else {
                ESP_LOGI(GATTS_TABLE_TAG, "create attribute table successfully, the number handle = %d", param->add_attr_tab.num_handle);
                memcpy(heart_rate_handle_table, param->add_attr_tab.handles, sizeof(heart_rate_handle_table));
                esp_ble_gatts_start_service(heart_rate_handle_table[HRS_IDX_SVC]);
            }
            break;
        }
        default:
            break;
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            adv_config_done &= (~ADV_CONFIG_FLAG);
            if (adv_config_done == 0){
                esp_ble_adv_params_t adv_params = {
                    .adv_int_min         = 0x20,
                    .adv_int_max         = 0x40,
                    .adv_type            = ADV_TYPE_IND,
                    .own_addr_type       = BLE_ADDR_TYPE_PUBLIC,
                    .channel_map         = ADV_CHNL_ALL,
                    .adv_filter_policy   = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
                };
                esp_ble_gap_start_advertising(&adv_params);
            }
            break;
        case ESP_GAP_BLE_SCAN_RSP_DATA_SET_COMPLETE_EVT:
            adv_config_done &= (~SCAN_RSP_CONFIG_FLAG);
            if (adv_config_done == 0){
                esp_ble_adv_params_t adv_params = {
                    .adv_int_min         = 0x20,
                    .adv_int_max         = 0x40,
                    .adv_type            = ADV_TYPE_IND,
                    .own_addr_type       = BLE_ADDR_TYPE_PUBLIC,
                    .channel_map         = ADV_CHNL_ALL,
                    .adv_filter_policy   = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
                };
                esp_ble_gap_start_advertising(&adv_params);
            }
            break;
        case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
            if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
                ESP_LOGE(GATTS_TABLE_TAG, "advertising start failed");
            }else{
                ESP_LOGI(GATTS_TABLE_TAG, "advertising start successfully");
            }
            break;
        default:
            break;
    }
}

static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    if (event == ESP_GATTS_REG_EVT) {
        if (param->reg.status == ESP_GATT_OK) {
            heart_rate_profile_tab[PROFILE_APP_IDX].gatts_if = gatts_if;
        } else {
            ESP_LOGE(GATTS_TABLE_TAG, "reg app failed, app_id %04x, status %d",
                    param->reg.app_id,
                    param->reg.status);
            return;
        }
    }
    do {
        int idx;
        for (idx = 0; idx < PROFILE_NUM; idx++) {
            if (gatts_if == ESP_GATT_IF_NONE || gatts_if == heart_rate_profile_tab[idx].gatts_if) {
                if (heart_rate_profile_tab[idx].gatts_cb) {
                    heart_rate_profile_tab[idx].gatts_cb(event, gatts_if, param);
                }
            }
        }
    } while (0);
}

void ble_init(void)
{
    ESP_LOGI(TAG, "Initializing BLE...");
    
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_err_t ret = esp_bt_controller_init(&bt_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "bt controller init failed: %d", ret);
        return;
    }
    
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "bt controller enable failed: %d", ret);
        return;
    }
    
    ret = esp_bluedroid_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "bluedroid init failed: %d", ret);
        return;
    }
    
    ret = esp_bluedroid_enable();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "bluedroid enable failed: %d", ret);
        return;
    }
    
    ret = esp_ble_gatts_register_callback(gatts_event_handler);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "gatts register callback failed: %d", ret);
        return;
    }
    
    ret = esp_ble_gap_register_callback(gap_event_handler);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "gap register callback failed: %d", ret);
        return;
    }
    
    ret = esp_ble_gatts_app_register(ESP_APP_ID);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "gatts app register failed: %d", ret);
        return;
    }
    
    esp_err_t local_mtu_ret = esp_ble_gatt_set_local_mtu(500);
    if (local_mtu_ret != ESP_OK) {
        ESP_LOGE(TAG, "set local MTU failed: %d", local_mtu_ret);
    }
    
    ble_initialized = true;
    ESP_LOGI(TAG, "BLE initialized - Device Name: %s", SAMPLE_DEVICE_NAME);
}

// ==================== LVGL主循环任务 ====================
static void lvgl_task(void *pvParameters)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10));
        lv_timer_handler();
    }
}

// ==================== 主函数 ====================
void app_main(void)
{
    esp_err_t ret;

    display_queue = xQueueCreate(10, sizeof(display_message_t));
    assert(display_queue != NULL);
    
    display_timeout_timer = xTimerCreate(
        "display_timeout", 
        pdMS_TO_TICKS(COMMAND_TIMEOUT_MS), 
        pdFALSE,
        NULL, 
        display_timeout_callback
    );
    assert(display_timeout_timer != NULL);

    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    lcd_init();
    
    xTaskCreate(lvgl_update_task, "lvgl_update", 4096, NULL, 3, NULL);
    xTaskCreate(lvgl_task, "lvgl_task", 4096, NULL, 5, NULL);
    
    wifi_init_softap();
    
    vTaskDelay(pdMS_TO_TICKS(500));
    
    ble_init();
    
    ESP_LOGI(TAG, "==========================================");
    ESP_LOGI(TAG, "System Ready!");
    ESP_LOGI(TAG, "Screen rotated 180 degrees");
    ESP_LOGI(TAG, "WiFi SSID: %s", EXAMPLE_ESP_WIFI_SSID);
    ESP_LOGI(TAG, "Bluetooth Name: %s", SAMPLE_DEVICE_NAME);
    ESP_LOGI(TAG, "Display timeout: %d seconds", COMMAND_TIMEOUT_MS / 1000);
    ESP_LOGI(TAG, "==========================================");
    ESP_LOGI(TAG, "RGB Color Mode:");
    ESP_LOGI(TAG, "  Send format: R,G,B");
    ESP_LOGI(TAG, "  Examples: 1000,2000,5000 or 255,128,64");
    ESP_LOGI(TAG, "==========================================");
}