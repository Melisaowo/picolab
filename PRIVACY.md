# Privacy

PicoLab is a local desktop application. It has no PicoLab account, analytics, crash-upload service, or cloud project storage.

## Local files

By default, PicoLab uses a `data` directory next to the executable. Start it with `--config /path/to/data` to choose another writable directory. Project source is stored in the location you select. PicoLab stores preferences, tool paths, recent project paths, build output, and logs locally. Build and application logs can contain local paths, command arguments, or diagnostics derived from project source. Review them before sharing.

## Network and devices

Building a project runs external tools declared by the project. CMake, Git, the Pico SDK, and their dependencies can contact the network to obtain sources or tools. External documentation links open in your browser. USB and serial operations exchange data with the selected board.

Enabling the GDB server opens a debugger TCP port. It can expose emulator state to clients that can reach it. See [Security](SECURITY.md) for the trust boundary.

The Pico W quadcopter example serves its control page from the board on its local Wi-Fi network. The network passphrase is compiled into the firmware from `ap_config.h`. Keep that file and the firmware binary private when they contain a passphrase you use. The browser sends flight commands to the board on that network.
