"""Build SDK examples and run host checks, optionally including ARM MMIO models."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--build-dir", default="build/validation")
parser.add_argument("--cmake", default="cmake")
parser.add_argument("--generator", default="Unix Makefiles")
parser.add_argument("--mmio", action="store_true", help="Run models (requires Unicorn)")
args = parser.parse_args()
build = Path(args.build_dir).resolve()
py = sys.executable
def run(*command):
    command = [str(x) for x in command]
    print("+", shlex.join(command), flush=True)
    subprocess.run(command, check=True)
run(args.cmake, "-S", ".", "-B", build, "-G", args.generator,
    "-DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake", "-DPAPAYA_FLOAT_ABI=soft", "-DPAPAYA_BUILD_PROBES="+("ON" if args.mmio else "OFF"))
run(args.cmake, "--build", build)
for i, name in enumerate(("Smoke","Controls","CV","MIDI","Analog","Realtime","Graphics","CPP"), 1):
    run(py, "tests/verify_smoke.py", build/f"SDK{name}.bin",
        build/f"SDK{name}.papaya", hex(0x80000000+i))
    run(py, "tools/inspect_package.py", build/f"SDK{name}.papaya", "--hardware-revision", 1)
run(py, "tools/inspect_package.py", build/"SDKStorage.papaya", "--hardware-revision", 1)
run(py, "tests/test_pack.py")
run(py, "tests/test_inspect.py")
run(py, "tests/test_preset_format.py")
run(py, "tests/test_registry.py")
run(py, "tests/test_template.py", "--cmake", args.cmake, "--generator", args.generator)
# Local compiler, not the ARM cross-compiler.
cc = shlex.split(os.environ.get("CC", "cc"))
fixture = build/"cal_fixture.bin"
host_tests = {
    "controls": ["controls_state"],
    "time_cv": ["cv_state","period"],
    "midi": ["midi_state"],
    "calibration": ["calibration_state"],
    "dynamic_storage": ["dynamic_storage"],
}
for name, sources in host_tests.items():
    executable = build/f"host_{name}"
    if os.name == "nt":
        executable = executable.with_suffix(".exe")
    run(*cc,"-std=c11","-O2","-Wall","-Wextra","-Werror","-Iinclude","-Isrc",
        f"tests/test_{name}.c", *(f"src/{s}.c" for s in sources),"-o",executable)
    run(executable, *([fixture] if name=="calibration" else []))
if args.mmio:
    import unicorn  # fail explicitly if optional dependency is missing
    flags = ["-mcpu=cortex-m4","-mthumb","-mfloat-abi=soft","-Os","-Wall","-Wextra",
             "-Werror","-ffreestanding","-fno-builtin","-ffunction-sections","-fdata-sections","-Iinclude"]
    def probe(name,lib,sources,retain=()):
        elf=build/f"{name}.elf"
        binary=elf.with_suffix(".bin")
        run("arm-none-eabi-gcc",*flags,"platform/stm32f411/startup.S",*sources,
            build/f"lib{lib}.a","-lgcc","-nostdlib","-Wl,--gc-sections",
            *(f"-Wl,-u,{s}" for s in retain),"-Tplatform/stm32f411/app.ld","-o",elf)
        run("arm-none-eabi-objcopy","-O","binary",elf,binary)
        return elf,binary
    run(py,"tests/test_cpp_mmio.py",build/"SDKCPPProbe.elf",build/"SDKCPPProbe.bin")
    run(py,"tests/test_storage_mmio.py",build/"SDKStorageProbe.elf",fixture)
    run(py,"tests/test_preview_mmio.py",build/"SDKControls.bin")
    for lib, profile in (("papaya",["--rt-clock"]),("papaya_hsi",[])):
        elf,binary=probe(f"graphics_{lib}",lib,["tests/graphics_probe.c"])
        run(py,"tests/test_graphics_mmio.py",elf,binary,*(["--hse"] if profile else []))
        elf,binary=probe(f"cv_{lib}",lib,["examples/cv_monitor/main.c"])
        for mode in ([],["--second-half"],["--dma-error"]):
            run(py,"tests/test_cv_mmio.py",binary,*profile,*mode)
        elf,binary=probe(f"midi_{lib}",lib,["examples/midi_monitor/main.c"],
                         ["papaya_midi_stats","papaya_midi_stop"])
        run(py,"tests/test_midi_mmio.py",elf,binary,*profile)
        elf,binary=probe(f"timer_{lib}",lib,["examples/realtime/main.c","tests/timer_probe.c"],
                         ["timer_only","papaya_dac_write_codes","papaya_dac_prepare_curve","papaya_dac_curve_encode"])
        run(py,"tests/test_realtime_mmio.py",elf,binary,fixture,
            *([] if profile else ["--hsi"]))
    elf,binary=probe("analog_hsi","papaya_hsi",["examples/analog/main.c"],
                     ["papaya_calibration_input_mv","papaya_calibration_info"])
    run(py,"tests/test_analog_mmio.py",elf,binary,fixture)
    run(py,"tests/test_analog_mmio.py",elf,binary,fixture,"arm-none-eabi-nm","--missing")
print("PASS: SDK software validation")
