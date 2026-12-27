"""Exercise the compiled switch and emulate the two affected blocks offline."""
import ctypes as C
import hashlib
from pathlib import Path
from struct import pack, unpack_from
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/testpackages"))
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RSP, UC_X86_REG_RDI, UC_X86_REG_R13, UC_X86_REG_R12

ENTRY, SITE, END = 0x12333F0, 0x1233560, 0x1235DA7
ORDINARY, FLAGGED, EXIT = 0x123357A, 0x1233653, 0x1235D89
exe = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(exe).hexdigest() == "bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b"
pe = unpack_from("<I", exe, 0x3C)[0]
text = pe + 24 + unpack_from("<H", exe, pe + 20)[0]
assert exe[text:text+5] == b".text"
rva, size, offset = unpack_from("<III", exe, text + 12)
assert rva <= ENTRY < END < rva + size
delta = offset - rva
stock = exe[ENTRY + delta:END + delta]

# The impact and both fall routes must still lead into this damage routine.
for site, target in [(0x1F1F2B2, 0x119AC70), (0x1F1FDD6, 0x119AD60),
                     (0x1F1FE81, 0x119AE60), (0x119AD18, ENTRY),
                     (0x119AE12, ENTRY), (0x119AF12, ENTRY)]:
    assert exe[site + delta] == 0xE8
    assert site + 5 + unpack_from("<i", exe, site + delta + 1)[0] == target

fixture = C.WinDLL(str(ROOT / "build/vehicle_tests.dll"))
install = fixture.TestTruckCargo
install.argtypes = [C.c_void_p, C.c_wchar_p]
install.restype = C.c_char_p
k32 = C.WinDLL("kernel32", use_last_error=True)
k32.VirtualAlloc.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.c_ulong]
k32.VirtualAlloc.restype = C.c_void_p
k32.VirtualFree.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong]
k32.VirtualProtect.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.POINTER(C.c_ulong)]
base = k32.VirtualAlloc(None, END, 0x3000, 4)
assert base
ini = str(ROOT / "config/TruckCargoProtection.ini")


def protect(mode):
    old = C.c_ulong()
    assert k32.VirtualProtect(base + ENTRY, END - ENTRY, mode, C.byref(old))
    return old.value


def snapshot():
    return C.string_at(base + ENTRY, END - ENTRY)


try:
    # Only a private fixture is changed. It is never executed by the host CPU.
    C.memmove(base, exe[:0x1000], 0x1000)
    C.memmove(base + ENTRY, stock, len(stock))
    assert b"denied" in install(base, ini)
    assert protect(0x20) == 4
    with tempfile.TemporaryDirectory() as td:
        for index, value in enumerate([None, "0", "2", "-1", "1oops", ""]):
            path = Path(td) / f"{index}.ini"
            if value is not None:
                path.write_text(f"[TruckCargoProtection]\nEnabled={value}\n")
            assert b"OFF" in install(base, str(path))
            assert snapshot() == stock
    for address in [pe + 8, 0x123349A, SITE, 0x1233574, 0x1233587, EXIT]:
        protect(4)
        x = C.c_ubyte.from_address(base + address)
        x.value ^= 1
        protect(0x20)
        before = snapshot()
        assert b"mismatch" in install(base, ini)
        assert before == snapshot()
        protect(4)
        x.value ^= 1
        protect(0x20)
    assert b"ACTIVE" in install(base, ini)
    updated = snapshot()
    assert updated != stock
    assert updated[:SITE-ENTRY] == stock[:SITE-ENTRY]
    assert updated[SITE-ENTRY+15:] == stock[SITE-ENTRY+15:]
    assert b"mismatch" in install(base, ini) and snapshot() == updated
    assert protect(4) == 0x20
finally:
    assert k32.VirtualFree(base, 0, 0x8000)


def emulate(code):
    cpu = Uc(UC_ARCH_X86, UC_MODE_64)
    cpu.mem_map(0x1233000, 0x3000)
    cpu.mem_write(ENTRY, code)
    item, slot, carrier = 0x20000, 0x21000, 0x22000
    cpu.mem_map(item, 0x5000)
    cpu.reg_write(UC_X86_REG_RSP, 0x24000)
    cpu.reg_write(UC_X86_REG_RDI, item)
    cpu.mem_write(slot + 8, pack("<Q", carrier))
    visited = []

    def stop(uc, address, size, data):
        if address in (ORDINARY, FLAGGED, EXIT):
            visited.append(address)
            uc.emu_stop()

    cpu.hook_add(UC_HOOK_CODE, stop)
    for kind in [6, None, 1, 6, 5, *range(256)]:
        # Slot 6 on Sam must not count as truck cargo.
        cpu.mem_write(item + 0x98, pack("<Q", 0 if kind is None else slot))
        cpu.mem_write(slot, bytes([6 if kind != 6 else 0]))
        cpu.mem_write(carrier + 0x10, bytes([kind or 0]))
        cpu.emu_start(0x1233469, 0x12334A4, count=32)
        assert cpu.reg_read(UC_X86_REG_R13) & 255 == (kind or 0)
        assert cpu.reg_read(UC_X86_REG_R12) & 255 == (255 if kind is None else (0 if kind == 6 else 6))
        # Skip the unmodified game-state checks and calls between these blocks.
        for flags in [0, 1, 2, 3, 0x100000, 0x100002, 0xFFEFFFFD, 0xFFFFFFFF]:
            cpu.mem_write(item + 0xEC, pack("<I", flags))
            visited.clear()
            cpu.emu_start(0x123354A, 0, count=32)
            expected = FLAGGED if flags & 0x100002 else ORDINARY
            if code == updated and kind == 6:
                expected = EXIT
            assert visited == [expected], (kind, flags, visited, expected)
            yield visited[0]


baseline = list(emulate(stock))
protected = list(emulate(updated))
assert len(baseline) == len(protected) == 2088
assert protected.count(EXIT) == 24 and baseline.count(EXIT) == 0
print("PASS: INI, build and conflict guards, page restoration, collision and landing callers, "
      "2088 paired carrier/flag cases including unload and slot 6 on Sam")
