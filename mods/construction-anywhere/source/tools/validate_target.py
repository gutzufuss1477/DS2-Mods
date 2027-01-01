#!/usr/bin/env python3
from __future__ import annotations

import argparse
import hashlib
import struct
from dataclasses import dataclass
from pathlib import Path

EXPECTED_TIMESTAMP = 0x6A3DAE46
EXPECTED_IMAGE_SIZE = 0x0B292000
EXPECTED_SHA256 = "BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B"


@dataclass(frozen=True)
class Patch:
    name: str
    rva: int
    signature: bytes


PATCHES = (
    Patch(
        "NearbyFacility",
        0x01337820,
        bytes.fromhex(
            "40 53 41 54 41 57 48 81 EC 10 04 00 00 48 8B 05 CC 1F 68 02"
        ),
    ),
    Patch(
        "PermittedArea",
        0x01336530,
        bytes.fromhex(
            "48 89 5C 24 08 57 48 83 EC 40 48 8B 5A 08 48 8B FA E8 6A A5"
        ),
    ),
    Patch(
        "UnconstructableArea",
        0x01339AE0,
        bytes.fromhex(
            "4C 8B DC 49 89 5B 20 56 57 41 54 41 56 41 57 48 81 EC 30 03"
        ),
    ),
    Patch(
        "CheckGround", 0x0133E2D7,
        bytes.fromhex("0F 4C C1 85 C0 75 4E 8B 96 28 04 00 00 48 8D 8E 28 04 00 00"),
    ),
    Patch(
        "CheckCollisionPlayerToFacility", 0x013376E8,
        bytes.fromhex("E8 13 9A 11 01 85 C0 74 58 8B 97 E8 03 00 00 48 8D 8F E8 03"),
    ),
    Patch(
        "AroundOutTransform", 0x01331E6C,
        bytes.fromhex("C5 FA 5A C0 C5 F9 2F C8 0F 86 D8 00 00 00 B9 30 00 00 00 C5"),
    ),
    Patch(
        "CellObstacle", 0x0132C5AD,
        bytes.fromhex("B0 2A E9 6F FF FF FF B0 26 E9 68 FF FF FF B0 25 E9 61 FF FF"),
    ),
    Patch(
        "CellTerrain", 0x0132C79E,
        bytes.fromhex("B8 2A 00 00 00 B9 2E 00 00 00 0F 44 C1 EB 02 B0 2A 48 8B 5C"),
    ),
)


class PEImage:
    def __init__(self, path: Path) -> None:
        self.path = path
        self.data = path.read_bytes()
        if len(self.data) < 0x40 or self.data[:2] != b"MZ":
            raise ValueError("not an MZ executable")
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        if pe + 24 > len(self.data):
            raise ValueError("truncated PE header")
        if self.data[pe : pe + 4] != b"PE\0\0":
            raise ValueError("not a PE image")
        coff = pe + 4
        if struct.unpack_from("<H", self.data, coff)[0] != 0x8664:
            raise ValueError("not an x64 executable")
        self.section_count = struct.unpack_from("<H", self.data, coff + 2)[0]
        self.timestamp = struct.unpack_from("<I", self.data, coff + 4)[0]
        optional_size = struct.unpack_from("<H", self.data, coff + 16)[0]
        optional = coff + 20
        if optional_size < 60:
            raise ValueError("optional header is too small")
        if optional + optional_size > len(self.data):
            raise ValueError("truncated optional header")
        if struct.unpack_from("<H", self.data, optional)[0] != 0x20B:
            raise ValueError("not a PE32+ image")
        self.image_size = struct.unpack_from("<I", self.data, optional + 56)[0]
        section_table = optional + optional_size
        if section_table + self.section_count * 40 > len(self.data):
            raise ValueError("truncated section table")
        self.sections: list[tuple[int, int, int, int]] = []
        for index in range(self.section_count):
            offset = section_table + index * 40
            virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from(
                "<IIII", self.data, offset + 8
            )
            self.sections.append((virtual_address, virtual_size, raw_offset, raw_size))

    def read_rva(self, rva: int, size: int) -> bytes:
        for virtual_address, _virtual_size, raw_offset, raw_size in self.sections:
            delta = rva - virtual_address
            if 0 <= delta and delta + size <= raw_size:
                offset = raw_offset + delta
                if offset + size > len(self.data):
                    raise ValueError(f"RVA 0x{rva:X} points past end of file")
                return self.data[offset : offset + size]
        raise ValueError(f"RVA 0x{rva:X} is outside mapped sections")


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate the DS2 Construction Anywhere target")
    parser.add_argument("exe", type=Path, help="path to DS2.exe")
    args = parser.parse_args()

    try:
        pe = PEImage(args.exe)
    except (OSError, ValueError, struct.error) as error:
        print(f"ERROR: {error}")
        return 1
    digest = hashlib.sha256(pe.data).hexdigest().upper()
    checks = {
        "timestamp": pe.timestamp == EXPECTED_TIMESTAMP,
        "image_size": pe.image_size == EXPECTED_IMAGE_SIZE,
        "sha256": digest == EXPECTED_SHA256,
    }

    print(f"Target: {args.exe}")
    print(f"PE timestamp: 0x{pe.timestamp:08X}")
    print(f"Image size: 0x{pe.image_size:08X}")
    print(f"SHA-256: {digest}")
    try:
        for patch in PATCHES:
            actual = pe.read_rva(patch.rva, len(patch.signature))
            count = pe.data.count(patch.signature)
            signature_ok = actual == patch.signature
            unique_ok = count == 1
            checks[f"{patch.name}_signature"] = signature_ok
            checks[f"{patch.name}_unique"] = unique_ok
            print(f"{patch.name} @ 0x{patch.rva:X}: {actual.hex(' ').upper()}")
            print(f"{patch.name} occurrences: {count}")
    except ValueError as error:
        print(f"ERROR: {error}")
        return 1

    for name, ok in checks.items():
        print(f"{name}: {'OK' if ok else 'FAIL'}")
    return 0 if all(checks.values()) else 1


if __name__ == "__main__":
    raise SystemExit(main())
