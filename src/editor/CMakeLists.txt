# PicoLab Editor Module

set(EDITOR_SOURCES
    editor.cpp
    editorwidget.cpp
    syntaxhighlighter.cpp
    textdocument.cpp
    findreplace.cpp
    completion.cpp
    editormanager.cpp
)

set(EDITOR_HEADERS
    editor.h
    editorwidget.h
    syntaxhighlighter.h
    textdocument.h
    findreplace.h
    completion.h
    editormanager.h
)

add_library(PicoLabEditor STATIC ${EDITOR_SOURCES} ${EDITOR_HEADERS})

target_link_libraries(PicoLabEditor PUBLIC
    PicoLabCore
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Quick
    Qt6::Qml
)

target_include_directories(PicoLabEditor PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)