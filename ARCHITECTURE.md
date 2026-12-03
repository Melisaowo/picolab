# PicoLab architecture

PicoLab is a Qt Widgets application written in C++20. It launches native build tools for the desktop workflow and uses a separate RP2040 emulator to run target ELFs.

| Module | Responsibility |
| --- | --- |
| [Core](src/core) | Paths, logging, preferences, and build version metadata |
| [UI](src/ui) | Main window, project wizard, menus, dock panels, debugger and serial monitor |
| [Editor](src/editor) | Documents, tabs, syntax highlighting, completion, and editing actions |
| [Project](src/project) | Project metadata, templates, generation, and per-project settings |
| [Build](src/build) | Tool discovery, CMake/Ninja process coordination, diagnostic parsing, and firmware artifact discovery |
| [Emulator](src/emulator) | Cortex-M0+ instruction execution, ELF loading, memory, RP2040 peripheral models, and GDB remote protocol |
| [Circuit](src/circuit) | Circuit models, nets, and component bindings used by emulator and simulation integrations |
| [Simulation](src/simulation) | Rigid-body physics, IMU and battery models, controller, emulator bridge, telemetry, and Flight Monitor |

## Build and debug flow

The project manager creates or opens a project and tracks its files and settings. The build manager uses the project's CMake files, invokes configure and build tools, and reports output and hyperlinks for diagnostics to the UI. The emulator loads ELF sections into its virtual address space. The debugger and peripheral views display emulator state. The optional GDB remote server exposes a TCP endpoint when enabled.

## Flight simulation

The Flight Monitor uses the same physics model in two modes. The built-in example controller drives the model and accepts gain changes from the monitor. In project firmware mode, the emulator bridge converts physics state into virtual MPU6050 readings and applies the firmware's four PWM outputs to the model. The modes use separate control paths so there is one motor command source at a time. Project firmware parameters are owned by the firmware.

## Firmware examples

The two [hardware examples](README.md#hardware-quadcopter-examples) share a Pico SDK flight controller. That code reads the MPU6050, generates standard PWM ESC pulses, and implements HC-SR04 height hold. The ELRS build supplies channel input via CRSF. The Pico W build supplies it through an lwIP HTTP endpoint and a page embedded in the firmware image. The desktop project module embeds the Pico W files as Qt resources, letting the wizard generate a self-contained firmware project.

## Test boundaries

Core, emulator, project, and controller tests run in CTest. Firmware integration tests load real SDK-built RP2040 ELFs when present. UI tests exercise project generation, editor integration, and Flight Monitor behavior. Firmware compilation and simulator tests establish software behavior. The wiring and real flight response require hardware checks.
