# Contributing to PicoLab

Read the [build guide](BUILD.md) and [code of conduct](CODE_OF_CONDUCT.md) before opening a change. For vulnerabilities, use the [private reporting process](SECURITY.md).

## Development workflow

1. Fork the repository and create a branch from `master`.
2. Build the desktop application and reproduce the behavior you want to change. See [architecture](ARCHITECTURE.md) for module ownership.
3. Make the smallest coherent change and update relevant documentation. For emulator and firmware changes, include the board, Pico SDK version, and any fixture needed to reproduce the result.
4. Build and run the relevant CTest targets. Report failures and skips you observed. UI tests can run headless as described in the [build guide](BUILD.md).
5. Open a pull request with the motivation, affected workflows, and verification results. Include a screenshot for visible UI changes when it helps review.

Use C++20 and the surrounding Qt conventions for desktop code. Embedded examples use the Pico SDK and C. Follow the repository's `.clang-format` where applicable. Use concise commit messages such as `fix(simulation): populate PID tuning fields`.

## Templates and firmware

Project templates are configured in [the project module](src/project). The Pico W quadcopter wizard entry packages the files listed in [quadtemplates.qrc](src/project/quadtemplates.qrc). Edit its source in [examples](examples) so the standalone build and wizard use the same files. Keep hardware wiring and pin assignments in sync with the firmware. Clearly identify bench tests and any physical flight tests you actually ran.

## Release verification

Set the desktop version in [CMakeLists.txt](CMakeLists.txt), update the [changelog](CHANGELOG.md), and build and test. Verify the app reports the new version and record known limitations. Publishing a version tag triggers the [release artifact workflow](.github/workflows/artifacts.yml). Check that its Linux archive is attached to the GitHub release.

Contributions are distributed under the project's [MIT license](LICENSE) unless the contribution identifies a different upstream license. Keep third-party copyright and license notices with vendored source.
