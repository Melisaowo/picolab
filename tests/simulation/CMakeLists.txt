# PicoLab Simulation Tests

add_executable(test_physics_engine
    test_physics_engine.cpp
)

target_link_libraries(test_physics_engine PRIVATE
    PicoLabSimulation
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_physics_engine PRIVATE cxx_std_20)

add_test(NAME test_physics_engine COMMAND test_physics_engine)

set_tests_properties(test_physics_engine PROPERTIES TIMEOUT 60)

add_executable(test_emulator_bridge
    test_emulator_bridge.cpp
)

target_link_libraries(test_emulator_bridge PRIVATE
    PicoLabSimulation
    PicoLabEmulator
    PicoLabCore
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_emulator_bridge PRIVATE cxx_std_20)

add_test(NAME test_emulator_bridge COMMAND test_emulator_bridge)

set_tests_properties(test_emulator_bridge PROPERTIES TIMEOUT 60)

add_executable(test_visualization
    test_visualization.cpp
)

target_link_libraries(test_visualization PRIVATE
    PicoLabSimulation
    Qt6::Test
    Qt6::Core
    Qt6::OpenGLWidgets
    Qt6::Widgets
    Qt6::Gui
)

target_compile_features(test_visualization PRIVATE cxx_std_20)

add_test(NAME test_visualization COMMAND test_visualization)

set_tests_properties(test_visualization PROPERTIES TIMEOUT 60)

add_executable(test_mavlink
    test_mavlink.cpp
)

target_link_libraries(test_mavlink PRIVATE
    PicoLabSimulation
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_mavlink PRIVATE cxx_std_20)

add_test(NAME test_mavlink COMMAND test_mavlink)

set_tests_properties(test_mavlink PROPERTIES TIMEOUT 60)

add_executable(test_firmware
    test_firmware.cpp
)

target_link_libraries(test_firmware PRIVATE
    PicoLabSimulation
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_firmware PRIVATE cxx_std_20)

add_test(NAME test_firmware COMMAND test_firmware)

set_tests_properties(test_firmware PROPERTIES TIMEOUT 60)

add_executable(test_imu_bridge
    test_imu_bridge.cpp
)

target_link_libraries(test_imu_bridge PRIVATE
    PicoLabSimulation
    PicoLabCircuit
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_imu_bridge PRIVATE cxx_std_20)

add_test(NAME test_imu_bridge COMMAND test_imu_bridge)

set_tests_properties(test_imu_bridge PROPERTIES TIMEOUT 60)

add_executable(test_battery_bridge
    test_battery_bridge.cpp
)

target_link_libraries(test_battery_bridge PRIVATE
    PicoLabSimulation
    PicoLabCircuit
    Qt6::Test
    Qt6::Core
)

target_compile_features(test_battery_bridge PRIVATE cxx_std_20)

add_test(NAME test_battery_bridge COMMAND test_battery_bridge)

set_tests_properties(test_battery_bridge PROPERTIES TIMEOUT 60)