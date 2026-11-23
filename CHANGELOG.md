# Changelog

All notable changes to PicoLab will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased] - Phase 1 Development

### Added
- **Core Module**: Configuration management (INI-based), structured logging (6 levels), path resolution, utility functions (strings, files, processes, JSON, versions)
- **Editor Module**: Code editor with syntax highlighting (C/C++/CMake/Python/JSON/Markdown), line numbers, brace matching, auto-indent, whitespace visualization, find/replace with regex, basic code completion, multi-tab editor management
- **Project Module**: Project creation/loading/saving (JSON), 11 built-in templates (Blink, Button, GPIO, PWM, ADC, I2C, SPI, UART, Timer, Interrupts, Motor, MPU6050), build target configuration, per-project settings overrides
- **Build Module**: CMake/Ninja integration, build orchestration (configure/build/clean/rebuild), output parsing (errors/warnings/progress), artifact discovery (.elf/.uf2/.bin/.hex/.map), toolchain file generation
- **UI Module**: Main window with menu/toolbars/status bar, dockable panels (Project Explorer, Output Console, Problems), tabbed editors, welcome view, settings dialog, about dialog
- **Emulator Module (Stubs)**: CPU interface, memory map (Flash/RAM/Peripherals/PPB), GPIO (30 pins), Timer (64-bit, 4 alarms), MPU6050 (full register map, I2C slave)
- **Testing**: Unit tests for all core modules (30 tests passing)
- **Documentation**: README, ARCHITECTURE, BUILD, PROGRESS, TODO, CHANGELOG

### Infrastructure
- Raspberry Pi 4 server (Debian Trixie, 4GB RAM) configured
- External SSD (512GB, NTFS3) mounted at `/mnt/picolab-data`
- Restic backup system (4x daily, 14 daily/8 weekly retention)
- Tailscale VPN + SSH key-only authentication
- Telegram reporting bot (6-hour status, 10-min alerts)
- Development tools: Git 2.47, CMake 3.31, Ninja 1.12, ARM GCC 14.2, Pico SDK 2.3, Qt 6.8

---

## [0.1.0] - 2026-11-07 (Planned - Phase 1 Complete)

### Added
- Complete desktop IDE foundation
- Professional embedded development IDE interface
- Pico SDK integration with template-based project creation
- Firmware compilation to .elf and .uf2
- Build error navigation in editor
- Persistent settings and recent projects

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

- [ ] All tests pass
- [ ] Version bumped in CMakeLists.txt and version.h.in
- [ ] CHANGELOG.md updated
- [ ] README.md updated if needed
- [ ] DEB package builds successfully
- [ ] TGZ archive builds successfully
- [ ] Application runs on clean Raspberry Pi OS install
- [ ] Firmware templates compile and flash
- [ ] Backup verified
- [ ] Telegram notification sent