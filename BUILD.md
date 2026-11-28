# PicoLab Build Instructions

## Prerequisites

### System Requirements
- **OS**: Linux (tested on Raspberry Pi OS 64-bit / Debian Trixie)
- **RAM**: 4 GB minimum (8 GB recommended)
- **Disk**: 2 GB for build artifacts

### Required Packages

#### Debian/Ubuntu/Raspberry Pi OS
```bash
sudo apt update
sudo apt install -y \
    git cmake ninja-build \
    gcc-arm-none-eabi \
    qt6-base-dev qt6-base-dev-tools \
    qt6-declarative-dev qt6-tools-dev \
    qt6-svg-dev qt6-5compat-dev \
    pkg-config
```

#### Pico SDK (Required)
```bash
# Clone Pico SDK
git clone -b 2.3.1 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git ~/pico/pico-sdk

# Set environment variable (add to ~/.bashrc)
export PICO_SDK_PATH=~/pico/pico-sdk
```

### Optional Packages
```bash
# For documentation
sudo apt install -y doxygen graphviz

# For additional Qt modules
sudo apt install -y qt6-charts-dev qt6-datavis3d-dev qt6-3d-dev

# For cross-compilation testing
sudo apt install -y qemu-user-static
```

## Building PicoLab

### Quick Start
```bash
# Clone repository
git clone https://github.com/yourusername/picolab.git
cd picolab

# Configure with Ninja (recommended)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --parallel 2

# Run
./build/bin/PicoLab
```

### Build Configurations

| Configuration | Command | Use Case |
|---------------|---------|----------|
| Release | `-DCMAKE_BUILD_TYPE=Release` | Production use |
| Debug | `-DCMAKE_BUILD_TYPE=Debug` | Development/debugging |
| RelWithDebInfo | `-DCMAKE_BUILD_TYPE=RelWithDebInfo` | Profiling |
| MinSizeRel | `-DCMAKE_BUILD_TYPE=MinSizeRel` | Size-constrained |

### Custom Pico SDK Path
```bash
cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPICO_SDK_PATH=/custom/path/to/pico-sdk
```

### Verbose Build
```bash
cmake --build build -- VERBOSE=1
```

### Build with Tests
```bash
cmake -B build -G Ninja -DBUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Build Output Structure

```
build/
├── bin/
│   └── PicoLab              # Main executable
├── lib/
│   ├── libPicoLabCore.a
│   ├── libPicoLabEditor.a
│   ├── libPicoLabProject.a
│   ├── libPicoLabBuild.a
│   ├── libPicoLabEmulator.a
│   └── libPicoLabUI.a
├── CMakeCache.txt
├── build.ninja
└── compile_commands.json    # For clangd/LSP
```

## Cross-Compilation for Firmware

PicoLab builds firmware for RP2040 using the ARM GCC toolchain. The build system generates:

| Artifact | Extension | Description |
|----------|-----------|-------------|
| ELF | `.elf` | Executable with debug symbols |
| UF2 | `.uf2` | USB bootloader format (drag-and-drop) |
| Binary | `.bin` | Raw binary |
| Hex | `.hex` | Intel HEX format |
| Map | `.map` | Linker map file |

### Manual Firmware Build
```bash
cd /path/to/project
mkdir build && cd build
cmake -G Ninja -DPICO_SDK_PATH=~/pico/pico-sdk ..
ninja
# Output: project.elf, project.uf2
```

## Troubleshooting

### CMake Cannot Find Qt6
```bash
# Ensure Qt6 development packages installed
dpkg -l | grep qt6.*dev

# Set CMAKE_PREFIX_PATH if Qt in non-standard location
cmake -B build -DCMAKE_PREFIX_PATH=/usr/lib/qt6
```

### CMake Cannot Find Pico SDK
```bash
# Option 1: Set environment variable
export PICO_SDK_PATH=~/pico/pico-sdk

# Option 2: Pass to CMake
cmake -B build -DPICO_SDK_PATH=~/pico/pico-sdk
```

### ARM GCC Not Found
```bash
# Verify installation
arm-none-eabi-gcc --version

# If not in PATH, specify in CMake or Settings
cmake -B build -DCMAKE_C_COMPILER=/usr/bin/arm-none-eabi-gcc
```

### Ninja Not Found
```bash
sudo apt install ninja-build
# or
cmake -B build -G "Unix Makefiles"  # Use Make instead
```

### Build Fails with Memory Error
```bash
# Limit parallel jobs (RPi 4 has 4GB RAM)
cmake --build build --parallel 2
# or
export NINJA_JOBS=2
```

### Qt Plugin Issues
```bash
# Ensure platform plugins available
ls /usr/lib/qt6/plugins/platforms/

# If missing:
sudo apt install qt6-base-dev-tools
```

## Development Workflow

### Code Formatting
```bash
# Format with clang-format
find src -name "*.cpp" -o -name "*.h" | xargs clang-format -i
```

### Static Analysis
```bash
# Run clang-tidy
cmake -B build -DCMAKE_CXX_CLANG_TIDY=clang-tidy
cmake --build build
```

### Debug Build with Symbols
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
gdb ./build/bin/PicoLab
```

### Running Tests
```bash
cd build
ctest --output-on-failure -j2

# Run specific test
./run_tests TestConfig
```

## Packaging

### DEB Package
```bash
cmake -B build -G Ninja
cmake --build build
cpack -G DEB -B build
# Output: build/PicoLab-0.1.0-Linux.deb
```

### TGZ Archive
```bash
cpack -G TGZ -B build
# Output: build/PicoLab-0.1.0-Linux.tar.gz
```

## CI/CD Considerations

### GitHub Actions Example
```yaml
name: Build
on: [push, pull_request]
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Install dependencies
        run: |
          sudo apt update
          sudo apt install -y cmake ninja-build gcc-arm-none-eabi \
              qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-tools-dev
      - name: Setup Pico SDK
        run: |
          git clone -b 2.3.1 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git ~/pico/pico-sdk
      - name: Configure
        run: cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_SDK_PATH=~/pico/pico-sdk
      - name: Build
        run: cmake --build build --parallel 2
      - name: Test
        run: ctest --test-dir build --output-on-failure
```

## Platform-Specific Notes

### Raspberry Pi 4 (4GB)
- Use `-j2` or `-j3` for builds
- Monitor temperature: `vcgencmd measure_temp`
- Consider swap file for large builds

### x86_64 Linux
- Can use `-j$(nproc)` for faster builds
- Native Qt6 packages available

### macOS (Not Tested)
- Qt6 via Homebrew: `brew install qt6`
- ARM GCC via Homebrew: `brew install arm-none-eabi-gcc`
- CMake/Ninja via Homebrew

### Windows (Not Supported)
- Primary target is Linux on RPi
- WSL2 may work but untested

## Environment Variables

| Variable | Description | Default |
|----------|-------------|---------|
| `PICO_SDK_PATH` | Pico SDK location | `~/pico/pico-sdk` |
| `CMAKE_PREFIX_PATH` | Qt6 installation prefix | Auto-detected |
| `NINJA_JOBS` | Parallel build jobs | CPU count |
| `VERBOSE` | Verbose build output | 0 |

## Updating Dependencies

### Pico SDK
```bash
cd ~/pico/pico-sdk
git pull
git submodule update --init --recursive
```

### Qt6 (Debian)
```bash
sudo apt update && sudo apt upgrade qt6-base-dev qt6-declarative-dev qt6-tools-dev
```

### ARM GCC
```bash
sudo apt update && sudo apt upgrade gcc-arm-none-eabi
```

## Support

For build issues:
1. Check [Troubleshooting](#troubleshooting)
2. Review CMake output: `cmake --build build -- VERBOSE=1`
3. Check logs in `~/.config/PicoLab/logs/`
4. Open GitHub issue with build log