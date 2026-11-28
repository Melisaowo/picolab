# PicoLab Simulation Module - Physics engine for drone simulation

add_library(PicoLabSimulation STATIC
    physics_engine.cpp
    visualization.cpp
    mavlink_interface.cpp
    firmware_interface.cpp
    emulator_bridge.cpp
    imu_bridge.cpp
    battery_bridge.cpp
)

target_link_libraries(PicoLabSimulation PUBLIC
    PicoLabCore
    PicoLabCircuit
    PicoLabEmulator
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::OpenGLWidgets
    Qt6::Svg
)

target_include_directories(PicoLabSimulation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/circuit
    ${CMAKE_SOURCE_DIR}/src/circuit/components
)

target_compile_features(PicoLabSimulation PUBLIC cxx_std_20)

# Install headers
install(FILES
    physics_engine.h
    visualization.h
    mavlink_interface.h
    firmware_interface.h
    imu_bridge.h
    battery_bridge.h
    DESTINATION include/picolab/simulation
)

# Add tests
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()