# PicoLab Tests

enable_testing()

# Core tests
add_subdirectory(core)
add_subdirectory(editor)
add_subdirectory(project)
add_subdirectory(build)
add_subdirectory(emulator)

# Test runner removed - using individual test targets via CTest