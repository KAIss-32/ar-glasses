# 光引驰途 · 智能外卖骑手 AR 辅助配送系统 (Smart-Delivery-AR-System)

基于 **ESP32-S3 + LVGL + BLE GATT + Wi-Fi TCP** 的多端协同智能配送辅助系统，包含骑手端 AR 导航/取餐眼镜、外卖箱 LED 颜色指示夹以及商家端串口屏交互终端。

---

## 系统架构与仓库目录结构

```text
Smart-Delivery-AR-System/
├── README.md                          # 项目说明、硬件架构与编译烧录指南
├── .gitignore                         # ESP-IDF / CMake / IDE 构建产物忽略规则
├── firmware/
│   ├── ar_glasses/                    # [主固件] 骑手端 AR 智能眼镜 (ESP32-S3 + AMOLED/LCD + LVGL + BLE + Wi-Fi)
│   │   ├── CMakeLists.txt
│   │   ├── partitions.csv
│   │   ├── sdkconfig.defaults
│   │   ├── components/                # BSP 驱动层 (LCD/SH8601、QMI8658 IMU、Touch、SD卡、LED、LVGL、UI)
│   │   └── main/
│   │       ├── main.c                 # 双模通信 (BLE GATT Server + Wi-Fi TCP Server) 与 LVGL 渲染主循环
│   │       ├── gatts_table_creat_demo.h
│   │       ├── led.c / led.h          # 状态指示灯驱动
│   │       ├── lv_conf.h
│   │       ├── idf_component.yml
│   │       └── images/                # 导航方向箭头位图资源 (直行 / 左转 / 右转)
│   ├── led_order_clip/                # [外设固件] 外卖箱/餐袋 LED 订单指示夹 (ESP32-S3 + WS2812B RMT + BLE)
│   │   ├── CMakeLists.txt
│   │   ├── partitions.csv
│   │   ├── sdkconfig.defaults
│   │   └── main/
│   │       ├── CMakeLists.txt
│   │       ├── idf_component.yml
│   │       └── main.c                 # WS2812B 灯带控制与 BLE GATT 颜色同步服务
│   └── merchant_serial_screen/        # [商家端固件] 商家出餐串口屏交互控制器 (UART HMI + 订单颜色分配)
│       ├── CMakeLists.txt
│       ├── partitions.csv
│       ├── sdkconfig.defaults
│       └── main/
│           ├── CMakeLists.txt
│           └── main.c                 # 陶晶驰/Nextion 串口屏指令解析与订单灯色联动
└── experimental/
    └── ar_glasses_gui/                # [实验分支] 多组件模块化重构版 AR 眼镜 UI 工程
```

---

## 核心功能与通信协议

1. **双模无线控制（BLE GATT + Wi-Fi TCP）**
   - **BLE GATT 服务**：Service UUID `0x00FF`，Characteristic UUID `0xFF01`（支持 Write / Read / Notify）。
   - **Wi-Fi TCP Server**：默认监听端口 `8080`，支持手机 App 或边缘网关下发导航与订单识别指令。
2. **指令集协议**
   - `'1'`：直行导航箭头 (`arrow_up`)
   - `'2'`：右转导航箭头 (`arrow_right`)
   - `'3'`：左转导航箭头 (`arrow_left`)
   - `"R,G,B"`：全屏订单识别色块模式（兼容 8-bit `0~255` 与 13-bit PWM `0~8191` 两种格式，与餐箱 LED 指示夹颜色一一对应，实现「一眼辨餐」）。

---

## 快速编译与烧录 (ESP-IDF v5.x)

以 `firmware/ar_glasses` 为例：

```bash
cd firmware/ar_glasses
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

> **提示**：首次编译 `experimental/ar_glasses_gui` 前，请在 `experimental/ar_glasses_gui/main/main.c` 中将 `WIFI_SSID` 和 `WIFI_PASSWORD` 修改为实际热点配置。

---

## 关键修复记录

- **修复 AR 眼镜全屏色块显示绿通道溢出问题** (`firmware/ar_glasses/main/main.c`)：移除了 13-bit 转 8-bit RGB 映射时绿色通道多余的 `+ 200` 偏移量，恢复精准色彩还原。
- **敏感配置脱敏** (`experimental/ar_glasses_gui/main/main.c`)：将默认 Wi-Fi 凭证替换为占位符，防止提交敏感热点信息。
- **工程结构规范化**：剥离 `build/`、`managed_components/` 与冗余文档缓存，补全各子系统独立 `CMakeLists.txt` 与分区表配置。
