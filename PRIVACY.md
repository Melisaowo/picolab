# Privacy Statement

**Last updated:** 2026-11-23

---

## Summary

**PicoLab collects, stores, and transmits zero personal data.** It is a fully offline desktop application.

---

## What PicoLab Does

| Data Type | Collected? | Stored Locally? | Sent Anywhere? |
|-----------|------------|-----------------|----------------|
| Personal identifiers (name, email, etc.) | ❌ No | ❌ No | ❌ No |
| Usage statistics / telemetry | ❌ No | ❌ No | ❌ No |
| Crash reports / error logs | ❌ No | ✅ Yes (local logs only) | ❌ No |
| Project files & source code | ❌ No | ✅ Yes (user-chosen location) | ❌ No |
| Editor preferences (font, theme, etc.) | ❌ No | ✅ Yes (local config file) | ❌ No |
| Build paths & toolchain settings | ❌ No | ✅ Yes (local config file) | ❌ No |
| Recent projects list | ❌ No | ✅ Yes (local config file) | ❌ No |
| Window geometry / UI state | ❌ No | ✅ Yes (local config file) | ❌ No |

---

## What PicoLab Does NOT Do

- ❌ No analytics, telemetry, or usage tracking
- ❌ No update checks (check GitHub releases manually)
- ❌ No crash reporting to external servers
- ❌ No AI / LLM API calls
- ❌ No cloud synchronization
- ❌ No account system or login
- ❌ No network connections initiated by the app itself
- ❌ No connection to any server operated by the PicoLab developers

---

## Local Data Storage

All data stays on your machine:

```
<app-directory>/data/
├── config/           # PicoLab.ini (QSettings, INI format)
├── projects/         # Default project location (user-changeable)
├── builds/           # Build artifacts
├── logs/             # Application logs (rotated, plain text)
├── cache/            # Temporary cache files
├── templates/        # User-added templates
└── resources/        # User-added resources
```

The `<app-directory>` defaults to the folder containing the PicoLab executable (portable mode). You can override with `--config <path>`.

---

## Configuration File (PicoLab.ini)

Stored at `<app-dir>/data/config/PicoLab.ini`. Contains only:
- Editor preferences (font, colors, tab size)
- Build settings (tool paths, build type, jobs)
- Simulation settings (physics timestep, visualization options)
- UI state (window size, dock positions, recent projects)

**No passwords, tokens, or secrets are ever stored.** If you need API keys for external tools, use environment variables.

---

## Logs

Logs are written to `<app-dir>/data/logs/PicoLab.log`. They contain:
- Application start/stop timestamps
- Build command lines and output
- Error messages for debugging
- **No personal data, file contents, or project source code**

---

## External Tools

PicoLab may invoke these user-configured external tools:
- **CMake / Ninja / ARM GCC** — for building (no data sent)
- **picotool** — for flashing/verifying (communicates with Pico over USB only)
- **git** — if you use version control (user-initiated)

None of these are bundled; you install and configure them yourself.

---

## Children's Privacy

PicoLab is not directed at children under 13. It does not knowingly collect any personal information from anyone.

---

## Changes to This Policy

If future versions add any data collection (e.g., optional crash reporting), this document will be updated and the change will be highlighted in release notes. Your explicit opt-in will be required.

---

## Contact

For privacy questions, open an issue on GitHub or use GitHub's private vulnerability reporting (Security tab).

---

**This project has no connection to any personal server, home lab, or developer infrastructure.**