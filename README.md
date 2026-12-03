# PicoLab

PicoLab is a desktop IDE for Raspberry Pi Pico projects. Create or import a C/C++ project, build it with the Pico SDK, and flash a UF2 or run an RP2040 ELF in the emulator. The Flight Monitor adds a 3D quadcopter simulation with live motor and sensor feedback.

[Download PicoLab 1.5 for Linux x86-64](https://github.com/Melisaowo/picolab/releases/tag/v1.5) · [Build from source](BUILD.md) · [Release history](CHANGELOG.md)

## Get started

1. Extract the Linux release and run `bin/PicoLab` from the extracted directory. The binary needs compatible Qt 6 runtime libraries. See [Build and install](BUILD.md) for requirements and the source-build option.
2. Install the Pico SDK and an ARM GNU toolchain for firmware builds. In **Settings → Build**, set the SDK path and check the toolchain status.
3. Choose **File → New Project** for a template or follow the import flow for an existing CMake project. Use **Build → Build** to generate firmware.
4. To run supported RP2040 firmware on your desktop, select **Emulate → Run Emulation** and use the Debugger and Peripherals panels. To flash a physical board, enter BOOTSEL mode and use **Build → Flash (UF2 Drag & Drop)** or copy the generated UF2 to the board.

The editor provides syntax highlighting, completion, search and replace, and build-error navigation. Firmware builds and flashing depend on the target board and SDK. The desktop emulator models an RP2040 and a subset of its peripherals.

## Flight Monitor

| Mode | How to start | Where to tune |
| --- | --- | --- |
| Example PID Simulation | **Emulate → Run Example Flight Sim**, then **Flight Monitor** | Edit the fields and choose **Apply to Example Sim**. **Reload Current Values** restores the simulator's active values. |
| Project Firmware | Build the **Quadcopter Flight Controller** template, enable **Emulate → Quadcopter Loop (Firmware ↔ Physics)**, then run emulation | Edit the gains in the project's source and rebuild. The project reads a simulated MPU6050 and drives virtual motors through PWM. |

The example PID panel tunes the built-in desktop controller. The simulator firmware template uses PWM intended for the virtual motor model. Build one of the hardware examples below for a physical quadcopter.

## Hardware quadcopter examples

| Build | Controls | Guide |
| --- | --- | --- |
| Raspberry Pi Pico + ELRS receiver | ExpressLRS radio over CRSF UART | [Firmware, wiring, and bench setup](examples/pico-quadcopter/README.md) |
| Raspberry Pi Pico W | Browser controls over the board's own Wi-Fi network. Available in **File → New Project → Pico W Wi-Fi Quadcopter**. | [Firmware, wiring, and bench setup](examples/pico-w-quadcopter/README.md) |

Both hardware examples support altitude hold using a downward-facing HC-SR04 after a manually established hover. They are experimental and require propellers-off bench checks and airframe-specific tuning. Altitude hold controls the distance to the surface underneath and allows horizontal drift.

## Project documentation

- [Build and install](BUILD.md), [architecture](ARCHITECTURE.md), and [UI design](DESIGN_PLAN.md)
- [Roadmap](TODO.md), [changelog](CHANGELOG.md), and [contributing](CONTRIBUTING.md)
- [Security](SECURITY.md), [privacy](PRIVACY.md), and [code of conduct](CODE_OF_CONDUCT.md)
- [MIT license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md)
