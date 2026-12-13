#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "lvgl.h"
#include "gui_guider.h"
#include "app_bsp.h"

static const char *TAG = "app_bsp";
lv_ui guider_ui;

void example_rgb_port_task(void *arg)
{
    lv_ui *ui = (lv_ui *)arg;
    
    ESP_LOGI(TAG, "Starting animation...");

    lv_obj_add_flag(ui->screen_cont_2, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui->screen_cont_1, LV_OBJ_FLAG_HIDDEN);

    vTaskDelay(pdMS_TO_TICKS(1500));
    
    lv_obj_clear_flag(ui->screen_cont_2, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->screen_cont_1, LV_OBJ_FLAG_HIDDEN);
    
    ESP_LOGI(TAG, "Animation finished");
    vTaskDelete(NULL);
}

void app_Init(void)
{
    ESP_LOGI(TAG, "Initializing UI...");
    setup_ui(&guider_ui);
    xTaskCreate(example_rgb_port_task, "rgb_anim_task", 3 * 1024, &guider_ui, 2, NULL);
    ESP_LOGI(TAG, "UI initialization complete");
}