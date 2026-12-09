"""Extract small, version-pinned instruction guards from the supported EXE."""
import hashlib
import struct
import sys
from pathlib import Path

EXPECTED_SHA = 'bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b'
ROOT = Path(__file__).resolve().parents[1]
WINDOWS = [
    (0xB3B170, 52),       # native frame, cookie, original RDI=info
    (0xB3C52A, 5),        # RDI restored before RSP+70 becomes a temporary vector
    (0xB3DB3F, 17),       # customization branch, RDI += 5440
    (0xB3DBF1, 15),       # exactly two charm iterations, final RDI=info+5450
    (0xB3DC18, 34),       # common epilogue, including original cookie call
    (0xB3D36D, 22),       # module actor/model fields; ends before main mod hook
    (0xB3D9EF, 7),        # two charm entity pointers, info+5440
    (0xB3DA40, 22),       # charm model/shadow call
    (0xF36249, 15),       # component resource +30, ChiralCylinderEntity +28
    (0xF362FA, 8),        # create cylinder entity
    (0xF3647A, 7),        # cylinder children, Entity+88
    (0xF3649F, 7),        # next sibling, Entity+90
    (0xF364B2, 7),        # cylinder stored at DSBackpackComponent+2B8
    (0x22A8D0, 24), (0x33B480, 24), (0x11FFA0, 24),
    (0x435D5B0, 8), (0x4355C10, 8), # immutable sizes; RTTI range fields are runtime-assigned
    (0xEEFE89, 23), (0xB41428, 12), (0xB41440, 7),
    (0xB41478, 27), (0xB41499, 30), (0xB414C1, 7),
]

def load_exe(path):
    data = Path(path).read_bytes()
    assert hashlib.sha256(data).hexdigest() == EXPECTED_SHA, 'Unsupported executable SHA-256'
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    assert struct.unpack_from('<I', data, pe+8)[0] == 0x6A3DAE46
    assert struct.unpack_from('<I', data, pe+0x50)[0] == 0xB292000
    start = pe+24+struct.unpack_from('<H', data, pe+20)[0]
    sections = [struct.unpack_from('<IIII', data, start+40*i+8)
                for i in range(struct.unpack_from('<H', data, pe+6)[0])]
    def get(rva, size):
        for _, va, raw_size, raw in sections:
            if va <= rva and rva+size <= va+raw_size:
                return data[raw+rva-va:raw+rva-va+size]
        raise ValueError(f'Unmapped RVA: {rva:X}')
    return data, pe, get

def generate(path):
    _, _, get = load_exe(path)
    rows = ['#pragma once', '// Generated from the SHA-256-pinned 1.10.89.0 EXE.',
            'struct Signature {u32 rva,size;u8 bytes[64];};',
            'static const Signature Signatures[] = {']
    for rva, size in WINDOWS:
        raw = ','.join(f'0x{x:02X}' for x in get(rva, size))
        rows.append(f'    {{0x{rva:08X},{size},{{{raw}}}}},')
    rows += ['};', '']
    (ROOT/'src/baseline.hpp').write_text('\n'.join(rows), encoding='utf-8')

if __name__ == '__main__':
    generate(sys.argv[1])
