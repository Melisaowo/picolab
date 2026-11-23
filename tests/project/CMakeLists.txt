# Project Tests

add_executable(test_project
    test_project.cpp
)
target_link_libraries(test_project PRIVATE
    PicoLabCore
    PicoLabProject
    Qt6::Test
    Qt6::Core
    Qt6::Widgets
)
target_include_directories(test_project PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/project
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME project_project COMMAND test_project)