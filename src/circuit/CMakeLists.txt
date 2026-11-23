# PicoLab Circuit Module - Virtual Circuit Designer

set(CIRCUIT_SOURCES
    circuit.cpp
    component.cpp
    wire.cpp
    circuit_schema_loader.cpp
    components/resistor.cpp
    components/capacitor.cpp
    components/inductor.cpp
    components/voltage_source.cpp
    components/current_source.cpp
    components/mcu.cpp
    components/ground.cpp
    components/imu_mpu6050.cpp
    components/rc_receiver.cpp
    components/esc.cpp
    components/bldc_motor.cpp
    components/lipo_pack.cpp
    components/bec.cpp
    netlist.cpp
    analyzer/dc_analysis.cpp
    analyzer/transient_analysis.cpp
    analyzer/drc_checker.cpp
    analyzer/validation_pipeline.cpp
    schematic/schematic_scene.cpp
    schematic/schematic_view.cpp
    schematic/schematic_editor.cpp
    schematic/component_palette.cpp
    schematic/property_editor.cpp
)

set(CIRCUIT_HEADERS
    circuit.h
    component.h
    wire.h
    circuit_schema_loader.h
    components/resistor.h
    components/capacitor.h
    components/inductor.h
    components/voltage_source.h
    components/current_source.h
    components/mcu.h
    components/ground.h
    components/imu_mpu6050.h
    components/rc_receiver.h
    components/esc.h
    components/bldc_motor.h
    components/lipo_pack.h
    components/bec.h
    netlist.h
    analyzer/dc_analysis.h
    analyzer/transient_analysis.h
    analyzer/drc_checker.h
    analyzer/validation_pipeline.h
    schematic/schematic_scene.h
    schematic/schematic_view.h
    schematic/schematic_editor.h
)

add_library(PicoLabCircuit STATIC ${CIRCUIT_SOURCES} ${CIRCUIT_HEADERS})

target_link_libraries(PicoLabCircuit PUBLIC
    PicoLabCore
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::Svg
)

target_include_directories(PicoLabCircuit PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)