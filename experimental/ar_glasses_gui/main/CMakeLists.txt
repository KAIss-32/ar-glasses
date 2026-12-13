idf_component_register(SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES 
        led
        ble_gatt
        app_bsp
        esp_wifi_bsp
        i2c_bsp
        lvgl
        sd_card_bsp
        ui_bsp
        user_app
)