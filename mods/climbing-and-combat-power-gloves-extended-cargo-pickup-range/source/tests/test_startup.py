"""Replay startup with read-only PE data and synthetic registration states on Windows."""
import argparse
import ctypes as ct
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import validate_target as target


def check(exe: Path, baseline: Path | None) -> None:
    if target.sha256_file(exe) != target.EXPECTED_SHA256:
        raise ValueError("Unsupported DS2.exe")
    pe = target.PEImage(exe)
    # Ordinary data buffer only. Neither load nor execute the game.
    buf = ct.create_string_buffer(pe.image_size)
    data = memoryview(buf).cast("B")
    base = ct.addressof(buf)
    with exe.open("rb") as stream:
        data[:0x1000] = stream.read(0x1000)
        for rva, offset, size in pe.sections:
            stream.seek(offset)
            data[rva:rva + size] = stream.read(size)
    desc = target.ITEM_PARAMETER_DESCRIPTOR
    for rva in (target.ITEM_SYSTEM_VTABLE, target.ITEM_SYSTEM_VTABLE + 8,
                *(target.ITEM_PARAMETER_VTABLE + i * 8 for i in range(4)),
                desc + 0x18, desc + 0x20, desc + 0x40):
        ct.c_uint64.from_buffer(buf, rva).value += base - pe.image_base

    probe = ct.CDLL(str(baseline or ROOT / "build/tests/synthetic_runtime_test.dll")).Probe
    probe.argtypes = [ct.c_void_p]
    probe.restype = ct.c_uint
    index = 7123  # Illustrative, assigned by the engine and never hardcoded in the mod.
    registry = (ct.c_void_p * (index + 1))()
    registry[index] = base + desc
    table = target.RTTI_INDEX
    ct.c_uint32.from_buffer(buf, table).value = len(registry)
    ct.c_uint32.from_buffer(buf, table + 4).value = len(registry)
    ct.c_uint64.from_buffer(buf, table + 8).value = ct.addressof(registry)

    def expect(label: str, expected: bool) -> None:
        actual = bool(probe(base))
        print(f"{label}: {'accepted' if actual else 'blocked'}")
        if actual != expected:
            raise AssertionError(label)

    expect("Unregistered", True)
    for flags in (0x02, 0x06):
        buf[desc + 5] = flags
        expect(f"Registering 0x{flags:02X}", baseline is None)
    ct.c_uint32.from_buffer(buf, desc).value = index
    for flags in (0x06, 0x16, 0x1E, 0x5E):
        buf[desc + 5] = flags
        expect(f"Indexed 0x{flags:02X}", baseline is None)
    registry[index] = base + target.ITEM_SYSTEM_DESCRIPTOR
    expect("Wrong type at the registered index", False)
    registry[index] = base + desc
    buf[desc + 5] = 0xDE
    expect("Unknown flags", False)
    buf[desc + 5] = 0x5E
    buf[target.ITEM_LOOKUP_CORE] = 0x90
    expect("Modified item lookup", False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("--baseline", type=Path, help="1.1.3 test DLL exposing Probe")
    args = parser.parse_args()
    check(args.exe, args.baseline.resolve() if args.baseline else None)
