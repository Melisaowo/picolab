# PicoLab Build System Module

set(BUILD_SOURCES
    buildmanager.cpp
    buildconfig.cpp
    buildparser.cpp
    buildprocess.cpp
    cmakegenerator.cpp
)

set(BUILD_HEADERS
    buildmanager.h
    buildconfig.h
    buildparser.h
    buildprocess.h
    cmakegenerator.h
)

add_library(PicoLabBuild STATIC ${BUILD_SOURCES} ${BUILD_HEADERS})

target_link_libraries(PicoLabBuild PUBLIC
    PicoLabCore
    PicoLabProject
    Qt6::Core
    Qt6::Widgets
)

target_include_directories(PicoLabBuild PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)