# PicoLab source directory CMakeLists.txt

# Core library - shared functionality
add_subdirectory(core)

# Editor module
add_subdirectory(editor)

# Project management
add_subdirectory(project)

# Build system integration
add_subdirectory(build)

# Emulator module
add_subdirectory(emulator)

# Circuit designer
add_subdirectory(circuit)

# Simulation (quadcopter, physics)
add_subdirectory(simulation)

# UI/Application shell
add_subdirectory(ui)