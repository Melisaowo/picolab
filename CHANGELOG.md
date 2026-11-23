# Changelog

All notable changes to PicoLab will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased] - Phase 1 Development

### Added
- **Core Module**: Configuration management (INI-based), structured logging (6 levels), path resolution, utility functions (strings, files, processes, JSON, versions)
- **Editor Module**: Code editor with syntax highlighting (C/C++/CMake/Python/JSON/Markdown), line numbers, brace matching, auto-indent, whitespace visualization, find/replace with regex, basic code completion, multi-tab editor management
- **Project Module**: Project creation/loading/saving (JSON), 12 built-in templates (Blink, Button, GPIO, PWM, ADC, I2C, SPI, UART, Timer, Interrupts, Motor, MPU6050), build target configuration, per-project settings overrides
- **Build Module**: CMake/Ninja integration, build orchestration (configure/build/clean/rebuild), output parsing (errors/warnings/progress), artifact discovery (.elf/.uf2/.bin/.hex/.map), toolchain file generation
- **UI Module**: Main window with menu/toolbars/status bar, dockable panels (Project Explorer, Output Console, Problems), tabbed editors, welcome view, settings dialog, about dialog
- **Emulator Module (Stubs)**: CPU interface, memory map (Flash/RAM/Peripherals/PPB), GPIO (30 pins), Timer (64-bit, 4 alarms), MPU6050 (full register map, I2C slave)
- **Testing**: Unit tests for all core modules (30+ tests passing)
- **Documentation**: README, ARCHITECTURE, BUILD, CHANGELOG

### Infrastructure
- CI/CD pipeline with GitHub Actions (Ubuntu ARM64)
- Automated testing (emulator, simulation, core modules)

---

## [0.1.0] - 2026-11-23 (Phase 1 Complete)

### Added
- Complete desktop IDE foundation for Raspberry Pi Pico (RP2040/RP2350)
- Professional embedded development IDE interface
- Pico SDK integration with template-based project creation
- Firmware compilation to .elf and .uf2
- Build error navigation in editor
- Persistent settings and recent projects
- UF2 drag-and-drop and picotool flashing
- MIT License

---

## Version History Template

### [Major.Minor.Patch] - YYYY-MM-DD

#### Added
- New features

#### Changed
- Changes in existing functionality

#### Deprecated
- Soon-to-be removed features

#### Removed
- Removed features

#### Fixed
- Bug fixes

#### Security
- Vulnerability fixes

---

## Release Checklist

Before each release:

- [ ] All tests pass (`ctest --output-on-failure`)
- [ ] Version bumped in CMakeLists.txt and version.h.in
- [ ] CHANGELOG.md updated
- [ ] README.md updated if needed
- [ ] Package builds successfully (DEB, TGZ)
- [ ] Application runs on clean Linux install
- [ ] Firmware templates compile and flash