# Firmware MVP build using Pico SDK

cmake_minimum_required(VERSION 3.13)

# This CMakeLists.txt is designed to be included from the main project
# or built standalone with PICO_SDK_PATH set via environment variable

if(NOT DEFINED PICO_SDK_PATH)
    message(FATAL_ERROR "PICO_SDK_PATH must be set. See https://github.com/raspberrypi/pico-sdk")
endif()

# Include Pico SDK
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(firmware_mvp C CXX ASM)

pico_sdk_init()

# Create executable
add_executable(firmware_mvp
    firmware_mvp.c
)

# Link with Pico SDK libraries
target_link_libraries(firmware_mvp PRIVATE
    pico_stdlib
    hardware_i2c
    hardware_gpio
)

# Set linker script for RP2040 default memory map
pico_set_linker_script(firmware_mvp ${PICO_SDK_PATH}/src/rp2040/pico_platform/memmap_default.ld)

# Compiler flags for Cortex-M0+
target_compile_options(firmware_mvp PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -O2
)

# Output as ELF
set_target_properties(firmware_mvp PROPERTIES
    SUFFIX ".elf"
)