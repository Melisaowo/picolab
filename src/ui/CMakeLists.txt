# PicoLab UI/Application Module

set(UI_SOURCES
    mainwindow.cpp
    main.cpp
    settingsdialog.cpp
    projectexplorer.cpp
    outputconsole.cpp
    problemspanel.cpp
    welcomeview.cpp
    aboutdialog.cpp
)

set(UI_HEADERS
    mainwindow.h
    settingsdialog.h
    projectexplorer.h
    outputconsole.h
    problemspanel.h
    welcomeview.h
    aboutdialog.h
)

add_library(PicoLabUI STATIC ${UI_SOURCES} ${UI_HEADERS})

target_link_libraries(PicoLabUI PUBLIC
    PicoLabCore
    PicoLabEditor
    PicoLabProject
    PicoLabBuild
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
)

target_include_directories(PicoLabUI PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

# Main executable
add_executable(PicoLab
    main.cpp
)

target_link_libraries(PicoLab PRIVATE
    PicoLabUI
    PicoLabCore
    PicoLabEditor
    PicoLabProject
    PicoLabBuild
)