# Build and install PicoLab

The [GitHub release](https://github.com/Melisaowo/picolab/releases/latest) provides a Linux x86-64 AppImage with Qt included. For the separate Linux archive, extract it into a writable directory and run `bin/PicoLab` with a compatible Qt installation. Use a source build if your distribution needs different system libraries.

## Desktop build requirements

| Tool | Requirement |
| --- | --- |
| CMake | 3.20 or newer |
| Compiler | C++20 and C11 |
| Qt | 6.8 or newer with Core, Widgets, Gui, OpenGL, OpenGLWidgets, Svg, Quick, Qml, Core5Compat, Test, and tools |
| Qt SerialPort | Optional. Enables hardware serial monitoring. |
| Ninja | Recommended CMake generator |

Install the development packages for these modules via your distribution or Qt installation. On distributions with an older system Qt, point CMake at a compatible installation using `-DCMAKE_PREFIX_PATH=/path/to/qt`.

```sh
git clone https://github.com/Melisaowo/picolab.git
cd picolab
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/PicoLab
```

To print the version without opening a project, use `./build/bin/PicoLab --version`. For a machine-wide install with a read-only executable directory, give the app a writable data directory with `--config /path/to/data`.

## Linux AppImage

Build PicoLab on your target Linux baseline. Put the executable [linuxdeploy](https://github.com/linuxdeploy/linuxdeploy/releases) and [Qt plugin](https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases) AppImages next to each other on PATH. Set `QMAKE` to the Qt installation used for the desktop build.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel
QMAKE=/path/to/qt/bin/qmake bash scripts/package-appimage.sh build build/PicoLab-x86_64.AppImage
./build/PicoLab-x86_64.AppImage
```

Use `--appimage-extract-and-run` on systems without FUSE. The AppImage bundles the desktop Qt runtime. Firmware builds and picotool flashing use the external tools described below.

## Firmware toolchain

The desktop and the firmware are separate builds. For firmware, install ARM GNU GCC and G++, Ninja, and the Pico SDK. The project workflows use Pico SDK 2.3.1.

```sh
git clone --branch 2.3.1 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git
export PICO_SDK_PATH="$PWD/pico-sdk"
```

Set the path in **Settings → Build** if launching PicoLab outside that shell. For Pico W firmware, initialize the SDK's lwIP and CYW43 driver submodules. Pico SDK can build host utilities such as `pioasm` and `picotool` when needed. The SDK may fetch dependencies during configure. Install picotool separately if you want to use PicoLab's picotool flashing commands.

The SDK normally emits an ELF for the emulator and a UF2 for BOOTSEL flashing. An SDK build configured with `-DPICO_NO_PICOTOOL=1` may emit an ELF without a UF2.

## Tests

```sh
ctest --test-dir build --output-on-failure
ctest --test-dir build -R 'ui_(flight_sim|wizard_flow)' --output-on-failure
```

On a headless Linux machine, run GUI tests with `QT_QPA_PLATFORM=offscreen` or use `xvfb-run -a`. Some emulator tests use Pico SDK firmware fixtures. If a fixture is missing, build the matching project under [tests/emulator/fixtures](tests/emulator/fixtures) and place its ELF at the path reported by the test. The [CI workflow](.github/workflows/ci.yml) shows the fixture layout. Inspect skipped tests separately when validating an emulator change.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| CMake reports a missing Qt component | Install that module's development package and confirm CMake found Qt 6.8 or newer. |
| Firmware configuration cannot find the SDK or toolchain | Check the SDK in Settings and make sure `arm-none-eabi-gcc` and `arm-none-eabi-g++` are on PATH. |
| Application cannot open a display | Start it from a graphical session with the desktop's Qt platform plugin. |
| Flash cannot find the board | Reconnect in BOOTSEL mode and check USB permissions, then try copying the UF2 manually. |
| Running firmware does not behave as expected in the emulator | Confirm the ELF targets RP2040 and that the required peripherals and pin mappings are supported. |
