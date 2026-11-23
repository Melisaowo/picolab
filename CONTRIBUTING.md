# Contributing to PicoLab

Thank you for considering a contribution! 🎉

---

## Quick Start

1. **Fork** the repository
2. **Create a branch**: `git checkout -b feature/my-feature`
3. **Make changes** (follow code style below)
4. **Test**: `cmake --build build --parallel && ctest --output-on-failure`
5. **Submit a Pull Request**

---

## Code Style

- **Language**: C++20
- **Framework**: Qt 6 conventions
- **Formatting**: `clang-format` (config in `.clang-format` if present, else Qt style)
- **Documentation**: Doxygen for public APIs
- **Naming**:
  - Classes: `PascalCase` (e.g., `ProjectManager`)
  - Methods: `camelCase` (e.g., `openProject()`)
  - Variables: `camelCase` with `m_` prefix for members (e.g., `m_projectManager`)
  - Constants: `SCREAMING_SNAKE_CASE`
  - Files: `lowercase.cpp` / `lowercase.h`

---

## Commit Messages

Use conventional commits:
```
type(scope): short description

Longer description if needed.

Fixes #123
```

Types: `feat`, `fix`, `docs`, `style`, `refactor`, `test`, `chore`, `build`, `ci`

---

## What to Contribute

### ✅ Welcome
- Bug fixes
- New project templates (add to `projecttemplate.cpp`)
- Emulator peripheral implementations
- Documentation improvements
- Test coverage
- UI/UX polish
- Translation files (`.ts` in `resources/translations/`)

### ❌ Not Accepting (Yet)
- New major features without prior discussion (open an issue first)
- Platform-specific code without cross-platform abstraction
- Dependencies not in the approved list (Qt, CMake, Ninja, Pico SDK)

---

## Pull Request Checklist

- [ ] Code compiles without warnings (`-Wall -Wextra -Wpedantic`)
- [ ] All tests pass (`ctest --output-on-failure`)
- [ ] New code has tests (unit or integration)
- [ ] Documentation updated (README, ARCHITECTURE.md, or inline)
- [ ] No hardcoded paths, credentials, or personal data
- [ ] Follows existing code patterns in the codebase

---

## Licensing Your Contributions

By submitting a PR, you agree that your contributions will be licensed under the **MIT License** (same as the project), unless otherwise stated in the PR.

---

## Development Setup

```bash
# Clone your fork
git clone https://github.com/<your-fork>/picolab.git
cd picolab

# Install dependencies (see README.md)

# Configure
cmake -B build -GNinja -DCMAKE_BUILD_TYPE=Debug -DPICOLAB_BUILD_TESTS=ON

# Build
cmake --build build --parallel

# Run tests
cd build && ctest --output-on-failure

# Run app
./build/bin/PicoLab
```

---

## Architecture Overview

See [ARCHITECTURE.md](ARCHITECTURE.md) for module diagram and design principles.

Key modules:
- `src/core/` — Config, logging, paths, utils, version
- `src/editor/` — Code editor, syntax highlighting, completion
- `src/project/` — Project management, templates, wizard
- `src/build/` — CMake/Ninja integration, build parsing, flash tools
- `src/emulator/` — CPU, memory, peripherals, devices, GDB RSP
- `src/circuit/` — Schematic editor, components, analyzer (planned)
- `src/simulation/` — Physics, MAVLink, firmware bridge (planned)
- `src/ui/` — MainWindow, docks, dialogs, welcome view
- `src/debug/` — Debugger integration (planned)

---

## Questions?

Open a GitHub Discussion or issue. We're happy to help!