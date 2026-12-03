# PicoLab roadmap

This is a list of proposed work. See the [changelog](CHANGELOG.md) for shipped changes.

## Quadcopter workflow

1. Add hardware telemetry to Flight Monitor over USB. Start with measured and target height, attitude, throttle, motor outputs, and link status. Add CSV export for repeatable tuning.
2. Model the HC-SR04 and control-link input in the firmware loop. Test missing echoes, stale commands, disconnects, and re-arming against both hardware control paths where practical.
3. Add a firmware parameter protocol. Read gains and apply changes while disarmed, with a separate action to save them.
4. Validate the wiring and airframe behavior on physical hardware. Record ESC assumptions, receiver behavior, and measured control-link timing.

## IDE and emulator

- Improve real-firmware coverage for RP2040 peripherals and boot behavior.
- Make emulator and GDB test failures easier to reproduce using minimal fixture ELFs and focused diagnostic logs.
- Improve project import, build setup feedback, and debugging controls.
- Verify release images and archive compatibility across Linux environments.
