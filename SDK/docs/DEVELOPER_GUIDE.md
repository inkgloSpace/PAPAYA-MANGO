# Getting started

Build your first native Papaya Mango application using C or C++. This walkthrough starts with toolchain setup, creates a standalone project, edits a visible example and produces a `.papaya` package. Familiarity with basic C/C++ is assumed.

A successful build confirms that the application package can be generated. Test your application on the target hardware before distributing it.

## 1. Set up the development environment

Follow [Development environment setup](ENVIRONMENT_SETUP.md) for macOS, Windows or Linux. Install and verify the Arm GNU Toolchain, CMake, Python and a build generator. VS Code is optional; the same build works from the command line.

## 2. Prepare a workspace

Download the [repository ZIP](https://github.com/inkgloSpace/PAPAYA-MANGO/archive/refs/heads/main.zip) or clone the [repository](https://github.com/inkgloSpace/PAPAYA-MANGO), then place its `SDK` directory in your workspace as shown below. Confirm that `SDK/CMakeLists.txt` and `SDK/tools/new_app.py` exist before running the commands. Keep application projects separate from the SDK so it can be updated independently.

```text
PapayaWorkspace/
  SDK/
    CMakeLists.txt
    tools/
    include/
    examples/
    docs/
```

The following examples use a `PapayaWorkspace` folder in your home directory. Adjust the path if you store it elsewhere.

## Create your first application

### 3. Generate the project

The generator creates a basic display application that prints **Hello Papaya**. It includes a CMake configuration, build presets and VS Code extension recommendations. The development ID in this example is for local testing only.

**macOS/Linux**

```sh
cd "$HOME/PapayaWorkspace/SDK"
python3 tools/new_app.py ../MyApp --name MyApp --app-id 0x80001000 --language cpp --version 0.1.0
cd ../MyApp
```

**Windows PowerShell**

```powershell
Set-Location "$HOME\PapayaWorkspace\SDK"
python .\tools\new_app.py ..\MyApp --name MyApp --app-id 0x80001000 --language cpp --version 0.1.0 --generator Ninja
Set-Location ..\MyApp
```

For a C project, select `--language c` instead. Run the generator with `--help` to see the available options. The destination must not already exist.

Your new workspace now includes:

```text
PapayaWorkspace/
  SDK/
  MyApp/
    main.cpp
    CMakeLists.txt
    CMakePresets.json
    .vscode/
    README.md
```

- `main.cpp` — application logic (or `main.c` for C).
- `CMakeLists.txt` — application source file list, name, ID, version and hardware revision.
- `CMakePresets.json` — SDK location, toolchain and build configuration.

If you move the SDK later, update its location in the project's presets. Do not copy SDK driver sources into every application project.

### 4. Open and edit the project in VS Code

Open the **MyApp** folder with File > Open Folder. From a terminal in that folder, `code .` also works if the command has been installed.

Install the recommended Microsoft **C/C++** and **CMake Tools** extensions. Open `main.cpp` and inspect the generated program:

- `papaya_platform_init()` initializes the platform.
- `papaya_display_init()` initializes the display.
- `papaya_display_text()` draws text.
- The idle loop waits for interrupts.

The example does not initialize CV outputs or use persistent storage. Change the message from `"Hello Papaya"` to `"My First App"` and save. Both strings are 12 characters; adjust the explicit text-length argument if you choose a different length.

### 5. Build the application

Use either of the following workflows. They use the same CMake presets and packaging command. The terminal workflow is the reference build. See [environment setup](ENVIRONMENT_SETUP.md) for the verified toolchain configuration.

**VS Code CMake Tools**

1. Open the Command Palette (macOS: Command+Shift+P; Windows/Linux: Ctrl+Shift+P).
2. Choose CMake: Select Configure Preset and select `papaya`.
3. Choose CMake: Select Build Preset and select `papaya`.
4. Choose CMake: Configure, then CMake: Build.
5. Wait for the packaging target `MyApp_package` to complete. If you change the build target, choose `MyApp_package` rather than only the ELF executable.

The preset already selects the Arm cross-compiler and build generator. Do not select a host C/C++ kit or a desktop debug/run configuration.

**Terminal workflow (including VS Code's integrated terminal)**

With the current directory set to MyApp, run:

```sh
cmake --preset papaya
cmake --build --preset papaya
```

The build invokes the packager automatically. Rebuild after editing application source. If you edit only the version or app identity in `CMakeLists.txt`, configure and build again.

### 6. Find and inspect the package

The output directory is `MyApp/build/`. A successful build generates:

| Artifact | Purpose |
|---|---|
| `.elf` | Application executable and debug symbols |
| `.map` | Linker map and memory analysis |
| `.bin` | Raw application payload |
| `.papaya` | Packaged application for the USB update interface |

For USB installation, use **`MyApp.papaya`**.

From the MyApp directory, inspect the package on your computer:

**macOS/Linux**

```sh
python3 ../SDK/tools/inspect_package.py build/MyApp.papaya --hardware-revision 1
```

**Windows PowerShell**

```powershell
python ..\SDK\tools\inspect_package.py build\MyApp.papaya --hardware-revision 1
```

Confirm the report contains the expected application name, experimental ID and version, hardware revision and payload CRC. The inspector validates application flash boundaries and package integrity; it does not run the application, authenticate the publisher or prove electrical compatibility.

At this point, software build and packaging are complete. Only proceed to installation on a development unit after reviewing [platform compatibility](PLATFORM_CONTRACT.md) and the [hardware validation guide](VALIDATION_AND_RELEASE.md).

## Troubleshooting

| Symptom | What to check |
|---|---|
| Command not found | Verify the tool is installed, its executable directory is on PATH, and the terminal/editor was restarted. See [environment setup](ENVIRONMENT_SETUP.md). |
| CMake cannot find the Arm compiler | Check all three `arm-none-eabi` commands from your build terminal. Use the generated preset, not a desktop compiler kit. |
| CMake reports missing Python | Install Python 3.10 or newer and verify its executable. If multiple versions are installed, pass `-DPython3_EXECUTABLE=/actual/path/to/python3` (use the correct Windows executable path on Windows) when configuring. |
| Generator not found | Install Make or Ninja according to your preset. On Windows, generate the project with `--generator Ninja`. |
| CMake reports a different generator or compiler from a previous build | After verifying the environment, close the build process, rename the generated `build` directory to a new backup name and configure again. Keep your project source and presets. |
| Project generator says the destination exists | Choose a new folder. The generator deliberately refuses to overwrite an existing project. |
| No `.papaya` file | Confirm the package target completed rather than just the ELF target. Read the first error in the build output and retry after correcting it. |
| Reserved ID, unknown registration or name mismatch | Use an unused experimental ID for development. See [application identity](APPLICATION_IDENTITY.md). |
| Image exceeds application flash or SRAM budget | Inspect the linker map and review [platform compatibility](PLATFORM_CONTRACT.md). Never expand the linker region into protected storage. |
| Editor underlines hardware headers but terminal build succeeds | Configure the `papaya` preset first so the compile database is available; use the CMake Tools configuration for C/C++ IntelliSense. |

For build issues, include the SDK version, host OS, compiler/CMake/Python versions, generator and complete configure/build error in a [GitHub issue](https://github.com/inkgloSpace/PAPAYA-MANGO/issues).

## Example applications

The SDK provides eight independent examples. To build them directly, open a terminal in the SDK directory.

**macOS/Linux with Make**

```sh
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

**Windows with Ninja**

```powershell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

The `build` directory includes a `.papaya` package for each example. The source is in [examples](../examples).

| Example | Demonstrates |
|---|---|
| SDKSmoke | Minimal startup and idle; RAM marker, no display output |
| SDKControls | Display test blocks, encoder position and button feedback |
| SDKCV | Four raw CV input bars and ADC/DMA monitoring. See [CV bench test](CV_MONITOR_TEST.md). |
| SDKMIDI | MIDI note, CC and realtime monitoring, test TX messages. See [MIDI bench test](MIDI_MONITOR_TEST.md). |
| SDKAnalog | Explicit encoder-armed calibrated zero and 1 V on CH1 while FN is held. See [analog bench test](ANALOG_TEST.md). |
| SDKRealtime | Optional timer-driven 2 Hz CH1 pulse with example-selected update cadence. See [real-time bench test](REALTIME_TEST.md). |
| SDKGraphics | Text, lines, outlines, RGB565 and monochrome images |
| SDKCPP | Native C++ class, controls and display |

SDKSmoke, SDKControls, SDKGraphics and SDKCPP do not initialize DAC output. Read each example's source and applicable hardware test guide before installing any development package.

## Configure and extend your application

Add your own source files to the source argument of `papaya_application()`. For multiple files, use a quoted CMake list, for example `"main.cpp;engine.cpp"`. The SDK's public headers are in `include/papaya`; use the [API reference](API_REFERENCE.md) to choose the hardware interfaces needed by your app.

Choose the clock profile independently of the processing architecture:

```cmake
papaya_application(MyApp main.cpp 0x80001000 papaya VERSION "0.1.0")
```

The ID above is illustrative for development, not an assignment or authorization. See [application identity](APPLICATION_IDENTITY.md) for allowable development IDs. Released applications need an active registered identity. The `RELEASE` option selects release-mode packaging; see the identity guide for registration. The crystal-clocked 100 MHz `papaya` library is the default; pass `papaya_hsi` as the optional fourth argument for a 16 MHz HSI build. Both include the same optional drivers, including the TIM2 helper. Set your own sample rate and interrupt priority in application code, or implement a custom interrupt-driven engine.

Select the floating-point ABI at configure time using `-DPAPAYA_FLOAT_ABI=soft`, `softfp` or `hard`. The latter two enable the Cortex-M4F single-precision FPU at startup. Rebuild all application objects and libraries with the same ABI.

## C++ runtime

C++17 application sources are detected automatically; use the `CXX_RUNTIME` option if C++ objects enter through another library. Static initialization runs after RAM initialization. If main returns, interrupts are disabled, registered destructors run in reverse order and execution halts. Applications must explicitly stop peripherals and make outputs safe before returning. The default freestanding runtime provides memory operations but no heap allocator, exceptions, RTTI or thread-safe local static initialization. Register static destructors only from one execution context; `PAPAYA_ATEXIT_CAPACITY` (default 16) sets the registration capacity. Provision enough entries: compiler-generated registrations may not check a failed registration. All runtime features are application-local.

Source-level debug information is included in ELF files by default (`PAPAYA_DEBUG_INFO=OFF` disables it). Debug information is not copied into the application image. For SWD debugging, attach to an already installed application without download or mass erase; the physical debugger workflow is not yet qualified.

The examples use reserved demonstration identities; generate your own project and register a distinct identity before distributing an application. See the [API reference](API_REFERENCE.md) and example source under [examples](../examples).

## SDK software validation

To validate the SDK itself, run the software checks from the SDK directory:

```sh
python3 tests/check_sdk.py
```

A native C compiler is required for host logic tests, in addition to the Arm cross-compiler. Use `python` and `--generator Ninja` on Windows when applicable; configure the native compiler separately. Add `--mmio` if Unicorn is installed to run the instruction-level peripheral models.

## Install a compatible application
Once an application is qualified for your device:

1. Back up your existing application and presets according to their documentation.
2. Disconnect CV and MIDI patch cables for the first power-on test of a new application.
3. Hold the encoder button while powering on the module to enter PAPAYA-BOOT.
4. Copy the compatible `.papaya` file to the update drive and allow the transfer and restart to complete.
5. Confirm the new application starts and behaves as expected.

An application update replaces the active application, not the bootloader. To return to a known-good application, repeat the update procedure using its compatible firmware image. Do not install development examples on customer units. For initial bring-up, leave output cables disconnected until measured.

For a dedicated development-device test, see [CV monitor bench test](CV_MONITOR_TEST.md).

See [platform compatibility](PLATFORM_CONTRACT.md) and [application validation](VALIDATION_AND_RELEASE.md) before preparing applications for installation.
