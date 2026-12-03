cmake_minimum_required(VERSION 3.13)
if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(pico_quadcopter C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(pico_quadcopter main.c elrs.c)
target_link_libraries(pico_quadcopter PRIVATE pico_stdlib hardware_i2c
    hardware_pwm hardware_uart hardware_clocks hardware_sync hardware_watchdog m)
pico_add_extra_outputs(pico_quadcopter)
