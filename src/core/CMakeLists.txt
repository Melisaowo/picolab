# PicoLab Core Library

set(CORE_SOURCES
    config.cpp
    logger.cpp
    utils.cpp
    paths.cpp
    version.cpp
)

set(CORE_HEADERS
    config.h
    logger.h
    utils.h
    paths.h
    version.h
)

add_library(PicoLabCore STATIC ${CORE_SOURCES} ${CORE_HEADERS})

target_link_libraries(PicoLabCore PUBLIC
    Qt6::Core
)

target_include_directories(PicoLabCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Version info
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/version_gen.h
    @ONLY
)

target_include_directories(PicoLabCore PUBLIC
    ${CMAKE_CURRENT_BINARY_DIR}
)