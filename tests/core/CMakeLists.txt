# Core Tests

add_executable(test_config
    test_config.cpp
)
target_link_libraries(test_config PRIVATE
    PicoLabCore
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_config PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME core_config COMMAND test_config)

add_executable(test_utils
    test_utils.cpp
)
target_link_libraries(test_utils PRIVATE
    PicoLabCore
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_utils PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME core_utils COMMAND test_utils)

add_executable(test_logger
    test_logger.cpp
)
target_link_libraries(test_logger PRIVATE
    PicoLabCore
    Qt6::Test
    Qt6::Core
)
target_include_directories(test_logger PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}
)
add_test(NAME core_logger COMMAND test_logger)