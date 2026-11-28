# Blink firmware fixture built with the Pico SDK - exercises the generic
# firmware boot path (reset handler -> runtime_init) in the emulator.
# See ../../test_firmware_e2e.cpp for the test that runs it.

cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED PICO_SDK_PATH)
    message(FATAL_ERROR "PICO_SDK_PATH must be set. See https://github.com/raspberrypi/pico-sdk")
endif()

# Include Pico SDK
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(firmware_blink C CXX ASM)

pico_sdk_init()

# Create executable
add_executable(firmware_blink
    firmware_blink.c
)

# Link with Pico SDK libraries
target_link_libraries(firmware_blink PRIVATE
    pico_stdlib
    hardware_gpio
)

# Set linker script for RP2040 default memory map
pico_set_linker_script(firmware_blink ${PICO_SDK_PATH}/src/rp2040/pico_platform/memmap_default.ld)

# Compiler flags for Cortex-M0+
target_compile_options(firmware_blink PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -O2
)

# Output as ELF
set_target_properties(firmware_blink PROPERTIES
    SUFFIX ".elf"
)
