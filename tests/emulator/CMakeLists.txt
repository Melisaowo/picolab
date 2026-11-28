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
# Note: firmware_mvp is built separately with Pico SDK toolchain in CI
# The firmware_mvp.elf must be present at tests/emulator/fixtures/firmware_mvp.elf
# (built from tests/emulator/fixtures/firmware_mvp/ using ARM GCC)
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
# Define TEST_SOURCE_DIR for the test
target_compile_definitions(test_emulator_mvp PRIVATE
    TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(NAME emulator_mvp COMMAND test_emulator_mvp)

# RSP Server Test - tests GDB RSP server functionality
# Note: firmware_mvp.elf must be present (built in CI from tests/emulator/fixtures/firmware_mvp/)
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
add_test(NAME emulator_rsp_server COMMAND test_rsp_server)

# GDB client integration test - drives the RSP server with a real gdb binary.
# Needs gdb (or gdb-multiarch) with ARM target support; skips otherwise.
# Uses a bare emulator (no firmware fixture required).
add_executable(test_gdb_client
    test_gdb_client.cpp
)
target_link_libraries(test_gdb_client PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
    Qt6::Network
)
target_include_directories(test_gdb_client PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME emulator_gdb_client COMMAND test_gdb_client)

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

# Minimal synthetic-ELF test - covers the firmware load/run path (the path the
# Emulate menu uses) without needing the Pico SDK fixture. Runs everywhere.
add_executable(test_minimal_elf
    test_minimal_elf.cpp
)
target_link_libraries(test_minimal_elf PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_minimal_elf PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME emulator_minimal_elf COMMAND test_minimal_elf)

# Debug instrumentation tests - use the firmware_mvp.elf fixture when it has
# been built (see tests/emulator/fixtures/firmware_mvp/), skip cleanly otherwise.
foreach(dbg_test test_debug test_i2c_debug test_emulator_mvp_debug)
    add_executable(${dbg_test} ${dbg_test}.cpp)
    target_link_libraries(${dbg_test} PRIVATE
        PicoLabCore
        PicoLabEmulator
        Qt6::Test
        Qt6::Core
    )
    target_include_directories(${dbg_test} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/core
        ${CMAKE_SOURCE_DIR}/src/emulator
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}
    )
    target_compile_definitions(${dbg_test} PRIVATE
        TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    string(REPLACE "test_" "" dbg_name ${dbg_test})
    string(REGEX REPLACE "^emulator_" "" dbg_name ${dbg_name})
    add_test(NAME emulator_${dbg_name} COMMAND ${dbg_test})
endforeach()

# End-to-end generic firmware boot test - runs the real Pico SDK built blink
# fixture (tests/emulator/fixtures/firmware_blink/, built in CI) and requires
# the LED GPIO to toggle. Skips when the fixture is absent.
add_executable(test_firmware_e2e
    test_firmware_e2e.cpp
)
target_link_libraries(test_firmware_e2e PRIVATE
    PicoLabCore
    PicoLabEmulator
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_firmware_e2e PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
target_compile_definitions(test_firmware_e2e PRIVATE
    TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(NAME emulator_firmware_e2e COMMAND test_firmware_e2e)

# End-to-end quadcopter loop test - the spec's 12.7 feedback loop on real SDK
# built firmware (tests/emulator/fixtures/firmware_quad/, same code as the
# IDE's Quadcopter Flight Controller template): physics -> MPU6050 -> firmware
# I2C reads, firmware PWM writes -> EmulatorBridge -> physics motors. The
# example stabilizer must reduce a 14 deg tilt. Skips when the fixture is
# absent.
add_executable(test_quad_loop
    test_quad_loop.cpp
)
target_link_libraries(test_quad_loop PRIVATE
    PicoLabCore
    PicoLabEmulator
    PicoLabSimulation
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_quad_loop PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/emulator
    ${CMAKE_SOURCE_DIR}/src/simulation
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
target_compile_definitions(test_quad_loop PRIVATE
    TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(NAME emulator_quad_loop COMMAND test_quad_loop)