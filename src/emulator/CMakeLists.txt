# PicoLab Emulator Module

set(EMULATOR_SOURCES
    emulator.cpp
    cortex_m0plus.cpp
    simple_memory.cpp
    elf_loader.cpp
    peripherals/i2c.cpp
    peripherals/i2c_bus.cpp
    peripherals/clocks.cpp
    peripherals/resets.cpp
    peripherals/gpio.cpp
    peripherals/timer.cpp
    peripherals/uart.cpp
    peripherals/spi.cpp
    peripherals/adc.cpp
    peripherals/pwm.cpp
    peripherals/dma.cpp
    devices/mpu6050.cpp
    gdb/rsp_server.cpp
)

set(EMULATOR_HEADERS
    emulator.h
    cpu.h
    cpu/cortex_m0plus.h
    memory.h
    elf_loader.h
    peripherals/gpio.h
    peripherals/timer.h
    peripherals/clocks.h
    peripherals/resets.h
    peripherals/i2c.h
    peripherals/i2c_bus.h
    peripherals/uart.h
    peripherals/spi.h
    peripherals/adc.h
    peripherals/pwm.h
    peripherals/dma.h
    devices/mpu6050.h
    gdb/rsp_server.h
)

# Enable AUTOMOC for QObject classes
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

add_library(PicoLabEmulator STATIC ${EMULATOR_SOURCES} ${EMULATOR_HEADERS})

target_link_libraries(PicoLabEmulator PUBLIC
    PicoLabCore
    Qt6::Core
    Qt6::Network
)

target_include_directories(PicoLabEmulator PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/peripherals
    ${CMAKE_CURRENT_SOURCE_DIR}/devices
    ${CMAKE_CURRENT_SOURCE_DIR}/cpu
)