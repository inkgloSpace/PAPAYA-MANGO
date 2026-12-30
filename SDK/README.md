# Papaya Mango SDK

**Build your own applications for Papaya Mango.**

Papaya Mango is a reconfigurable Eurorack module with eight programmable CV outputs, four bipolar CV inputs, a color display and MIDI input/output. The SDK is designed to give developers direct access to this hardware through a lightweight native application framework.

Create a clock, sequencer, modulation source or another musical instrument using the same hardware platform. Applications are standalone firmware images rather than plugins; a Papaya Mango device runs one application at a time.

## Development environment

- C and freestanding C++17 (native Arm Cortex-M4)
- Arm GNU Toolchain, CMake and a supported build generator
- VS Code or another editor of your choice
- Portable Python-based application packaging
- USB application updates using the `.papaya` format


## Quick start

Download or clone the [Papaya Mango repository](https://github.com/inkgloSpace/PAPAYA-MANGO) and open the `SDK` directory. Follow [Getting started](docs/DEVELOPER_GUIDE.md) to set up your computer, generate your first application and build a `.papaya` file from VS Code or the terminal.

## Documentation

| Guide | What you will learn |
|---|---|
| [Getting started](docs/DEVELOPER_GUIDE.md) | Create, edit, build and inspect your first application |
| [Environment setup](docs/ENVIRONMENT_SETUP.md) | Install and verify the development tools on macOS, Windows and Linux |
| [Hardware reference](docs/HARDWARE_REFERENCE.md) | MCU, peripherals, pin assignments and signal conventions |
| [License](docs/LICENSE_AND_DEPENDENCIES.md) | SDK license and dependencies |
| [Application identity](docs/APPLICATION_IDENTITY.md) | UUID identity, versioning and package inspection |
| [Persistent presets](docs/STORAGE.md) | Save, load and transfer presets |
| [Portable preset format](docs/PRESET_FORMAT.md) | PMP2 interchange specification and host tools |
| [Platform compatibility](docs/PLATFORM_CONTRACT.md) | Application image constraints, memory budgets and recovery |
| [API reference](docs/API_REFERENCE.md) | Available platform, time, CV, DAC, calibration, MIDI, display, controls and optional timer helper |
| [API design](docs/API_DESIGN.md) | Programming model, resource ownership and API conventions |
| [Real-time applications](docs/REALTIME_AND_DATA.md) | Timing, resource ownership and safe persistent data access |
| [Application validation](docs/VALIDATION_AND_RELEASE.md) | Testing and preparing an application for distribution |

## Version 0.2.0

New applications receive a persistent UUID automatically, without registration. The optional Storage API provides application-scoped presets, dynamic shared capacity, and portable .pmp files with a compatible bootloader. The SDK includes nine examples, a C/C++ project generator, optional peripheral drivers and a .papaya packaging and inspection toolchain. See [persistent presets](docs/STORAGE.md) for bootloader compatibility and safe SPI ownership.

Choose your own signal processing rate and interrupt architecture. Applications link the SDK into their own firmware; there is no mandatory scheduler or background runtime.

The SDK is available under the [MIT License](LICENSE), including for commercial and closed-source applications. See [validation and known limitations](docs/VALIDATION_AND_RELEASE.md) and [application identity](docs/APPLICATION_IDENTITY.md) before distributing an app.

Only install applications from trusted sources. Native applications have direct hardware access; the platform does not provide a runtime sandbox.
