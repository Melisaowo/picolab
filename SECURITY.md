# Security policy

Report vulnerabilities privately through the repository's **Security → Report a vulnerability** flow. Include the affected version, what the issue exposes or changes, and a minimal reproduction. Keep credentials and unrelated project data out of the report. [Private vulnerability reporting](https://github.com/Melisaowo/picolab/security/advisories/new)

## Supported releases

The latest release receives security fixes. The previous release is eligible for critical fixes. See [GitHub Releases](https://github.com/Melisaowo/picolab/releases) for published versions.

## Trust boundaries

- Build trusted projects with trusted SDK and toolchain installations. CMake projects can execute commands as the user running PicoLab.
- The optional GDB server listens on TCP, by default on port 3333. It has no debugger authentication and can bind to all interfaces. Enable it on a trusted or isolated network and stop it when finished.
- The Pico W quadcopter example uses a WPA2 access point and a local HTTP control page. Give it a unique passphrase and keep the configured source and compiled firmware private. Anyone permitted on that network should be treated as trusted.
- Third-party vulnerabilities in Qt, the Pico SDK, or toolchains should also be reported to the relevant upstream project.

For general project issues, use the [issue tracker](https://github.com/Melisaowo/picolab/issues).
