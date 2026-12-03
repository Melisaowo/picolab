# PicoLab Project Management Module

set(PROJECT_SOURCES
    project.cpp
    projectmanager.cpp
    projecttemplate.cpp
    projectsettings.cpp
)

set(PROJECT_HEADERS
    project.h
    projectmanager.h
    projecttemplate.h
    projectsettings.h
)

qt6_add_resources(PROJECT_RESOURCES quadtemplates.qrc)

add_library(PicoLabProject STATIC ${PROJECT_SOURCES} ${PROJECT_HEADERS} ${PROJECT_RESOURCES})

target_link_libraries(PicoLabProject PUBLIC
    PicoLabCore
    Qt6::Core
    Qt6::Widgets
)

target_include_directories(PicoLabProject PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)