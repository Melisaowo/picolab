cmake_minimum_required(VERSION 3.20)
project(PicoLab
    VERSION 1.5.1
    LANGUAGES CXX C
    DESCRIPTION "Professional desktop development environment for Raspberry Pi Pico and RP2040"
)

# Set C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set C standard for firmware
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Build configuration
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Use Ninja generator if available
if(NOT CMAKE_GENERATOR STREQUAL "Ninja")
    message(STATUS "Consider using Ninja generator: cmake -G Ninja ...")
endif()

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Qt 6 configuration
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Widgets
    Gui
    OpenGL
    OpenGLWidgets
    Svg
    Quick
    Qml
    Core5Compat
)

# Qt6 tools
find_package(Qt6 6.8 REQUIRED COMPONENTS Tools)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wshadow
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wnull-dereference
        -Wdouble-promotion
        -Wformat=2
        -Wno-unused-parameter
        -Wno-missing-field-initializers
    )
endif()

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
endif()

# Subdirectories
add_subdirectory(resources)
add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Installation
install(TARGETS PicoLab
    RUNTIME DESTINATION bin
)
install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION share/doc/picolab)
install(DIRECTORY resources/licenses/ DESTINATION share/doc/picolab/licenses)

install(DIRECTORY resources/
    DESTINATION share/picolab
    FILES_MATCHING PATTERN "*.qml" PATTERN "*.json" PATTERN "*.png" PATTERN "*.svg"
)

# CPack configuration for packaging
set(CPACK_PACKAGE_NAME "PicoLab")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Professional desktop development environment for Raspberry Pi Pico")
set(CPACK_PACKAGE_VENDOR "PicoLab Project")
set(CPACK_GENERATOR "DEB;TGZ")
include(CPack)

# Print configuration summary
message(STATUS "=== PicoLab Configuration ===")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Qt version: ${Qt6_VERSION}")
message(STATUS "=============================")
