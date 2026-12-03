# Pico W Wi-Fi Quadcopter

The Raspberry Pi Pico W runs the flight controller, creates a password-protected Wi-Fi network, and serves the controls to a phone or laptop. This project uses an MPU6050, four 50 Hz PWM ESCs and an optional downward-facing HC-SR04 for height hold.

## Wiring

![Pico W quadcopter wiring](wiring.svg)

| Device | Pico W connections |
| --- | --- |
| 50 Hz PWM ESCs | GP0 (pin 1) front-left CW, GP1 (2) front-right CCW, GP2 (4) rear-left CCW, GP3 (5) rear-right CW. Directions are viewed from above. Each ESC must accept 3.3 V signals and 1000–2000 µs pulses. |
| MPU6050 | SDA → GP4 (6), SCL → GP5 (7), AD0 → GND, VCC → 3V3(OUT) (36) on a 3.3 V-compatible breakout. SDA and SCL need pull-ups to 3.3 V. Mount X forward, Y left, Z up. |
| HC-SR04 | TRIG → GP6 (9), VCC → regulated 5 V. Run Echo through **2.2 kΩ** to GP7 (10), then run **3.3 kΩ** from GP7 to GND. Mount it facing down with a clear view of the floor. |
| Power | Connect all grounds, including ESC signal grounds. Feed VSYS (39) from a regulated 5 V BEC through a Schottky diode with its cathode toward the Pico W. Power the ESCs from a battery within their ratings and insulate unused ESC BEC output wires. |

The Wi-Fi radio is built into the Pico W. GP8 and GP9 are free. Keep the antenna end of the board clear of metal and high-current wiring.

## Build and connect

1. In PicoLab, choose **Pico W Wi-Fi Quadcopter** when creating a project. You can also build the source below.
2. Set `QUAD_AP_PASSWORD` in `ap_config.h` to an 8–63 character WPA2 passphrase. The access point stays off until a password is configured.
3. Build and flash `pico_w_quadcopter.uf2` using BOOTSEL. Keep the frame still and level during startup gyro calibration.
4. Join **Pico-Quad** from your phone or computer. Keep that Wi-Fi connection if your device reports no internet. Open **http://192.168.4.1/** and select **Connect**.

```sh
cmake -S examples/pico-w-quadcopter -B build/pico-w-quadcopter -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build/pico-w-quadcopter
```

The Pico SDK checkout needs its lwIP and CYW43 driver submodules. For a project created through the wizard, use its project directory as the CMake source directory. The generated copy of the flight controller is `flight/main.c`, where you can edit gains before a rebuild. The [Flight Monitor PID panel](https://github.com/Melisaowo/picolab#flight-monitor) tunes the desktop example simulation.

## Controls

- **Arm** requests arming at zero throttle. Raise throttle manually. Roll, pitch and yaw center when released.
- **Height hold** captures the current height and throttle during a steady hover. It controls height above the surface underneath, while roll, pitch and yaw remain available. It can regulate approximately 0.1–2.5 m of sonar range on a near-level frame. The quad can drift horizontally.
- Return the throttle slider near its engagement setting before turning height hold off. Loss of valid echoes or excessive tilt also returns throttle to manual. Set throttle to idle to leave height hold and command minimum output.
- **Disarm** or **Space** requests minimum motor output. After 150 ms without valid control commands, the firmware commands minimum output and requires a fresh idle command and arm request. Closing or hiding the tab stops commands. The page reports submitted commands, without motor or sensor telemetry.

Wi-Fi latency can vary. With the propellers removed, check disarm, transmitter-device Wi-Fi off, tab switch, reconnect, motor order and correction direction before any flight testing. A Wi-Fi link-loss disarm cuts motor output, so an airborne quad will fall. The firmware and starting gains need validation on the actual airframe.

The DHCP server comes from the Raspberry Pi Pico SDK example and includes its upstream license. [Pico W access-point example](https://github.com/raspberrypi/pico-examples/tree/0d62f75bafc2c8120d3276c3343d1a9195e909e9/pico_w/wifi/access_point)
