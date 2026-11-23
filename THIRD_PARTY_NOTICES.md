# Third-Party Notices

This project includes or depends on the following third-party components. Each component's license is included below.

---

## Qt 6 (LGPL v3 / GPL v3 / Commercial)

**Used by:** PicoLab (entire application — GUI, core, network, OpenGL, QML, test framework)

**License:** GNU Lesser General Public License v3.0 (LGPL-3.0), with static linking exception via Qt Commercial License, or GPL v3.

**Source:** https://www.qt.io/download-open-source

**Required Notice:**
> This application uses the Qt framework. Qt is licensed under the LGPL v3. You may use, modify, and distribute this application under the terms of the LGPL v3, provided that:
> 1. You dynamically link to Qt libraries (standard on Linux/macOS/Windows).
> 2. You provide a way for users to replace the Qt libraries with their own builds.
> 3. You include this notice and a copy of the LGPL v3 license.
>
> Full LGPL v3 text: https://www.gnu.org/licenses/lgpl-3.0.txt

**Attribution:** The Qt Company Ltd.

---

## Pico SDK (BSD-3-Clause)

**Used by:** PicoLab project templates and build system integration (not bundled — user provides their own copy)

**License:** BSD-3-Clause

**Source:** https://github.com/raspberrypi/pico-sdk

**License Text:**
```
Copyright (c) 2020-2024, Raspberry Pi (Trading) Ltd.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice,
   this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```

---

## ARM GNU Toolchain (GPL-3.0-with-GCC-exception)

**Used by:** PicoLab build system (ARM GCC compiler for cross-compilation)

**License:** GPL-3.0 with GCC Runtime Library Exception

**Source:** https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm/downloads

**Note:** This is a build-time dependency only. The GPL exception permits distributing binaries compiled with it under any license.

---

## CMake (BSD-3-Clause)

**Used by:** PicoLab build system

**License:** BSD-3-Clause

**Source:** https://cmake.org/licensing/

---

## Ninja (Apache-2.0)

**Used by:** PicoLab build system

**License:** Apache-2.0

**Source:** https://ninja-build.org/

---

## tinyusb (BSD-3-Clause)

**Used by:** Pico SDK (transitive dependency via Pico SDK — not bundled in PicoLab)

**License:** BSD-3-Clause

**Source:** https://github.com/hathach/tinyusb

---

## CMSIS (Apache-2.0)

**Used by:** Pico SDK (transitive dependency via Pico SDK)

**License:** Apache-2.0

**Source:** https://github.com/ARM-software/CMSIS_5

---

## Project Templates (MIT)

**Used by:** PicoLab built-in project templates (Blink, Button, PWM, ADC, I2C, SPI, UART, Timer, Interrupts, Motor, MPU6050)

**License:** MIT (same as PicoLab)

**Source:** Original code written for PicoLab

---

## Icon (picolab.svg) (MIT)

**Used by:** PicoLab application icon

**License:** MIT (same as PicoLab)

**Source:** Original artwork created for PicoLab

---

## Summary of License Compatibility

| Component | License | Compatible with MIT? | Notes |
|-----------|---------|---------------------|-------|
| Qt 6 | LGPL-3.0 | Yes (with dynamic linking) | Must allow user to swap Qt libs |
| Pico SDK | BSD-3-Clause | Yes | Not bundled — user provides |
| ARM GCC | GPL-3.0 + exception | Yes (toolchain only) | Build-time only |
| CMake | BSD-3-Clause | Yes | Build-time only |
| Ninja | Apache-2.0 | Yes | Build-time only |
| tinyusb | BSD-3-Clause | Yes | Via Pico SDK |
| CMSIS | Apache-2.0 | Yes | Via Pico SDK |
| Project templates | MIT | Yes | Original |
| Icon | MIT | Yes | Original |

---

**Last updated:** 2026-11-23