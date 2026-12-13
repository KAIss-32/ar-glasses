#ifndef I2C_BSP_H
#define I2C_BSP_H

#include "driver/i2c.h"

// I2C 端口号
#define I2C_BSP_PORT I2C_NUM_0

// I2C 引脚配置（根据你的硬件修改）
#define I2C_BSP_SCL_IO 48
#define I2C_BSP_SDA_IO 47

// I2C 时钟频率
#define I2C_BSP_CLK_SPEED 400000

/**
 * @brief 初始化 I2C 主机
 */
void I2C_master_Init(void);

/**
 * @brief 向 I2C 设备写入数据（带寄存器地址）
 * @param addr 设备地址（7位）
 * @param reg 寄存器地址
 * @param buf 要写入的数据缓冲区
 * @param len 数据长度
 * @return ESP_OK 成功，其他失败
 */
esp_err_t I2C_write_reg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);

/**
 * @brief 从 I2C 设备读取数据（带寄存器地址）
 * @param addr 设备地址（7位）
 * @param reg 寄存器地址
 * @param buf 接收数据的缓冲区
 * @param len 要读取的数据长度
 * @return ESP_OK 成功，其他失败
 */
esp_err_t I2C_read_reg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);

/**
 * @brief 扫描 I2C 总线上的所有设备
 */
void i2c_scan(void);

#endif /* I2C_BSP_H */