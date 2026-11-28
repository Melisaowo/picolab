# Editor Tests

find_package(Qt6 COMPONENTS Widgets Test REQUIRED)

# Basic autocomplete + formatting (spec 10.1)
add_executable(test_editor_extras
    test_editor_extras.cpp
)
target_link_libraries(test_editor_extras PRIVATE
    PicoLabEditor
    PicoLabCore
    Qt6::Widgets
    Qt6::Test
)
target_include_directories(test_editor_extras PRIVATE
    ${CMAKE_SOURCE_DIR}/src/editor
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME editor_extras COMMAND test_editor_extras)
set_tests_properties(editor_extras PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
