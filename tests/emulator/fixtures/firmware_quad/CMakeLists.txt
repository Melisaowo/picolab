# Quadcopter flight-controller firmware fixture built with the Pico SDK.
# Mirrors the IDE's "Quadcopter Flight Controller" template - exercises the
# full spec loop: firmware MPU6050 reads (I2C) and PWM motor outputs through
# the EmulatorBridge into the physics engine. See ../../test_quad_loop.cpp.

cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED PICO_SDK_PATH)
    message(FATAL_ERROR "PICO_SDK_PATH must be set. See https://github.com/raspberrypi/pico-sdk")
endif()

# Include Pico SDK
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(firmware_quad C CXX ASM)

pico_sdk_init()

# Create executable
add_executable(firmware_quad
    quadcopter.c
)

# Link with Pico SDK libraries
target_link_libraries(firmware_quad PRIVATE
    pico_stdlib
    hardware_gpio
    hardware_i2c
    hardware_pwm
    m
)
# Match the IDE template's compiler math routines.
pico_set_float_implementation(firmware_quad compiler)
pico_set_double_implementation(firmware_quad compiler)

# Set linker script for RP2040 default memory map
pico_set_linker_script(firmware_quad ${PICO_SDK_PATH}/src/rp2040/pico_platform/memmap_default.ld)

# Compiler flags for Cortex-M0+
target_compile_options(firmware_quad PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -O2
)

# Output as ELF
set_target_properties(firmware_quad PROPERTIES
    SUFFIX ".elf"
)
