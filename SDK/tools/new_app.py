#!/usr/bin/env python3
"""Create a separate Papaya Mango application project (C or C++)."""
import argparse
import json
import os
from pathlib import Path
import re
import uuid
from app_identity import EXAMPLE_LAST, REGISTERED_FIRST, REGISTERED_LAST, validate_package_identity, validate_uuid_identity

SDK=Path(__file__).resolve().parents[1]
C_MAIN='''#include "papaya/display.h"

int main(void)
{
    if (papaya_platform_init() == PAPAYA_OK &&
        papaya_display_init() == PAPAYA_OK) {
        (void)papaya_display_text(16, 20, &papaya_font_5x7,
                                  "Hello Papaya", 12, 2, 0xFFFF, 0);
    }
    for (;;) __asm volatile("wfi");
}
'''
CPP_MAIN=C_MAIN.replace("int main(void)",'extern "C" int main(void)')
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory",type=Path)
    p.add_argument("--name",required=True,help="Application target and name (letters, digits, underscore)")
    ids=p.add_mutually_exclusive_group()
    ids.add_argument("--app-uuid",help="Reuse your existing project's UUID (otherwise generated once)")
    ids.add_argument("--app-id",type=lambda v:int(v,0),help="Legacy numeric ID for existing projects")
    p.add_argument("--version",default="0.0.1")
    p.add_argument("--hardware-revision",type=int,default=1)
    p.add_argument("--language",choices=("c","cpp"),default="cpp")
    p.add_argument("--clock",choices=("crystal","hsi"),default="crystal")
    p.add_argument("--float-abi",choices=("soft","softfp","hard"),default="soft")
    p.add_argument("--generator",choices=("Unix Makefiles","Ninja"),default="Unix Makefiles")
    args=p.parse_args()
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,30}",args.name):
        p.error("name must be a valid target and manifest name (1–31 characters)")
    try:
        if args.app_id is None:
            args.app_uuid=validate_uuid_identity(args.app_uuid if args.app_uuid is not None else uuid.uuid4(), args.name)
        else:
            if 0x80000001<=args.app_id<=EXAMPLE_LAST:raise ValueError("SDK example IDs cannot be used for new projects")
            validate_package_identity(args.app_id, args.name)
    except ValueError as exc:p.error(str(exc))
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 ._+\-]{0,22}",args.version):
        p.error("invalid application version")
    if not 0<args.hardware_revision<0xFFFFFFFF:p.error("invalid hardware revision")
    dest=args.directory.resolve()
    try:dest.mkdir(parents=True,exist_ok=False)
    except OSError as exc:p.error(str(exc))
    try:
        rel=Path(os.path.relpath(SDK,dest)).as_posix()
        sdk_path="${sourceDir}/"+rel
    except ValueError: # different Windows drive
        sdk_path=SDK.as_posix()
    profile="papaya" if args.clock=="crystal" else "papaya_hsi"
    source="main.cpp" if args.language=="cpp" else "main.c"
    identity_arg=args.app_uuid if args.app_id is None else f"0x{args.app_id:08X}"
    registered=args.app_id is not None and REGISTERED_FIRST<=args.app_id<=REGISTERED_LAST
    identity_note=(f"Application UUID: `{args.app_uuid}`. Keep this identity unchanged across builds, updates and distribution. No registration is required. Use `cmake --preset papaya -DPAPAYA_BUILD_RELEASE=ON` for a qualified release."
        if args.app_id is None else
        ("This legacy ID is registered; release packaging can be selected with `cmake --preset papaya -DPAPAYA_BUILD_RELEASE=ON` after qualification." if registered else "This legacy experimental ID is not a production registration."))
    cmake=f'''cmake_minimum_required(VERSION 3.20)
project({args.name} LANGUAGES C CXX ASM)
if(NOT DEFINED PAPAYA_SDK_DIR OR NOT EXISTS "${{PAPAYA_SDK_DIR}}/CMakeLists.txt")
  message(FATAL_ERROR "Set PAPAYA_SDK_DIR to the SDK directory")
endif()
set(PAPAYA_BUILD_EXAMPLES OFF CACHE BOOL "Build SDK examples")
add_subdirectory("${{PAPAYA_SDK_DIR}}" "${{CMAKE_BINARY_DIR}}/papaya-sdk")
option(PAPAYA_BUILD_RELEASE "Mark a distribution build" OFF)
set(release_arg "")
if(PAPAYA_BUILD_RELEASE)
  set(release_arg RELEASE)
endif()
papaya_application({args.name} {source} {identity_arg} {profile}
  VERSION "{args.version}" HARDWARE_REVISION {args.hardware_revision} ${{release_arg}})
'''
    presets={"version":2,"configurePresets":[{"name":"papaya","generator":args.generator,
        "binaryDir":"${sourceDir}/build","cacheVariables":{
            "CMAKE_TOOLCHAIN_FILE":sdk_path+"/cmake/arm-none-eabi.cmake",
            "PAPAYA_SDK_DIR":sdk_path,"PAPAYA_FLOAT_ABI":args.float_abi,
            "CMAKE_EXPORT_COMPILE_COMMANDS":"ON"}}],
        "buildPresets":[{"name":"papaya","configurePreset":"papaya","targets":[args.name+"_package"]}]}
    (dest/"CMakeLists.txt").write_text(cmake,encoding="utf-8")
    (dest/"CMakePresets.json").write_text(json.dumps(presets,indent=2)+"\n",encoding="utf-8")
    (dest/source).write_text(CPP_MAIN if args.language=="cpp" else C_MAIN,encoding="utf-8")
    (dest/".gitignore").write_text("/build/\n",encoding="utf-8")
    (dest/".vscode").mkdir()
    (dest/".vscode"/"extensions.json").write_text(json.dumps({"recommendations":["ms-vscode.cpptools","ms-vscode.cmake-tools"]},indent=2)+"\n")
    (dest/".vscode"/"settings.json").write_text(json.dumps({"cmake.useCMakePresets":"always"},indent=2)+"\n")
    (dest/"README.md").write_text(f"""# {args.name}

Build with the Arm GNU Toolchain, CMake, {args.generator} and Python available on PATH.

```sh
cmake --preset papaya
cmake --build --preset papaya
```

The application package is `build/{args.name}.papaya`. Install only a compatible application on a development unit using PAPAYA-BOOT. The ELF retains debug symbols for attach-only SWD debugging. {identity_note} Application identity does not grant storage access.

The SDK location is configured in CMakePresets.json; adjust it if the SDK moves. Read the SDK platform compatibility and validation guides before connecting outputs or distributing the application.
""",encoding="utf-8")
    print(f"Created {dest}")
if __name__=="__main__":main()
