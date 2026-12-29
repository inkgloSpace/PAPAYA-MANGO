# Development environment setup

Install the following on your development computer:

| Tool | Purpose |
|---|---|
| Arm GNU Toolchain for `arm-none-eabi` | Cross-compiles C/C++ for the STM32F411 Cortex-M4 |
| CMake 3.20 or newer | Configures and builds the project |
| GNU Make or Ninja | Executes the build |
| Python 3.10 or newer | Creates projects and packages applications |
| [Visual Studio Code](https://code.visualstudio.com/download) (optional) | Edits application code and integrates CMake |

The SDK has passed software validation using Arm GNU GCC 14.2.1 and CMake with Unix Makefiles on Linux. Start with a compatible GCC 14.2-series toolchain if available. Other toolchain versions, macOS/Windows builds and Ninja are setup paths that still require qualification.

## Select your Arm toolchain

Use the [Arm GNU Toolchain downloads](https://developer.arm.com/tools-and-software/gnu-toolchain#Downloads) and [Arm installation guide](https://learn.arm.com/install-guides/gcc/arm-gnu/). Pick the package that matches your **computer** (host architecture) and the **`arm-none-eabi`** bare-metal target. This target is correct even on a 64-bit computer. The `aarch64-none-elf` and Linux-targeted compilers are not suitable for Papaya Mango.

An existing working Arm GNU Toolchain can be reused. Its `bin` directory must contain `arm-none-eabi-gcc`, `arm-none-eabi-g++`, and `arm-none-eabi-objcopy`.

## macOS

1. Install the host command-line tools if Make is missing. In Terminal, run:

   ```sh
   xcode-select --install
   ```

2. Install CMake and Python. If you already use [Homebrew](https://brew.sh/):

   ```sh
   brew install cmake python
   ```

   Alternatively, install from [CMake](https://cmake.org/download/) and [Python](https://www.python.org/downloads/). Ensure the command-line executables are on PATH.
3. Install Arm GNU Toolchain for your Mac (Apple Silicon/arm64 or Intel/x86_64, depending on the host). Use an older compatible distribution if the selected release does not support your host. For a package installer, use the actual installed toolchain's `bin` directory. For an archive, extract it into a permanent folder.
4. Add its actual `bin` directory to PATH. For example, if extracted to `~/toolchains/arm-gnu-toolchain`:

   ```sh
   export PATH="$HOME/toolchains/arm-gnu-toolchain/bin:$PATH"
   ```

   Adjust the directory to match your installation. To retain this setting for subsequent Zsh login shells, add the same line to `~/.zprofile`; use your shell's equivalent configuration file if different.
5. Install VS Code if using the editor workflow. To enable the optional `code` command, use the Command Palette's shell-command installation option ([VS Code macOS setup](https://code.visualstudio.com/docs/setup/mac)). Restart the terminal and check the tools below.

Use the **Unix Makefiles** generator for the first build. Ninja is optional.

## Windows

Use Windows PowerShell.

1. Install the Windows-hosted Arm GNU Toolchain for the `arm-none-eabi` target. Extract the Windows ZIP to a fixed folder such as `C:\Tools\arm-gnu-toolchain`, so the compiler is at `C:\Tools\arm-gnu-toolchain\bin\arm-none-eabi-gcc.exe`. An installer is also fine; substitute its actual path.
2. Install [CMake](https://cmake.org/download/) and [Python](https://www.python.org/downloads/windows/), ensuring the `cmake` and `python` commands are available on PATH.
3. Download Ninja from its [official releases](https://github.com/ninja-build/ninja/releases). Extract the Windows archive matching your host to `C:\Tools\ninja` (or another folder containing `ninja.exe`). Ninja avoids needing a Visual Studio desktop C++ build kit for this cross-compiled application.
4. Add both tool directories to the current PowerShell session's PATH:

   ```powershell
   $env:Path = "C:\Tools\arm-gnu-toolchain\bin;C:\Tools\ninja;$env:Path"
   ```

   Adjust these example paths as necessary. For permanent access, add those two directories to your user Path environment variable in Windows Settings. Open a new PowerShell window afterward.
5. Install VS Code if using the editor workflow.

Use `--generator Ninja` when generating your application project on Windows. Do not choose a native Windows compiler or Visual Studio project generator for the firmware target.

## Linux

On Debian/Ubuntu, install the host tools with:

```sh
sudo apt update
sudo apt install build-essential cmake python3
```

If your distribution provides a version older than the minimum requirements, install a newer CMake/Python separately. Other distributions use their own package managers.

Download the Linux Arm GNU Toolchain archive for your host architecture and target `arm-none-eabi`. Extract it into a permanent directory, then add its `bin` directory to PATH. For example:

```sh
export PATH="$HOME/toolchains/arm-gnu-toolchain/bin:$PATH"
```

Use the actual extracted directory and add the line to your shell configuration if desired. Use the Unix Makefiles generator, or install Ninja and select it explicitly. Install VS Code if you prefer the editor workflow.

## Verify the environment

Run these commands in the same terminal from which you intend to build.

**macOS/Linux**

```sh
arm-none-eabi-gcc --version
arm-none-eabi-g++ --version
arm-none-eabi-objcopy --version
cmake --version
python3 --version
make --version
```

**Windows PowerShell**

```powershell
arm-none-eabi-gcc --version
arm-none-eabi-g++ --version
arm-none-eabi-objcopy --version
cmake --version
python --version
ninja --version
```

All commands should print version information. Use `ninja --version` instead of `make --version` when selecting Ninja on macOS/Linux. Python must report version 3.10 or later, and CMake at least 3.20.

If a command is not found, check the executable's location and PATH before proceeding. If multiple compiler versions exist, use `command -v arm-none-eabi-gcc` on macOS/Linux or `Get-Command arm-none-eabi-gcc` on Windows to confirm the selected installation.

## Using VS Code

Install the Microsoft C/C++ (`ms-vscode.cpptools`) and CMake Tools (`ms-vscode.cmake-tools`) extensions from the Extensions panel. The generated project also recommends these extensions.

For CMake Tools to discover the installed programs, launch VS Code after the environment is configured. If using temporary PATH changes, fully quit any existing VS Code process and start it from the configured terminal with `code .` in the project directory. Alternatively use permanent PATH settings and restart the editor. If you only build from the integrated terminal, set the PATH in that terminal.

Verify the tool versions from the integrated terminal before configuring. See [VS Code's CMake Tools documentation](https://code.visualstudio.com/docs/cpp/cmake-linux) for preset controls.

Once the tools are available, follow [Create your first application](DEVELOPER_GUIDE.md#create-your-first-application).
