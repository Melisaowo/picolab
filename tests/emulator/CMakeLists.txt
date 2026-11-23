# Emulator Tests

add_executable(test_emulator
    test_emulator.cpp
)
target_link_libraries(test_emulator PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_emulator PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME emulator_emulator COMMAND test_emulator)

# MVP Test - loads real ELF and reads MPU6050 WHO_AM_I
# Note: firmware_mvp is built separately with Pico SDK toolchain
# See build_firmware_mvp.sh for building the firmware
add_executable(test_emulator_mvp
    test_emulator_mvp.cpp
)
target_link_libraries(test_emulator_mvp PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_emulator_mvp PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
# Add test fixture directory
target_include_directories(test_emulator_mvp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
)
# Copy fixture ELF to build directory
add_custom_command(TARGET test_emulator_mvp PRE_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:test_emulator_mvp>/fixtures
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/minimal.elf $<TARGET_FILE_DIR:test_emulator_mvp>/fixtures/minimal.elf
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_BINARY_DIR}/bin/fixtures/firmware_mvp.elf $<TARGET_FILE_DIR:test_emulator_mvp>/fixtures/firmware_mvp.elf
)
add_test(NAME emulator_mvp COMMAND test_emulator_mvp)

# RSP Server Test - tests GDB RSP server functionality
add_executable(test_rsp_server
    test_rsp_server.cpp
)
target_link_libraries(test_rsp_server PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
    Qt6::Network
)
target_include_directories(test_rsp_server PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
# Add test fixture directory
target_include_directories(test_rsp_server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
)
# Copy fixture ELF to build directory
add_custom_command(TARGET test_rsp_server PRE_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:test_rsp_server>/fixtures
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/minimal.elf $<TARGET_FILE_DIR:test_rsp_server>/fixtures/minimal.elf
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_BINARY_DIR}/bin/fixtures/firmware_mvp.elf $<TARGET_FILE_DIR:test_rsp_server>/fixtures/firmware_mvp.elf
)
add_test(NAME emulator_rsp_server COMMAND test_rsp_server)

# Circuit Binding Test - tests EmulatorBinding integration with circuit.json (requires GUI/QGraphicsItem)
add_executable(test_circuit_binding
    test_circuit_binding.cpp
)
target_link_libraries(test_circuit_binding PRIVATE
    PicoLabCore
    PicoLabCircuit
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
)
target_include_directories(test_circuit_binding PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src/circuit
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
# Copy test circuit.json to build directory
add_custom_command(TARGET test_circuit_binding PRE_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:test_circuit_binding>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/test_circuit.json $<TARGET_FILE_DIR:test_circuit_binding>/test_circuit.json
)
add_test(NAME emulator_circuit_binding COMMAND test_circuit_binding)

# Circuit Binding Simple Test - tests EmulatorBinding without GUI components
add_executable(test_circuit_binding_simple
    test_circuit_binding_simple.cpp
)
target_link_libraries(test_circuit_binding_simple PRIVATE
    PicoLabCore
    PicoLabCircuit
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_circuit_binding_simple PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src/circuit
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
# Copy test circuit.json to build directory
add_custom_command(TARGET test_circuit_binding_simple PRE_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:test_circuit_binding_simple>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/test_circuit.json $<TARGET_FILE_DIR:test_circuit_binding_simple>/test_circuit.json
)
# Define TEST_SOURCE_DIR for the test
target_compile_definitions(test_circuit_binding_simple PRIVATE
    TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(NAME emulator_circuit_binding_simple COMMAND test_circuit_binding_simple)