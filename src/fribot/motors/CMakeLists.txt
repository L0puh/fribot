set(MOTORS_SRCS 
   motors.c
   balance.c
)

if(IDF_TARGET STREQUAL "esp32c3")
    set(MOTORS_DRIVER_REQUIRES esp_driver_ledc)
    set(MOTORS_DRIVER_DEFINES USE_ESP32C3=1)
else()
    set(MOTORS_DRIVER_REQUIRES esp_driver_mcpwm)
    set(MOTORS_DRIVER_DEFINES "")
endif()


idf_component_register(
     SRCS ${MOTORS_SRCS}
    INCLUDE_DIRS 
        "." 
        "../../include"
    REQUIRES 
        freertos
        esp_driver_gpio
        esp_driver_i2c
        ${MOTORS_DRIVER_REQUIRES}
        imu
)
