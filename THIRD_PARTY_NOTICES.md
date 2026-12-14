# Third-party notices

PicoLab's original application code, artwork, and templates are distributed under the [MIT license](LICENSE). Third-party components retain their upstream terms.

| Component | Use and terms |
| --- | --- |
| Qt 6 | PicoLab links dynamically to Qt. Qt modules may be available under LGPLv3, GPL, or commercial terms. The Linux archive uses system Qt libraries. The AppImage bundles the Qt shared libraries. [Qt licensing](https://www.qt.io/licensing/open-source-lgpl-obligations) |
| Pico SDK | Firmware templates and build integration use a separately installed SDK. The SDK repository provides its BSD-3-Clause license and component notices. [Pico SDK source and license](https://github.com/raspberrypi/pico-sdk) |
| ARM GNU Toolchain | External firmware compiler. GCC is licensed under the GPL, with the GCC Runtime Library Exception for eligible runtime parts. [GCC licenses](https://gcc.gnu.org/onlinedocs/libstdc++/manual/license.html) |
| CMake and Ninja | External build tools. [CMake licensing](https://cmake.org/licensing/) · [Ninja license](https://github.com/ninja-build/ninja/blob/master/COPYING) |
| lwIP, CYW43 driver, TinyUSB, and CMSIS | Firmware components obtained through the Pico SDK or the toolchain. Consult the license and notices in the exact SDK checkout used to build the firmware. |
| DHCP server | MIT-licensed MicroPython DHCP server from the Raspberry Pi Pico examples, vendored for the Pico W quadcopter template. Copyright (c) Damien P. George. The vendored source keeps its copyright headers and license. [Vendored license](examples/pico-w-quadcopter/dhcpserver/LICENSE) |

If redistributing a build with third-party runtime libraries or firmware dependencies bundled, retain the applicable licenses and notices for those components.

The PicoLab 1.5.1 AppImage uses the Qt 6.8.3 shared libraries under LGPLv3. The corresponding unmodified Qt source is available from the [Qt 6.8.3 source archive](https://download.qt.io/archive/qt/6.8/6.8.3/single/qt-everywhere-src-6.8.3.tar.xz). The Qt license texts and the ICU notice are included in `usr/share/doc/picolab/licenses`. Use `--appimage-extract` to unpack the image and run `squashfs-root/AppRun` after replacing compatible shared libraries under `squashfs-root/usr/lib`.
