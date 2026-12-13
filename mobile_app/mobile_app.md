# 移动端导航监听与 BLE 透传原型 (`mobile_app`)

本目录为 **Smart-Delivery-AR-System** 的手机端辅助应用源码，基于 **MIT App Inventor** 开发，定位为**蓝牙协议联调与导航指令转发原型**。

应用在 Android 后台实时监听导航 App 的状态栏通知，提取转向关键字后通过 **BLE GATT** 透传至骑手端 AR 眼镜（ESP32-S3），驱动棱镜屏幕显示对应的方向箭头，实现骑行场景下的免低头导航指引。

## 核心数据链路与通信协议

```text
高德地图状态栏通知 (com.autonavi.minimap)
       │  TaifunNotificationListener 捕获 title / text
       ▼
关键词解析 ("直行" / "右转" / "左转")
       │  BluetoothLE WriteStrings (utf16 = false)
       ▼
AR 眼镜 BLE GATT 服务端 (设备名: ALIENTEK)
  ├── Service UUID:        000000ff-0000-1000-8000-00805f9b34fb (0x00FF)
  └── Characteristic UUID: 0000ff01-0000-1000-8000-00805f9b34fb (0xFF01)