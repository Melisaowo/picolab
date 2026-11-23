# PicoLab Architecture

## Overview

PicoLab follows a modular architecture with clear separation of concerns. The application is built around a core library and several independent modules that communicate through well-defined interfaces.

## Module Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                        PicoLab Application                       │
├─────────────────────────────────────────────────────────────────┤
│  ┌─────────┐  ┌─────────┐  ┌─────────┐  ┌─────────┐             │
│  │  Core   │  │ Editor  │  │ Project │  │  Build  │             │
│  │ Library │  │ Module  │  │ Module  │  │ Module  │             │
│  └────┬────┘  └────┬────┘  └────┬────┘  └────┬────┘             │
│       │            │            │            │                  │
│       └────────────┴─────┬───────┴────────────┘                  │
│                          ▼                                       │
│              ┌─────────────────────┐                             │
│              │   Application UI    │                             │
│              │  (MainWindow, Docks)│                             │
│              └──────────┬──────────┘                             │
│                         │                                        │
│       ┌─────────────────┼─────────────────┐                      │
│       ▼                 ▼                 ▼                      │
│  ┌─────────┐      ┌─────────┐      ┌─────────┐                 │
│  │Emulator │      │ Circuit │      │Simulation│                │
│  │ Module  │      │ Module  │      │ Module  │                 │
│  └────┬────┘      └────┬────┘      └────┬────┘                 │
│       │                │                │                        │
│       └────────────────┴────────────────┘                        │
│                          │                                        │
│              ┌───────────┴───────────┐                           │
│              │   Shared Interfaces   │                           │
│              │  (Signals/Slots,      │                           │
│              │   Data Models)        │                           │
│              └───────────────────────┘                           │
└─────────────────────────────────────────────────────────────────┘
```

## Core Module

### Responsibilities
- Configuration management (INI-based with QSettings)
- Structured logging with multiple levels
- Path management (cross-platform)
- Utility functions (strings, files, processes, JSON, versions)
- Version information

### Key Classes
- `Config` - Singleton configuration manager with typed accessors
- `Logger` - Thread-safe logging with file/console output and handlers
- `Paths` - Standardized path resolution for app data, config, logs, projects
- `utils` - Namespace with string, file, process, JSON, version utilities

### Data Flow
```
User Settings → Config → QSettings (INI) → Disk
Application Events → Logger → File + Console + UI Handler
```

## Editor Module

### Responsibilities
- Code editing with syntax highlighting
- Document management
- Find/Replace functionality
- Code completion
- Editor state management

### Key Classes
- `Editor` - High-level editor controller wrapping widget and document
- `EditorWidget` - QPlainTextEdit-based widget with line numbers, highlighting
- `SyntaxHighlighter` - QSyntaxHighlighter for C/C++/CMake/Python/JSON/Markdown
- `TextDocument` - Document model with search/replace, encoding, line endings
- `FindReplaceDialog` - Modeless find/replace dialog
- `CompletionProvider` - Basic code completion
- `EditorManager` - Manages multiple editor instances

### Editor Widget Architecture
```
EditorWidget (QPlainTextEdit)
├── LineNumberArea (QWidget) - Paint line numbers
├── SyntaxHighlighter - Per-language highlighting rules
├── CompletionProvider - Triggered by Ctrl+Space
└── TextDocument - Content model
```

### Syntax Highlighting
Languages supported:
- **C/C++** - Keywords, types, functions, numbers, strings, comments, preprocessor
- **CMake** - Commands, variables, strings, comments
- **Python** - Keywords, strings (triple-quoted), comments
- **JSON** - Keys, strings, numbers, literals
- **Markdown** - Headers, bold, italic, code, links

## Project Module

### Responsibilities
- Project creation, loading, saving
- Project templates with variable substitution
- Build target configuration
- Per-project settings overrides
- Recent projects management

### Key Classes
- `Project` - Project model with metadata, sources, build targets
- `ProjectManager` - Project lifecycle and recent projects
- `ProjectTemplate` - Template engine with file generation
- `ProjectSettings` - Per-project toolchain/editor/simulation overrides

### Project Structure
```
project.picolab (JSON)
├── metadata (name, version, author, type)
├── sourceFiles (relative paths)
├── buildTargets (name, type, sources, includes, libs)
├── activeBuildTarget
├── buildType
├── picoSdkPath
└── overrides (toolchain, editor, simulation)
```

### Template System
Templates use `{{VARIABLE}}` substitution:
- `{{PROJECT_NAME}}` - Project name
- `{{PROJECT_NAME_LOWER}}` - Lowercase
- `{{PROJECT_NAME_UPPER}}` - Uppercase
- `{{DATE}}` - Current date
- `{{YEAR}}` - Current year

Built-in templates: Blink, Button, GPIO, PWM, ADC, I2C, SPI, UART, Timer, Interrupts, Motor, MPU6050

## Build Module

### Responsibilities
- CMake configuration generation
- Build process execution (configure, build, clean, rebuild)
- Output parsing (errors, warnings, progress)
- Artifact discovery (.elf, .uf2, .bin, .hex, .map)
- Toolchain management

### Key Classes
- `BuildManager` - Orchestrates build actions
- `BuildProcess` - QProcess wrapper for CMake/Ninja
- `BuildParser` - Parses compiler/linker output
- `BuildConfig` - Generates CMakeLists.txt from project model
- `CMakeGenerator` - Toolchain files, presets, pico_sdk_import.cmake

### Build Flow
```
Project → BuildConfig → CMakeLists.txt
    ↓
BuildManager → BuildProcess (cmake -S . -B build -G Ninja)
    ↓
BuildProcess → BuildParser (parse output)
    ↓
BuildProcess (cmake --build build -jN)
    ↓
Artifacts (.elf, .uf2) → BuildManager → UI
```

### Output Parsing
Recognizes:
- GCC/Clang errors/warnings: `file:line:col: error: message`
- Ninja progress: `[3/10]` or `[30%]`
- CMake configure steps
- Linker errors

## Emulator Module (In Development)

### Responsibilities
- ARM Cortex-M0+ CPU emulation
- RP2040 memory map (Flash, RAM, Peripherals, PPB)
- Peripheral models (GPIO, Timer, UART, SPI, I2C, ADC, PWM, Watchdog, Clocks)
- Device models (MPU6050)
- Execution control (run, pause, step, reset)
- Register/memory inspection

### Architecture
```
Emulator (QObject)
├── CPU Core (interpreter/JIT)
├── Memory Manager (regions with callbacks)
├── Peripherals
│   ├── GPIO (30 pins, functions, pulls, IRQs)
│   ├── Timer (64-bit time, 4 alarms)
│   ├── UART (2 instances)
│   ├── SPI (2 instances)
│   ├── I2C (2 instances)
│   ├── ADC (5 channels + temp sensor)
│   ├── PWM (8 slices)
│   ├── Watchdog
│   └── Clocks
└── Devices
    └── MPU6050 (I2C slave, register-level)
```

### Memory Map (RP2040)
| Region | Base | Size | Type |
|--------|------|------|------|
| Flash | 0x10000000 | 2MB | Executable |
| RAM | 0x20000000 | 264KB | Read/Write |
| Peripherals | 0x40000000 | 1MB | Memory-mapped I/O |
| PPB | 0xE0000000 | 1MB | Core peripherals |

### Peripheral Register Access
Peripherals are accessed via memory-mapped I/O. The emulator intercepts reads/writes to peripheral address ranges and routes them to the appropriate peripheral model.

### MPU6050 Emulation
- Full register map (0x00-0x75)
- I2C slave interface
- Sensor data simulation (accel, gyro, temp)
- Configurable ranges (±2g/±4g/±8g/±16g, ±250/±500/±1000/±2000 dps)
- WHO_AM_I returns 0x68

## Circuit Module (Planned)

### Responsibilities
- Visual schematic editor
- Component library management
- Netlist generation
- SPICE-like simulation integration
- Real-time value display

### Architecture
```
CircuitEditor (QGraphicsView)
├── CircuitScene (QGraphicsScene)
│   ├── ComponentItem (QGraphicsItem)
│   ├── WireItem (QGraphicsPathItem)
│   └── PinItem (QGraphicsItem)
├── ComponentLibrary
│   ├── Passive (R, C, L)
│   ├── Semiconductor (LED, Diode, Transistor)
│   ├── MCU (Pico, GPIO headers)
│   └── Sensors/Actuators (MPU6050, Motor, Servo)
├── NetlistGenerator (SPICE format)
└── SimulatorBridge (ngspice/Xyce)
```

## Simulation Module (Planned)

### Responsibilities
- Rigid-body physics (position, velocity, orientation)
- Quadcopter dynamics (4 motors, props, ESCs, frame, battery)
- Aerodynamics (thrust, torque, drag)
- Sensor simulation (IMU, barometer, GPS)
- 3D visualization (OpenGL)

### Quadcopter Model
```
Physics Engine (fixed timestep 1ms)
├── State Vector (pos, vel, quat, ang_vel)
├── Forces
│   ├── Gravity
│   ├── Motor Thrust (4x)
│   ├── Aerodynamic Drag
│   └── Ground Effect
├── Integration (RK4/Semi-implicit Euler)
└── Sensor Models
    ├── IMU (MPU6050 via emulator)
    ├── Barometer
    └── GPS
```

### Closed-Loop Integration
```
Physics → IMU Sensor Model → Emulator I2C → Firmware
    ↑                                        │
    │        Motor PWM Commands ←────────────┘
    │              (Emulator GPIO/PWM)
    └────────────────────────────────────────┘
```

## UI Module

### Responsibilities
- Main application window
- Dockable panels (Project Explorer, Output Console, Problems)
- Tabbed editor area
- Menus, toolbars, status bar
- Dialogs (Settings, About, New Project)
- Welcome view

### Key Classes
- `MainWindow` - Central coordinator
- `ProjectExplorer` - QTreeView with QFileSystemModel
- `OutputConsole` - QPlainTextEdit with filtering
- `ProblemsPanel` - QTreeWidget for build errors/warnings
- `WelcomeView` - Start page with recent projects
- `SettingsDialog` - Tabbed configuration
- `AboutDialog` - Version, license, credits

### Dock Layout
```
┌─────────────────────────────────────────┐
│ Menu Bar                                │
├─────────┬───────────────────────────────┤
│ Project │                               │
│Explorer │      Editor Tabs              │
│         │                               │
├─────────┼───────────────────────────────┤
│ Output  │ Problems                      │
│ Console │ Panel                         │
│(tabbed) │(tabbed)                       │
├─────────┴───────────────────────────────┤
│ Status Bar                              │
└─────────────────────────────────────────┘
```

## Data Models

### Project Metadata
```cpp
struct Metadata {
    QString name, displayName, description, version, author, license;
    Type type;  // Empty, Executable, Library, PicoApplication, PicoLibrary
    QDateTime created, modified;
    QStringList tags;
};
```

### Build Target
```cpp
struct BuildTarget {
    QString name;
    Type type;
    QStringList sources, includes, definitions, compileOptions, linkLibraries;
    QString outputName;
};
```

### Build Result
```cpp
struct BuildResult {
    BuildStatus status;  // Idle, Configuring, Building, Cleaning, Success, Failed
    int exitCode;
    QString output, errorOutput;
    qint64 durationMs;
    QStringList artifacts;  // .elf, .uf2 paths
};
```

### Emulator State
```cpp
struct Registers {
    uint32_t r[16];  // R0-R15
    uint32_t xpsr;
};

struct Gpio::PinState {
    Function function;
    bool outputValue, inputValue;
    Pull pull;
    bool inputEnabled, outputEnabled;
    bool irqEnabled;
    uint32_t irqFlags;
};
```

## Communication Patterns

### Signals/Slots (Qt)
Primary communication mechanism between modules:
- `EditorManager::editorCreated(Editor*)`
- `ProjectManager::projectOpened(Project*)`
- `BuildManager::buildFinished(BuildResult)`
- `Emulator::stateChanged(State)`

### Shared Data
- `Config` singleton for global settings
- `Project` object passed between modules
- `BuildResult` for build output

### Thread Safety
- Core modules are thread-safe (Logger, Config with mutex)
- UI modules run on main thread
- Build process runs in separate QProcess
- Emulator designed for worker thread (future)

## Extension Points

### Adding a Language to Editor
1. Add `SyntaxHighlighter::Language` enum value
2. Add highlighting rules in `initializeRules()`
3. Add file extension detection in `Editor::openFile()`

### Adding a Project Template
1. Add `TemplateInfo` in `ProjectTemplate::builtInTemplates()`
2. Add file templates with `{{VARIABLE}}` substitution
3. Template appears in New Project dialog

### Adding a Peripheral to Emulator
1. Create class in `src/emulator/peripherals/`
2. Implement register interface
3. Register in `Emulator` constructor
4. Add memory map region in `Memory`

### Adding a Build Tool
1. Extend `BuildConfig::Config` with tool settings
2. Update `CMakeGenerator` for toolchain
3. Add parser patterns in `BuildParser`

## Performance Considerations

- **Editor**: QPlainTextEdit handles large files well; syntax highlighting is block-based
- **Build**: Ninja for parallel builds; limit jobs to 2 on RPi 4 (4GB RAM)
- **Emulator**: Interpreter mode for development; JIT for production
- **Simulation**: Fixed timestep; decouple physics from rendering
- **Memory**: Use object pools for frequently allocated objects

## Future Architecture Evolution

1. **Plugin System** - Dynamic loading of language/peripheral/templates
2. **Remote Build** - Offload compilation to more powerful machine
3. **Headless Mode** - CI/CD integration without UI
4. **Multi-project Workspace** - Simultaneous projects
5. **Scripting API** - Python/JavaScript for automation