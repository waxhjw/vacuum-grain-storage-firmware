"""Build and test the C1 006 v0.6.1 legacy-board diagnostic firmware."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess


ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "output"
NAME = "C1_DISPLAY_REFERENCE_006_v0.6.1"
SOURCES = ("src/startup.S", "src/main.c", "board/board.c", "drivers/tm1652.c", "app/pump_control.c")


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def host_tests():
    gcc = shutil.which("gcc")
    if not gcc:
        raise SystemExit("Native GCC is required for host tests")
    cases = (
        ("test_led_boot", ("board/board.c",), ("-DC1_REGISTER_MODEL", "-Itests/register_model")),
        ("test_protocol", ("drivers/tm1652.c",), ()),
        ("test_diag_flow", ("src/main.c", "drivers/tm1652.c", "app/pump_control.c"), ()),
        ("test_pump_control", ("app/pump_control.c",), ()),
    )
    for name, sources, options in cases:
        optimizations = ("-O0", "-Os") if name == "test_pump_control" else ("-Os",)
        for opt in optimizations:
            exe = OUTPUT / f"{name}-{opt[1:]}.exe"
            run(gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", opt, *options,
                "-Iboard", "-Idrivers", "-Iapp", f"tests/{name}.c", *sources, "-o", exe)
            run(exe)


def target_build(device, cmsis):
    compiler = shutil.which(os.environ.get("C1_ARM_GCC") or "arm-none-eabi-gcc")
    if not compiler:
        raise SystemExit("Install Arm GNU Toolchain or set C1_ARM_GCC")
    gcc = Path(compiler).resolve()
    objcopy = gcc.with_name("arm-none-eabi-objcopy" + (".exe" if gcc.suffix == ".exe" else ""))
    common = (gcc, "-mcpu=cortex-m0plus", "-mthumb", "-Os", "-g3", "-std=c11", "-ffreestanding",
              "-fno-builtin", "-ffunction-sections", "-fdata-sections", "-fstack-usage", "-Wall", "-Wextra",
              "-Werror", "-DMS32C001x2", "-Iboard", "-Idrivers", "-Iapp", "-I", device, "-I", cmsis)
    objects = []
    for source in SOURCES:
        obj = OUTPUT / (Path(source).stem + ".o")
        run(*common, "-c", ROOT / source, "-o", obj)
        objects.append(obj)
    elf = OUTPUT / (NAME + ".elf")
    run(gcc, "-mcpu=cortex-m0plus", "-mthumb", "-nostdlib", *objects, "-T", ROOT / "ms32c001x2.ld",
        "-Wl,--gc-sections,--build-id=none", f"-Wl,-Map={OUTPUT / (NAME + '.map')}", "-o", elf, "-lgcc")
    for fmt, suffix in (("ihex", ".hex"), ("binary", ".bin")):
        run(objcopy, "-O", fmt, elf, OUTPUT / (NAME + suffix))
    image = (OUTPUT / (NAME + ".bin")).read_bytes()
    stack, reset = struct.unpack_from("<II", image)
    assert stack == 0x20000400 and reset & 1 and 0x08000000 <= reset < 0x08001000
    assert len(image) <= 4096
    print(f"{NAME}: {len(image)} bytes, BIN SHA-256 {hashlib.sha256(image).hexdigest()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device-include", type=Path, help="Directory containing ms32c001x2.h")
    parser.add_argument("--cmsis-include", type=Path, help="Directory containing core_cm0plus.h")
    parser.add_argument("--test", action="store_true", help="Also run the host regressions")
    parser.add_argument("--host-only", action="store_true", help="Run only host regressions, without device headers")
    args = parser.parse_args()
    OUTPUT.mkdir(exist_ok=True)
    if not args.host_only:
        if not args.device_include or not (args.device_include / "ms32c001x2.h").is_file():
            parser.error("--device-include must contain ms32c001x2.h")
        if not args.cmsis_include or not (args.cmsis_include / "core_cm0plus.h").is_file():
            parser.error("--cmsis-include must contain core_cm0plus.h")
        target_build(args.device_include.resolve(), args.cmsis_include.resolve())
    if args.test or args.host_only:
        host_tests()


if __name__ == "__main__":
    main()
