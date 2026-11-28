# Build Tests

add_executable(test_build
    test_build.cpp
)
target_link_libraries(test_build PRIVATE
    PicoLabCore
    PicoLabProject
    PicoLabBuild
    Qt6::Test
    Qt6::Core
    Qt6::Widgets
)
target_include_directories(test_build PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/project
    ${CMAKE_SOURCE_DIR}/src/build
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME build_build COMMAND test_build)