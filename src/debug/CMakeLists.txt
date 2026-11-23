# PicoLab Debug Module - Stub for future implementation

add_library(PicoLabDebug INTERFACE)

target_link_libraries(PicoLabDebug INTERFACE
    PicoLabCore
    Qt6::Core
    Qt6::Widgets
)

target_include_directories(PicoLabDebug INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# TODO: Implement debugging tools (GDB integration, register view, memory view)
# add_library(PicoLabDebug STATIC ...)