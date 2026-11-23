# Security Policy

## Reporting a Vulnerability

**Please do not open public issues for security vulnerabilities.**

Use **GitHub Private Vulnerability Reporting**:
1. Go to the **Security** tab of this repository
2. Click **"Report a vulnerability"**
3. Fill in the details

We will acknowledge receipt within 7 days and work on a fix.

---

## Supported Versions

| Version | Supported |
|---------|-----------|
| Latest release | ✅ Yes |
| Previous release | ⚠️ Critical fixes only |
| Older | ❌ No |

---

## Security Considerations

### What PicoLab Does
- Reads/writes local project files (user-controlled)
- Executes build tools (CMake, Ninja, ARM GCC) in user-specified directories
- Communicates with Pico hardware via USB (picotool, UF2 drag-and-drop)
- Opens serial ports for monitoring (user-initiated)

### What PicoLab Does NOT Do
- No network listeners / servers
- No automatic code execution from untrusted sources
- No plugin system that loads arbitrary code
- No eval/interpret of user data as code

### Threat Model
| Threat | Mitigation |
|--------|------------|
| Malicious project file | Projects are plain CMake + source; review before building |
| Supply chain (dependencies) | Pinned Qt, CMake, Ninja versions; Pico SDK user-provided |
| USB device spoofing | picotool verifies device; UF2 only writes to RPI-RP2 volume |
| Path traversal | Paths normalized via `QDir::cleanPath` |

---

## Disclosure Timeline

1. **Day 0**: Vulnerability reported privately
2. **Day 1–7**: Acknowledgment + initial assessment
3. **Day 7–30**: Fix development + testing
4. **Day 30–60**: Release patched version + public advisory (CVE if applicable)
5. **Ongoing**: Backport to supported versions

---

## Scope

This policy covers the PicoLab application code in this repository. It does **not** cover:
- Pico SDK (report to raspberrypi/pico-sdk)
- Qt framework (report to The Qt Company)
- ARM GCC toolchain (report to ARM)
- Your operating system / hardware

---

## Contact

For questions about this policy, open a GitHub Discussion or use the Security tab.