# PicoLab UI/Application Module

set(UI_SOURCES
    mainwindow.cpp
    main.cpp
    settingsdialog.cpp
    projectexplorer.cpp
    projectwizard.cpp
    outputconsole.cpp
    problemspanel.cpp
    serialmonitor.cpp
    peripheralview.cpp
    debuggerview.cpp
    welcomeview.cpp
    aboutdialog.cpp
)

set(UI_HEADERS
    mainwindow.h
    settingsdialog.h
    projectexplorer.h
    projectwizard.h
    outputconsole.h
    problemspanel.h
    serialmonitor.h
    peripheralview.h
    debuggerview.h
    welcomeview.h
    aboutdialog.h
)

# Resources: compiled into the UI library so tests and the executable share
# them (extraction from the archive is forced via Q_INIT_RESOURCE)
qt6_add_resources(PicoLabResourcesGen
    ${CMAKE_SOURCE_DIR}/resources/picolab.qrc
)

add_library(PicoLabUI STATIC ${UI_SOURCES} ${UI_HEADERS} ${PicoLabResourcesGen})

target_link_libraries(PicoLabUI PUBLIC
    PicoLabCore
    PicoLabEditor
    PicoLabProject
    PicoLabBuild
    PicoLabEmulator
    PicoLabSimulation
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

# Optional hardware serial support: enabled automatically where the Qt6
# SerialPort package is installed. Without it the Serial Monitor uses its
# simulated/loopback mode (see serialmonitor.cpp).
find_package(Qt6 COMPONENTS SerialPort QUIET)
if (Qt6SerialPort_FOUND)
    target_link_libraries(PicoLabUI PUBLIC Qt6::SerialPort)
    target_compile_definitions(PicoLabUI PRIVATE HAVE_QT_SERIALPORT)
    message(STATUS "Qt6 SerialPort found - hardware serial monitor enabled")
else()
    message(STATUS "Qt6 SerialPort not found - serial monitor uses simulated mode")
endif()

# Main executable (stylesheet/resources live in PicoLabUI)
add_executable(PicoLab
    main.cpp
)

target_link_libraries(PicoLab PRIVATE
    PicoLabUI
    PicoLabCore
    PicoLabEditor
    PicoLabProject
    PicoLabBuild
    PicoLabEmulator
)