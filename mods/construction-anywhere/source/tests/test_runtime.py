"""Offline tests on a data buffer. No game process or third-party plugin is loaded."""
from __future__ import annotations

import ctypes as ct
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from validate_target import EXPECTED_IMAGE_SIZE, EXPECTED_TIMESTAMP, PATCHES

INI = "ds2_construction_anywhere.ini"
SETTINGS = {
    "RemoveProximityLimit": {0x1337820: 0xC3},
    "AllowRestrictedAreas": {0x1339AE0: 0xC3},
    "IgnorePermittedAreaWhitelist": {0x1336530: 0xC3},
    "AllowSteepSlopes": {0x133E2DC: 0xEB, 0x132C7A4: 0x3B},
    "AllowUnevenGround": {0x1331E73: 0xC9},
    "RemoveObstacleCheck": {0x13376EF: 0xEB, 0x132C5AE: 0x3B, 0x132C79F: 0x3B, 0x132C7AE: 0x3B},
}
DEFAULTS = 0b111011
ALL = 0b111111
LOW, HIGH = 0x132C300, 0x133E400


def build_fixture():
    llvm = Path(os.environ.get("LLVM_BIN") or Path(os.environ.get("LLVM_HOME", r"C:\Program Files\LLVM")) / "bin")
    if not (llvm / "clang-cl.exe").exists() and os.environ.get("LLVM_HOME"):
        llvm = Path(os.environ["LLVM_HOME"])
    out = ROOT / "build/tests"
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([llvm / "lld-link.exe", "/lib", "/machine:x64",
                    f"/def:{ROOT / 'src/kernel32.def'}", "/out:kernel32.lib"], cwd=out, check=True)
    subprocess.run([llvm / "clang-cl.exe", "--target=x86_64-pc-windows-msvc", "/nologo", "/c",
                    "/O2", "/Ob0", "/GS-", "/GR-", "/EHs-c-", "/Zl", "/Oi", "/W4", "/WX",
                    "/clang:-fno-builtin", ROOT / "tests/fixture.cpp"], cwd=out, check=True)
    subprocess.run([llvm / "lld-link.exe", "/dll", "/entry:fixtureEntry", "/nodefaultlib",
                    "/machine:x64", "/out:fixture.dll", "fixture.obj", "kernel32.lib"], cwd=out, check=True)
    dll = ct.WinDLL(str(out / "fixture.dll"))
    dll.runFixture.argtypes = [ct.c_void_p, ct.c_wchar_p, ct.c_uint, ct.c_uint]
    dll.runFixture.restype = ct.c_uint
    return dll.runFixture


def config(mask):
    return "[ConstructionAnywhere]\n" + "".join(
        f"{name}={(mask >> i) & 1}\n" for i, name in enumerate(SETTINGS)
    )


def signature_block(mask):
    block = bytearray(b"\xCC" * (HIGH - LOW))
    for site in PATCHES:
        i = site.rva - LOW
        block[i:i+20] = site.signature
    for bit, edits in enumerate(SETTINGS.values()):
        if mask & (1 << bit):
            for address, value in edits.items():
                block[address - LOW] = value
    return block


def main():
    if not __debug__:
        raise RuntimeError("Run without -O so assertions are enabled")
    run_fixture = build_fixture()
    data = bytearray(HIGH)
    ptr = ct.addressof(ct.c_char.from_buffer(data))
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    struct.pack_into("<IHHI", data, 0x80, 0x4550, 0x8664, 7, EXPECTED_TIMESTAMP)
    struct.pack_into("<H2xH", data, 0x94, 0xF0, 0x20B)
    struct.pack_into("<I", data, 0xD0, EXPECTED_IMAGE_SIZE)
    original = signature_block(0)

    def run(settings, mode=0, at=0):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / INI
            if settings is not None:
                path.write_text(settings, encoding="ascii")
            result = run_fixture(ptr, str(path), mode, at)
            log = path.with_suffix(".log")
            assert result != 0xFFFFFFFF, "unrestored protection"
            return result, log.read_text() if log.exists() else ""

    for mask in range(64):
        data[LOW:] = original
        target = signature_block(mask)
        changes, log = run(config(mask))
        assert data[LOW:] == target and not log, (mask, changes, log)
        assert changes == sum(original[p.rva-LOW:p.rva-LOW+20] != target[p.rva-LOW:p.rva-LOW+20]
                              for p in PATCHES), mask
        assert run(config(mask)) == (0, "") and data[LOW:] == target
    print("PASS 64 INI combinations, exact edits, and 64 repeat runs")

    for settings in (None, (ROOT / "config" / INI).read_text(), config(3).split("AllowSteepSlopes")[0]):
        data[LOW:] = original
        assert run(settings) == (7, "") and data[LOW:] == signature_block(DEFAULTS)
    for settings in ("Enabled=0", "Enabled=invalid"):
        data[LOW:] = original
        assert run("[ConstructionAnywhere]\n" + settings) == (0, "") and data[LOW:] == original
    assert run(config(ALL), 5) == (0, "") and data[LOW:] == original
    assert "no construction checks" in run(config(0) + "DebugLog=1\n")[1]
    assert "ACTIVE" in run(config(8) + "DebugLog=1\n")[1] and data[LOW:] == signature_block(8)
    data[LOW:] = original
    for offset in (0, 0x80, 0x84, 0x88, 0x98, 0xD0):
        data[offset] ^= 1
        writes, log = run(config(ALL))
        assert writes == 0 and "ERROR" in log and data[LOW:] == original
        data[offset] ^= 1
    print("PASS packaged, old and absent INI, master switch, host and PE gates")

    for site in PATCHES:
        data[LOW:] = original
        data[site.rva + 19] ^= 1
        before = data[LOW:]
        writes, log = run(config(ALL))
        assert writes == 0 and site.name in log and data[LOW:] == before
    data[LOW:] = original
    data[0x1336530] ^= 1
    assert run(config(DEFAULTS)) == (7, "") and data[0x1336530] == 0x49
    print("PASS all 8 signature failures abort before writing, inactive site ignored")

    for mode in (1, 2, 3):
        for nth in range(1, 9):
            data[LOW:] = original
            writes, log = run(config(ALL), mode, nth)
            assert writes >= nth and "rolling back" in log and "CRITICAL" not in log
            assert data[LOW:] == original, (mode, nth)
    data[LOW:] = signature_block(3)
    assert "rolling back" in run(config(ALL), 2, 6)[1] and data[LOW:] == signature_block(3)
    data[LOW:] = original
    assert "rolling back" in run(config(ALL), 4, 8)[1]
    data[0x132C79E] ^= 0x80
    assert data[LOW:] == original
    assert "CRITICAL" in run(config(ALL), 6, 8)[1]
    assert data[0x132C79F] == 0xEE
    data[0x132C79F] = 0x2A
    assert data[LOW:] == original
    print("PASS 24 rollback cases, ownership of existing edits, two concurrent changes")


if __name__ == "__main__":
    main()
