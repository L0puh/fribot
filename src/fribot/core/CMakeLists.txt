set(CORE_SRCS 
    blink.c
    entry.c
    console.c
)

idf_component_register(
    SRCS ${CORE_SRCS}
    INCLUDE_DIRS 
        "." 
        "../../include"
        "../imu/"
    REQUIRES 
        freertos
        esp_driver_gpio
        esp_driver_i2c
        imu
        motors
        rx
        nvs_flash
        esp_timer
)
