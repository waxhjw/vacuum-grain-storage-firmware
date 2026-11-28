import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess


ROOT = Path(__file__).resolve().parent
DRIVERS = (ROOT / "drivers/pump_control.c", ROOT / "drivers/tm1652.c")
INCLUDE = ["-I", ROOT, "-I", ROOT / "drivers"]
PUMP_TEST = ROOT / "tests/test_pump_control.c"
PROTOCOL_TEST = ROOT / "tests/test_protocol.c"
PROFILES = ("wide4", "square6")


def run(*args, **kwargs):
    return subprocess.run([str(arg) for arg in args], check=True, **kwargs)


def verify_hex(path, data):
    upper = 0
    image = {}
    eof = False
    for line in path.read_text(encoding="ascii").splitlines():
        assert line.startswith(":") and not eof, "Unexpected Intel HEX record"
        record = bytes.fromhex(line[1:])
        assert len(record) == record[0] + 5 and sum(record) % 256 == 0
        kind = record[3]
        payload = record[4:-1]
        address = int.from_bytes(record[1:3], "big")
        if kind == 0:
            for offset, byte in enumerate(payload, upper + address):
                assert offset not in image, "Overlapping target HEX record"
                image[offset] = byte
        elif kind == 1:
            eof = True
        elif kind == 4:
            upper = int.from_bytes(payload, "big") << 16
        else:
            assert kind == 5, f"Unexpected record kind {kind}"
    assert eof and len(image) == len(data)
    assert bytes(image[offset] for offset in range(0x08000000, 0x08000000 + len(data))) == data


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_file_layout(basename, tools):
    binary = basename.with_suffix(".bin").read_bytes()
    sp, reset = struct.unpack_from("<II", binary)
    assert sp == 0x20000800 and reset & 1 and 0x080000C0 <= reset < 0x08000000 + len(binary)
    assert len(binary) <= 0x4000
    verify_hex(basename.with_suffix(".hex"), binary)
    symbols = run(tools["nm"], basename.with_suffix(".elf"),
                  capture_output=True, text=True).stdout
    addresses = {line.split()[-1]: int(line.split()[0], 16) for line in symbols.splitlines()
                 if len(line.split()) == 3}
    assert addresses["c1_runtime"] == 0x20000000
    assert addresses["SysTick_Handler"] | 1 == struct.unpack_from("<I", binary, 15 * 4)[0]
    assert addresses["c1_stack_top"] - addresses["c1_bss_end"] >= 512
    return len(binary), addresses["c1_bss_end"] - 0x20000000


def host_tests(gcc, out):
    integration = (ROOT / "tests/test_main.c", ROOT / "main.c", ROOT / "app.c", DRIVERS[0])
    cases = (
        ("pump", (PUMP_TEST, DRIVERS[0])),
        ("tm1652", (PROTOCOL_TEST, DRIVERS[1])),
        ("product", (ROOT / "tests/test_product.c", ROOT / "app.c", DRIVERS[0])),
    )
    results = []
    for opt in ("O0", "Os"):
        for name, sources in cases:
            exe = out / f"test-{name}-{opt}.exe"
            run(gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-" + opt,
                *INCLUDE, *sources, "-o", exe)
            run(exe)
            results.append(f"{name}-{opt}")
    for square, profile in enumerate(PROFILES):
        exe = out / f"test-main-{profile}.exe"
        run(gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-Os", *INCLUDE,
            f"-DTEST_SQUARE={square}", f"-DC1_SQUARE_DISPLAY={square}", *integration, "-o", exe)
        run(exe)
        results.append(f"main-{profile}")
    return results


def target_build(tools, out, profile, tests):
    gcc = tools["gcc"]
    basename = out / ("C1B_v0_1_1_" + profile)
    sources = [ROOT / name for name in ("startup.c", "main.c", "board.c", "app.c")]
    sources.extend(DRIVERS)
    common = ["-mcpu=cortex-m0plus", "-mthumb", "-Os", "-g3", "-std=gnu11",
              "-ffreestanding", "-fno-builtin", "-ffunction-sections", "-fdata-sections",
              "-Wall", "-Wextra", "-Werror"]
    run(gcc, *common, *INCLUDE, f"-DC1_SQUARE_DISPLAY={int(profile == 'square6')}",
        *sources, "-nostdlib", "-T", ROOT / "ms32c001bf24.ld", "-Wl,--gc-sections,--build-id=none",
        f"-Wl,-Map={basename.with_suffix('.map')}", "-o", basename.with_suffix(".elf"), "-lgcc")
    for extension, output_format in ((".hex", "ihex"), (".bin", "binary")):
        run(tools["objcopy"], "-O", output_format,
            basename.with_suffix(".elf"), basename.with_suffix(extension))
    flash, ram = verify_file_layout(basename, tools)
    print(f"{profile}: {flash} bytes flash image, {ram} bytes static RAM, HEX/BIN identical")
    return {
        "profile": profile, "flash_bytes": flash, "static_ram_bytes": ram,
        "host_tests": tests,
        "images": {basename.with_suffix(ext).name: sha(basename.with_suffix(ext))
                   for ext in (".elf", ".hex", ".bin")}
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", choices=("both", *PROFILES), default="both")
    parser.add_argument("--test", action="store_true")
    args = parser.parse_args()
    compiler = shutil.which(os.environ.get("C1_ARM_GCC") or "arm-none-eabi-gcc")
    if compiler is None:
        parser.error("Install Arm GNU Toolchain or set C1_ARM_GCC to arm-none-eabi-gcc")
    gcc = Path(compiler).resolve()
    ext = ".exe" if gcc.suffix.lower() == ".exe" else ""
    tools = {"gcc": gcc, **{name: gcc.with_name(f"arm-none-eabi-{name}{ext}")
                            for name in ("nm", "objcopy")}}
    if not all(path.is_file() for path in tools.values()):
        parser.error("The Arm GNU Toolchain must include arm-none-eabi-nm and arm-none-eabi-objcopy")

    out = ROOT / "output"
    out.mkdir(exist_ok=True)
    gcchost = shutil.which("gcc")
    if args.test and not gcchost:
        raise SystemExit("Native GCC is required by --test")
    tests = host_tests(gcchost, out) if args.test else []
    profiles = PROFILES if args.profile == "both" else (args.profile,)
    manifest = {
        "version": "0.1.1",
        "target": "MS32C001BF24U7TR",
        "driver_source_sha256": {p.name: sha(p) for p in DRIVERS},
        "compiler": run(tools["gcc"], "--version",
                        capture_output=True, text=True).stdout.splitlines()[0],
        "hardware_test": "pending",
        "builds": [target_build(tools, out, profile, tests) for profile in profiles]
    }
    (out / "build_manifest_0_1_1.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
