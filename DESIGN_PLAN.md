# PicoLab interface design

## Workspace

Use persistent docks for the Project Explorer, Output, Problems, Debugger, and Peripherals. Keep the editor as the main work surface. Use the Welcome screen for recent projects, project creation, and toolchain setup. Surface detailed failures in Output and add file and line navigation to Problems when diagnostics have source locations.

## Common workflows

- Keep project creation in the wizard and expose project-specific choices there. Templates with board-specific firmware should select their target board automatically.
- Treat Build, Emulate, and Flash as distinct actions. Display the active project and show when a command is running or has failed.
- Keep debugger controls close to register and peripheral state. Indicate the difference between paused and stopped emulation.
- Name controls by their effect. In Flight Monitor the example simulation exposes editable gains, while project firmware owns its own gains.

## Visual conventions

Use the application's system, light, and dark theme options. Keep editable values readable against the panel background, preserve keyboard focus indicators, and leave room for labels and units. Use color with text or another visible indicator for warnings and state changes. When a control can only work in a particular mode, show it in that mode and explain its scope.

## Flight Monitor

Group attitude, motor outputs, flight state, plots, and tuning by task. In example mode, staged edits apply when the user clicks **Apply to Example Sim**. In project firmware mode, prioritize observation of the running firmware. The hardware examples expose their own controls and wiring guides.
