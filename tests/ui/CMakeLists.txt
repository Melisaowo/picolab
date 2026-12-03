# PicoLab UI Tests

# UI wiring tests run headless (the test main() selects the offscreen platform)

find_package(Qt6 COMPONENTS Widgets Test REQUIRED)

add_executable(test_debug_wiring
    test_debug_wiring.cpp
)
target_link_libraries(test_debug_wiring PRIVATE
    PicoLabUI
    PicoLabCore
    Qt6::Widgets
    Qt6::Test
)
target_include_directories(test_debug_wiring PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ui
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME ui_debug_wiring COMMAND test_debug_wiring)
set_tests_properties(ui_debug_wiring PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_theme
    test_theme.cpp
)
target_link_libraries(test_theme PRIVATE
    PicoLabUI
    PicoLabCore
    Qt6::Widgets
    Qt6::Test
)
target_include_directories(test_theme PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ui
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME ui_theme COMMAND test_theme)
set_tests_properties(ui_theme PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_flight_sim
    test_flight_sim.cpp
)
target_link_libraries(test_flight_sim PRIVATE
    PicoLabUI
    PicoLabCore
    PicoLabSimulation
    Qt6::Widgets
    Qt6::Test
)
target_include_directories(test_flight_sim PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ui
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME ui_flight_sim COMMAND test_flight_sim)
set_tests_properties(ui_flight_sim PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(test_wizard_flow
    test_wizard_flow.cpp
)
target_link_libraries(test_wizard_flow PRIVATE
    PicoLabUI
    PicoLabCore
    Qt6::Widgets
    Qt6::Test
)
target_include_directories(test_wizard_flow PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ui
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME ui_wizard_flow COMMAND test_wizard_flow)
set_tests_properties(ui_wizard_flow PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 120
)
