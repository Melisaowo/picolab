cmake_minimum_required(VERSION 3.18)
if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
set(PICO_BOARD pico_w CACHE STRING "Pico W board")
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(pico_w_quadcopter C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/flight/main.c")
    set(FLIGHT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/flight")
else()
    set(FLIGHT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../pico-quadcopter")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS index.html)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/index.html" CONTROL_PAGE HEX)
string(HEX "HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nContent-Security-Policy: default-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'\r\n\r\n" CONTROL_HEADER)
string(APPEND CONTROL_HEADER "${CONTROL_PAGE}")
string(REGEX REPLACE "(..)" "0x\\1," CONTROL_PAGE "${CONTROL_HEADER}")
configure_file(quad_fsdata.inc.in quad_fsdata.inc @ONLY)

add_executable(pico_w_quadcopter "${FLIGHT_DIR}/main.c" wifi.c dhcpserver/dhcpserver.c)
target_include_directories(pico_w_quadcopter PRIVATE
    "${FLIGHT_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(pico_w_quadcopter PRIVATE pico_stdlib hardware_i2c hardware_pwm
    hardware_clocks hardware_sync hardware_watchdog pico_cyw43_arch_lwip_poll pico_lwip_http m)
pico_add_extra_outputs(pico_w_quadcopter)
