# PicoLab

**Professional desktop development environment for Raspberry Pi Pico (RP2040/RP2350).**

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Qt](https://img.shields.io/badge/Qt-6.8-green.svg)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C++-20-blue.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20Windows%20%7C%20macOS-lightgrey.svg)]()

---

## Overview

PicoLab is a comprehensive IDE and simulation environment designed specifically for Raspberry Pi Pico (RP2040/RP2350) development. It combines:

- **Full-featured C/C++ IDE** with syntax highlighting, code completion, and debugging
- **Pico SDK integration** for seamless firmware compilation
- **RP2040 firmware emulator** for testing without hardware (in development)
- **Virtual electronics circuit designer** for schematic capture (planned)
- **Quadcopter/robotics physics simulation** with closed-loop firmware integration (planned)
- **3D visualization** for simulation results (planned)

---

## Features

### ✅ Implemented (Phase 1: Desktop IDE Foundation)
- **Code Editor**: Multi-tab, syntax highlighting (C, C++, CMake, Python, JSON, Markdown), line numbers, brace matching, auto-indent, find/replace with regex, basic code completion
- **Project Management**: 12 built-in templates (Blink, Button, PWM, ADC, I2C, SPI, UART, Timer, Interrupts, Motor, MPU6050), recent projects, persistent settings
- **Build System**: ARM GCC toolchain, Pico SDK auto-detection, CMake + Ninja, real-time build output with error parsing, artifact generation (.elf, .uf2, .bin, .hex, .map)
- **UI**: Dockable panels (Project Explorer, Output Console, Problems), dark/light/system themes, welcome view with quick actions
- **Flash/Upload**: UF2 drag-and-drop, picotool CLI flashing, device listing, flash verification

### 🔄 In Development (Phase 2: Emulator Core)
- ARM Cortex-M0+ instruction emulation
- RP2040 peripheral models (GPIO, Timer, UART, SPI, I2C, ADC, PWM, Watchdog)
- MPU6050 sensor emulation with register-level I2C interface
- Execution control (run, pause, step, reset), register/memory inspection

### 📋 Planned (Phase 3+)
- Circuit Designer (visual schematic editor)
- Quadcopter Physics Simulation (rigid-body, 4-motor, closed-loop)
- 3D OpenGL Visualization
- Advanced Debugging (GDB integration, breakpoints, watchpoints)

---

## Requirements

| Component | Minimum Version | Purpose |
|-----------|----------------|---------|
| **Qt** | 6.8+ | GUI framework (Core, Widgets, Gui, OpenGL, Svg, Quick, Qml, Test) |
| **CMake** | 3.20+ | Build configuration |
| **Ninja** | 1.10+ | Fast build system |
| **ARM GCC** | 14.2+ | Cross-compiler for RP2040/RP2350 |
| **Pico SDK** | 2.3+ | Raspberry Pi Pico SDK (user-provided) |

### Installing Dependencies (Ubuntu/Debian)
```bash
sudo apt update
sudo apt install -y \
  cmake ninja-build g++ \
  qt6-base-dev qt6-tools-dev \
  libqt6opengl6-dev libqt6openglwidgets6-dev \
  libqt6svg6-dev libqt6quick6-dev libqt6qml6-dev \
  xvfb
```

### ARM GCC Toolchain
Download from: https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm/downloads

Extract and add to PATH, or configure path in PicoLab Settings.

### Pico SDK
```bash
git clone -b 2.3.0 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git
```
Set `PICO_SDK_PATH` environment variable or configure in PicoLab Settings → Build.

---

## Building from Source

### Quick Start
```bash
# Clone
git clone https://github.com/<your-username>/picolab.git
cd picolab

# Configure (adjust Pico SDK path as needed)
cmake -B build -GNinja \
  -DCMAKE_BUILD_TYPE=Release \
  -DPICO_SDK_PATH=/path/to/pico-sdk

# Build
cmake --build build --parallel

# Run
./build/bin/PicoLab
```

### Build Options
| Option | Description | Default |
|--------|-------------|---------|
| `-DCMAKE_BUILD_TYPE` | Release / Debug / RelWithDebInfo / MinSizeRel | Release |
| `-DPICO_SDK_PATH` | Path to Pico SDK (or set env var) | Auto-detect |
| `-DPICOLAB_BUILD_TESTS` | Build unit tests | ON |
| `-DPICOLAB_BUILD_SIMULATION` | Build simulation modules | ON |

### Verifying the Build
```bash
cd build
QT_QPA_PLATFORM=offscreen ./bin/PicoLab --help
# Or run tests:
ctest --output-on-failure
```

---

## Project Status

| Phase | Status | Description |
|-------|--------|-------------|
| **1. Desktop IDE Foundation** | ✅ **Complete** | Core, Editor, Project, Build, UI |
| **2. Emulator Core** | 🔄 **In Progress** | CPU, Memory, Peripherals, MPU6050 |
| **3. Circuit Designer** | 📋 Planned | Schematic editor, netlist, simulation |
| **4. Quadcopter Sim** | 📋 Planned | Physics, 3D viz, closed-loop |
| **5. Advanced Debug** | 📋 Planned | GDB, breakpoints, RTOS awareness |

**Current Focus:** Phase 2 — Implementing RP2040 peripheral emulation (GPIO, Timer, UART, SPI, I2C, ADC, PWM) and MPU6050 I2C sensor model.

See [ARCHITECTURE.md](ARCHITECTURE.md) for technical details and [CHANGELOG.md](CHANGELOG.md) for version history.

---

## Usage

### Creating a New Project
1. File → New Project... (or Ctrl+N)
2. Enter project name, location, display name
3. Select template (e.g., "Blink LED" for beginners)
4. Select target board (Pico, Pico W, Pico 2)
5. Set Pico SDK path (or leave blank to configure later)
6. Click Finish

### Building & Flashing
- **Build**: Build → Build (Ctrl+B)
- **Flash via UF2**: Build → Flash (UF2 Drag & Drop) — hold BOOTSEL on Pico while plugging USB
- **Flash via picotool**: Build → Flash (picotool) — requires picotool in PATH

### Settings
Tools → Settings:
- **Editor**: Font, tab size, theme, completion
- **Build**: Pico SDK path, ARM GCC path, build jobs, build type
- **Simulation**: Physics timestep, 3D visualization

---

## License

This project is licensed under the **MIT License** — see [LICENSE](LICENSE) for details.

Third-party licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)

---

## Trademark Disclaimer

> **PicoLab is not affiliated with, endorsed by, or sponsored by Raspberry Pi Ltd., The Qt Company, Arm Ltd., or any other trademark holders.**
>
> - **Raspberry Pi**, **Pico**, **RP2040**, **RP2350** are trademarks of Raspberry Pi Ltd.
> - **Qt** is a trademark of The Qt Company Ltd.
> - **ARM**, **Cortex** are trademarks of Arm Ltd.
> - **CMake**, **Ninja** are trademarks of their respective owners.
>
> All trademarks are property of their respective owners. Use of these marks is for descriptive purposes only to indicate compatibility.

---

## ⚠️ Simulator Safety Notice

**This software includes a firmware emulator and physics simulation. It is a development tool, not a safety-critical system.**

- **Do not rely on simulation results** to certify that real hardware, motors, LiPo batteries, or drone flight code are safe.
- **Simulation ≠ Reality**: Timing, electrical noise, thermal effects, manufacturing tolerances, and RF interference are not fully modeled.
- **Users build and fly at their own risk** and must follow all local laws, regulations, and safety guidelines for unmanned aircraft systems (UAS) and embedded systems.
- **Always test on real hardware** in a controlled environment before deploying to any system that could cause injury, death, or property damage.

The authors accept **no liability** for any damage, injury, or loss arising from the use of this software or designs created with it.

---

## Privacy

PicoLab **collects no telemetry, analytics, or usage data**. It makes **no network connections** unless you explicitly configure external tools (e.g., picotool, git). All settings and projects are stored locally on your machine.

See [PRIVACY.md](PRIVACY.md) for the full privacy statement.

---

## Contributing

Contributions are welcome! See [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines.

By contributing, you agree that your contributions will be licensed under the MIT License.

---

## Security

To report a security vulnerability, please use **GitHub's Private Vulnerability Reporting** (Security tab → Report a vulnerability). Do not open public issues for security concerns.

See [SECURITY.md](SECURITY.md) for details.

---

## Code of Conduct

This project follows the [Contributor Covenant](CODE_OF_CONDUCT.md). By participating, you agree to uphold this code.

---

## Acknowledgments

- Raspberry Pi Foundation for the Pico SDK and documentation
- The Qt Company for the Qt framework
- ARM for the Cortex-M architecture
- Open-source contributors to CMake, Ninja, tinyusb, CMSIS

---

*Generated as part of PicoLab development — a professional embedded development environment for Raspberry Pi Pico.*