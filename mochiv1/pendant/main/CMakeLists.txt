idf_component_register(
    SRCS "main.c" "board_power.c" "rtc.c" "ble.c"
    INCLUDE_DIRS "."
    REQUIRES moshi_shared esp_driver_gpio esp_driver_ledc esp_adc nvs_flash bt esp_driver_spi esp_driver_i2c esp_lcd
)
