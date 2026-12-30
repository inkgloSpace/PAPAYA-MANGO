# Application validation
Before distributing an application for Papaya Mango, verify its behavior on the supported hardware revision, build environment and application update interface. Passing compilation alone does not establish hardware compatibility.

## Build and installation
- Build on a clean development environment; record the toolchain and SDK versions.
- Check vector placement, application payload size, available RAM including stack and buffers, and packaging integrity.
- Inspect the application package using `tools/inspect_package.py`; verify application identity, compatible hardware revision and recovery to a known-good `.papaya` image.
- Test cold power-on, repeated restarts and interrupted updates on dedicated test hardware with backups.

## Hardware and runtime
- Verify safe output levels on startup, stop, fault and reset; test only with output cables disconnected until voltage levels are confirmed.
- Measure all active output channels and supported voltage ranges; verify enabled CV inputs, display, encoder/FN and MIDI interfaces.
- Test timing under both light and worst-case workloads. Measure actual sample cadence, phase, long-term tempo, missed deadlines and worst-case execution margin.
- Test transport start/stop, external synchronization, MIDI note cleanup, queue limits and simultaneous interface activity as applicable.
- For applications with supported persistent storage access, test data isolation, failed writes, low capacity and recovery without altering other applications' data or device calibration.
- Retest after changes to timing, peripheral ownership, toolchain or SDK version.

## Distribution
Provide the compatible `.papaya` application file, clear application name and version, supported board revisions, installation instructions, controls, known limitations and recovery steps. Include licenses and attribution for any redistributed dependencies. Do not distribute raw internal flash images or instruct users to mass-erase a module.

Only claim capabilities that have been tested. Application integrity checks do not authenticate the publisher or isolate native code. Encourage users to install trusted applications and keep backups.

## SDK v0.2.0: validation and known limitations

- All nine examples and generated C/C++ projects pass cross-compilation and package integrity checks with Arm GNU GCC 14.2.1 and CMake/Make on Linux. The software suite includes host logic and ARM instruction-level peripheral models, including timer fault handling, display transfers, calibration conversion, MIDI and protected memory boundaries.
- A 20 kHz on-device timing test with eight DAC channels completed 53,325,461 ticks over approximately 2,666 seconds, with zero reported missed periods and zero overruns. The reported peak callback load was 57%. This is a scheduler stress test, not an independent measurement of absolute oscillator accuracy.
- Basic application installation and execution have been checked on hardware. Individual applications still need electrical, interface, timing and recovery validation. Not every operating-system/toolchain combination has been tested; Linux/CMake/Make is the reference setup. macOS, Windows, Ninja and the VS Code integration are documented workflows, not fully qualified environments.
- The UUID preset storage and transfer paths passed host power-interruption models, ARM SPI ownership checks and on-device tests: save/load, app switching and namespace isolation, incompatible UUID rejection, 16 maximum-size preset imports, read-only export and restoration of the original app. Cross-unit interchange passed the software model; the physical acceptance test was performed on one unit. No dependency on a unit serial number is present in the preset format.
- Preset USB transfer requires a compatible bootloader. Storage is synchronous, and the 0.x source API may evolve. Individual applications remain responsible for their own data schemas, electrical and timing behavior.

Run `python3 tests/check_sdk.py` from the SDK directory for software validation, adding `--mmio` when Unicorn is installed. Software-model results do not substitute for electrical or timing measurements on hardware.
