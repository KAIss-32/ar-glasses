# Smart-Delivery-AR-System

一套面向即时配送场景的软硬件协同系统，由**骑手端 AR 智能眼镜**、**外卖箱 LED 订单指示夹**和**商家端串口屏控制器**三部分固件组成，三个终端均基于 **ESP32-S3** 与 **ESP-IDF** 开发。

## 为什么要做这个系统

外卖配送过程里有两个动作最耗费精力：

1. **取餐和送餐时找袋子慢**：高峰期保温箱或取餐架上挂满餐袋，骑手要逐个翻看纸质小票核对单号，光线暗或者赶时间时很容易拿错。
2. **骑行途中频繁低头看手机**：导航路线和订单状态全挤在手机屏幕上，骑手在车流里低头看屏幕存在安全隐患。

我们的做法是把原本堆在手机屏幕上的信息拆解到三个物理节点上，让视觉提示和实物直接对应。

## 设计思路与工程亮点

* **用“光电同色匹配”替代翻看纸质小票**
  商家在串口屏上点击出餐后，控制器按内置 6 色高对比度调色板为订单分配颜色，同步点亮餐袋上的 WS2812B 订单指示夹，并在骑手 AR 眼镜上全屏铺开同色背景。骑手看一眼颜色就能锁定对应餐袋，省去逐单核对小票的时间。
* **AR 眼镜端坚持轻量化界面，把信息留在余光里**
  骑行场景下复杂的 UI 会遮挡视线。我们在 AR 眼镜端用 LVGL 构建界面，把导航指令精简为直行（`'1'`）、右转（`'2'`）、左转（`'3'`）三个高对比度方向箭头（预编译为 C 数组直接烧录），全屏色块显示 10 秒后自动退回 `System Ready` 待机界面，保证低功耗与平视安全性。
* **统一 ESP32-S3 平台与双模通信架构**
  三端全部围绕 ESP32-S3 构建，兼顾算力、无线协议栈统一与 BOM 成本。眼镜端同时运行 BLE GATT 服务端（接收手机导航指令）与 Wi-Fi SoftAP + TCP 服务端（接收订单 RGB 色值），在代码层修正了 13-bit 转 8-bit 色彩映射时的绿通道溢出问题，确保颜色还原准确。

## 演示效果

> 将从设计文档或 PPT 导出的演示图片放入 `docs/images/` 目录后，取消下方注释即可在仓库主页直接渲染：

## 演示效果

### 1. 硬件实物与光路设计
![AR智能眼镜实物与显示效果](docs/images/01_hardware_and_design/01_ar_glasses_overview.png)
![AR显示光路设计](docs/images/01_hardware_and_design/04_ar_optical_path_design.jpg)
![多光电订单夹挂载实拍](docs/images/01_hardware_and_design/05_order_clips_on_bags.png)
![订单夹原理图与PCB布线](docs/images/01_hardware_and_design/06_order_clip_schematic_pcb.png)

### 2. 同色光定位原理与通信流程
![同色光技术定位原理](docs/images/02_principles_and_architecture/08_same_color_positioning_principle.png)
![WiFi双通道通信工作流程](docs/images/02_principles_and_architecture/09_wifi_workflow_flowchart.png)

### 3. 功能实测与棱镜显示效果
![同色光镜片视角实拍（暗标锁定）](docs/images/03_demos_and_software/13_same_color_lens_real_test.png)
![手机APP与棱镜导航演示](docs/images/03_demos_and_software/14_app_and_prism_navigation.png)
![三方向导航箭头棱镜实拍](docs/images/03_demos_and_software/15_navigation_arrows_3dir.png)

## 硬件引脚与外设配置（已核对源码）

### 1. 骑手端 AR 智能眼镜 (`firmware/ar_glasses`)
* **主控配置**：ESP32-S3（16 MB Flash / Octal 80 MHz PSRAM / 240 MHz）
* **显示模组**：240×240 SPI 彩屏（主固件为 `SH8601` 驱动，实验分支 `ar_glasses_gui` 为 `ST7789` 驱动，显存 Y 轴偏移 `+80`）
* **板载集成外设**：`QMI8658` 六轴 IMU、触摸驱动、SD 卡驱动（位于 `components/`）

| 信号名称 | GPIO 引脚 | 功能说明 |
| :--- | :--- | :--- |
| `LCD_MOSI` | `GPIO 41` | SPI2 数据输出 |
| `LCD_CLK` | `GPIO 40` | SPI2 时钟信号 |
| `LCD_CS` | `GPIO 39` | 屏幕片选 |
| `LCD_RST` | `GPIO 42` | 屏幕硬件复位 |
| `LCD_DC` | `GPIO 38` | 数据/命令切换 |
| `LCD_BL` | `GPIO 4` | 屏幕背光控制 |
| `LED_STATUS` | `GPIO 5` | 板载状态指示灯 (`led.c`) |

### 2. 外卖箱 LED 订单指示夹 (`firmware/led_order_clip`)
* **主控配置**：ESP32-S3（8 MB Flash / 240 MHz）

| 信号名称 | GPIO 引脚 | 功能说明 |
| :--- | :--- | :--- |
| `LED_STRIP_GPIO` | `GPIO 48` | RMT 驱动 12 颗 `WS2812B` RGB 灯珠（上电青色闪烁提示就绪） |

### 3. 商家端串口屏控制器 (`firmware/merchant_serial_screen`)
* **主控配置**：ESP32-S3（8 MB Flash / 240 MHz）
* **串口参数**：`UART_NUM_1`，波特率 `115200 bps`（8N1，帧尾 `0xFF 0xFF 0xFF`，适配陶晶驰 / Nextion 串口屏）

| 信号名称 | GPIO 引脚 | 功能说明 |
| :--- | :--- | :--- |
| `HMI_UART_TX_PIN` | `GPIO 17` | 串口发送（连接串口屏 RX） |
| `HMI_UART_RX_PIN` | `GPIO 18` | 串口接收（连接串口屏 TX） |

## 通信协议

* **BLE GATT 通道（导航与灯色同步）**
  * **AR 眼镜广播名**：`ALIENTEK` ｜ **订单夹广播名**：`Delivery-LED-Clip`
  * **Service UUID**：`0x00FF` ｜ **Characteristic UUID**：`0xFF01`（Write / Read / Notify）
  * **转向指令**：写入单字节 `'1'` 显示直行箭头（`arrow_up`），`'2'` 显示右转箭头（`arrow_right`），`'3'` 显示左转箭头（`arrow_left`）。
* **Wi-Fi SoftAP + TCP 通道（订单同色识别）**
  * AR 眼镜自建热点 `sc2`（密码 `66666666`，网关 IP `192.168.4.1`），监听 TCP `8888` 端口。
  * 接收 `"R,G,B"` 字符串（兼容 8-bit `0~255` 与 13-bit `0~8191` 格式并做 `gamma = 0.35` 提亮），全屏铺满对应订单色块。

## 仓库目录结构

```text
Smart-Delivery-AR-System/
├── README.md                          # 项目说明、硬件引脚定义与通信协议
├── .gitignore                         # 忽略 build/、managed_components/ 等编译缓存
├── firmware/
│   ├── ar_glasses/                    # [主固件] 骑手端 AR 智能眼镜 (SH8601 + LVGL + BLE + Wi-Fi)
│   │   ├── CMakeLists.txt
│   │   ├── partitions.csv
│   │   ├── sdkconfig.defaults
│   │   ├── components/                # 屏幕、QMI8658、Touch、SD卡、LED、LVGL 驱动组件
│   │   └── main/
│   │       ├── main.c                 # BLE GATT + Wi-Fi TCP 双模服务与渲染主循环
│   │       ├── gatts_table_creat_demo.h
│   │       ├── led.c / led.h
│   │       ├── lv_conf.h
│   │       ├── idf_component.yml
│   │       └── images/                # 导航箭头位图 (arrow_up / arrow_left / arrow_right)
│   ├── led_order_clip/                # [外设固件] 外卖箱 LED 订单指示夹 (WS2812B + BLE GATT)
│   │   ├── CMakeLists.txt
│   │   ├── partitions.csv
│   │   ├── sdkconfig.defaults
│   │   └── main/
│   │       ├── CMakeLists.txt
│   │       ├── idf_component.yml
│   │       └── main.c
│   └── merchant_serial_screen/        # [商家端固件] 商家出餐串口屏交互控制器 (UART1 + 颜色分配)
│       ├── CMakeLists.txt
│       ├── partitions.csv
│       ├── sdkconfig.defaults
│       └── main/
│           ├── CMakeLists.txt
│           └── main.c
└── experimental/
    └── ar_glasses_gui/                # [实验分支] ST7789 + GUI Guider 模块化重构版