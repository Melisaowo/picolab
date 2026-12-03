# Pico quadcopter

Experimental RP2040 firmware for an X-frame quad with an MPU6050, four conventional PWM ESCs, a serial ExpressLRS receiver, and a downward-facing HC-SR04. This is a standalone Pico SDK target. Use the [Flight Monitor guide](../../README.md#flight-monitor) for the separate simulator workflow. The hardware gains are in `main.c`.

![Pico quadcopter wiring](wiring.svg)

## Connections

| Device | Connection |
| --- | --- |
| Front-left ESC (CW) | Signal → GP0, header pin 1 |
| Front-right ESC (CCW) | Signal → GP1, header pin 2 |
| Rear-left ESC (CCW) | Signal → GP2, header pin 4 |
| Rear-right ESC (CW) | Signal → GP3, header pin 5 |
| MPU6050 | SDA → GP4 (6), SCL → GP5 (7), AD0 → GND. Use a 3.3 V-compatible breakout powered by 3V3(OUT) (36) and pull SDA/SCL up to 3.3 V. Many breakouts already provide pull-ups. |
| HC-SR04 | TRIG → GP6 (9), VCC → regulated 5 V. Run ECHO through **2.2 kΩ** to GP7 (10), then run **3.3 kΩ** from GP7 to GND. The divider reduces 5 V Echo to about 3 V. |
| ExpressLRS receiver | Receiver TX → GP9/UART1 RX (12). Receiver RX can connect to GP8/UART1 TX (11) for standard crossed wiring. The firmware only reads control frames. Use a receiver with non-inverted 3.3 V UART logic, and power it at the voltage specified by its manufacturer. |
| Grounds | Tie Pico GND (e.g. pin 13), both sensors, receiver, BEC and all ESC signal grounds to the common ground. |
| Power | Run ESC power from the flight battery within its voltage/current ratings. Use a regulated 5 V BEC for peripherals and feed Pico VSYS (39) through a Schottky diode with its cathode toward the Pico. Keep VBUS (40) free of external 5 V and insulate unused ESC BEC output wires. |

Motor directions are viewed from above. The ESCs must support **50 Hz, 1000–2000 µs PWM** and accept 3.3 V signals. Mount the MPU6050 with its sensor X axis forward, Y left, and Z up. Mount the HC-SR04 flat and downward with a clear path to the floor.

References [Pico pinout and power](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html), [ELRS receiver wiring](https://www.expresslrs.org/quick-start/receivers/wiring-up/), [HC-SR04 listing](https://rpishop.cz/vzdalenost/815-ultrazvukovy-senzor-hc-sr04.html), [HC-SR04 timing datasheet](https://cdn.sparkfun.com/datasheets/Sensors/Proximity/HCSR04.pdf).

## Build

```sh
cmake -S examples/pico-quadcopter -B build/pico-quadcopter -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build/pico-quadcopter
```

Flash `build/pico-quadcopter/pico_quadcopter.uf2` in BOOTSEL mode. Use the original Raspberry Pi Pico board setting.

## Radio and height hold

Set the bound serial receiver to non-inverted CRSF at 420000 baud. The Pico reads standard packed RC frames (CRSF type 0x16). Map channels 1–4 to roll, pitch, throttle, yaw (AETR), CH5 to a two-position arm switch, and CH6 to a two-position height-hold switch.

1. Keep the quad still at power-on for gyro calibration. Leave both switches low and throttle down.
2. Raise CH5 to arm. With CH6 low, throttle controls collective directly and centered sticks command level attitude and zero yaw rate.
3. At a steady, manually established hover over a flat floor, raise CH6. The current height and throttle become the target and starting throttle. Roll, pitch and yaw remain available. The HC-SR04 measures distance to the surface underneath, so this mode can regulate height above that surface and the quad can still drift sideways.
4. Move throttle back near the engagement setting before lowering CH6, which returns to manual throttle. If echoes become stale or the frame tilts too far, throttle also returns to manual and CH6 must be cycled. Lowering throttle to idle exits hold and commands minimum output. Lower CH5 to disarm.

Height hold accepts approximately 0.1–2.5 m of sonar range on a near-level frame. Surfaces, tilt, prop wash, and vibration can affect returns. The firmware disarms after 150 ms without valid RC frames or on an IMU read failure. It requires the arm switch to be lowered before re-arming. Configure the receiver to stop sending channel frames on link loss or to drive CH5 low. There is no automatic takeoff or landing.

## First bench check

Remove the propellers. Verify CH5 disarms, transmitter-off triggers disarm, and restoring the link with CH5 high leaves outputs at minimum. Check ESC order and direction, then verify the attitude correction opposes each tilt. Verify the sonar divider voltage and use a flat target to check how the controller responds to changes in range. Gains in `main.c` are starting values. Flight performance and stable hover require tuning and validation on the actual airframe.
