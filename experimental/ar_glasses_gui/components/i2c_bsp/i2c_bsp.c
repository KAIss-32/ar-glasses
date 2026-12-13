#include <stdio.h>
#include "i2c_bsp.h"
#include "esp_log.h"

static const char *TAG = "I2C_BSP";

// 不需要 i2c_bus_handle_t，直接使用端口号

void I2C_master_Init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_BSP_SDA_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_io_num = I2C_BSP_SCL_IO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_BSP_CLK_SPEED,
        .clk_flags = 0,
    };

    ESP_ERROR_CHECK(i2c_param_config(I2C_BSP_PORT, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_BSP_PORT, conf.mode, 0, 0, 0));
    
    ESP_LOGI(TAG, "I2C master initialized on SDA=%d, SCL=%d, freq=%dHz", 
             I2C_BSP_SDA_IO, I2C_BSP_SCL_IO, I2C_BSP_CLK_SPEED);
}

esp_err_t I2C_write_reg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t *pbuf = (uint8_t *)malloc(len + 1);
    if (pbuf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for I2C write");
        return ESP_ERR_NO_MEM;
    }
    
    pbuf[0] = reg;
    for (uint8_t i = 0; i < len; i++) {
        pbuf[i + 1] = buf[i];
    }
    
    esp_err_t ret = i2c_master_write_to_device(I2C_BSP_PORT, addr, pbuf, len + 1, pdMS_TO_TICKS(1000));
    free(pbuf);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C write failed: addr=0x%02X, reg=0x%02X, err=%d", addr, reg, ret);
    }
    return ret;
}

esp_err_t I2C_read_reg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    esp_err_t ret = i2c_master_write_read_device(I2C_BSP_PORT, addr, &reg, 1, buf, len, pdMS_TO_TICKS(1000));
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C read failed: addr=0x%02X, reg=0x%02X, err=%d", addr, reg, ret);
    }
    return ret;
}

void i2c_scan(void)
{
    ESP_LOGI(TAG, "Starting I2C bus scan...");
    int devices_found = 0;
    
    for (uint8_t address = 1; address < 127; address++)
    {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (address << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        
        esp_err_t ret = i2c_master_cmd_begin(I2C_BSP_PORT, cmd, pdMS_TO_TICKS(100));
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Found device at address: 0x%02X", address);
            devices_found++;
        }
    }
    
    if (devices_found == 0) {
        ESP_LOGI(TAG, "No I2C devices found");
    } else {
        ESP_LOGI(TAG, "Total I2C devices found: %d", devices_found);
    }
}