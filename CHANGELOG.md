# Changelog

## 1.5.0 (v1.5)

- Added standalone Pico quadcopter firmware with ExpressLRS control and a Pico W web-control build. Both examples include wiring diagrams and HC-SR04 height hold.
- Added the **Pico W Wi-Fi Quadcopter** wizard template, with the board selected automatically.
- Fixed the Flight Monitor PID fields and clarified that applying gains tunes the example simulation. The Flight Monitor shows motor RPM and distinguishes the example controller from project firmware.
- Improved the RP2040 emulator's boot, GPIO and peripheral behavior, and connected the firmware loop and build/emulator lifecycle more closely to the desktop UI.
- Reworked user, developer, hardware, and security documentation for the current workflows.

## 1.0 (v1.0)

First published Linux release. Included the Pico SDK build workflow, project templates, firmware flashing, the RP2040 emulator and debugger, and quadcopter simulation features.

## 0.1.0

Initial development milestone with Qt desktop tooling, editor and project management, CMake/Ninja integration, and Basic Pico templates.

[Compare v1.0 and v1.5](https://github.com/Melisaowo/picolab/compare/v1.0...v1.5)
