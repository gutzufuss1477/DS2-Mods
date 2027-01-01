"""Disassemble copies of DS2's construction checks. Requires capstone and a local DS2.exe."""
from pathlib import Path
import sys

import capstone
from test_runtime import LOW, HIGH, signature_block
from validate_target import PEImage, PATCHES


def main(path):
    if not __debug__:
        raise RuntimeError("Run without -O so assertions are enabled")
    pe = PEImage(path)
    for site in PATCHES:
        assert pe.read_rva(site.rva, 20) == site.signature, site.name
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    decoder.detail = True
    code = bytearray(pe.read_rva(LOW, HIGH - LOW))

    def ins(rva):
        offset = rva - LOW
        return next(decoder.disasm(bytes(code[offset:offset+15]), rva, count=1))

    # Independent anchors for the invalidation stores, callers and their success test.
    for rva, reason in ((0x133E31E, 0x526), (0x133773B, 0x522), (0x1331F32, 0x526)):
        inst = ins(rva)
        clear = ins(rva + inst.size)
        assert inst.mnemonic == clear.mnemonic == "mov"
        assert inst.operands[0].mem.disp == reason and inst.operands[1].imm == 1
        assert clear.operands[0].mem.disp == 0xA8 and clear.operands[1].imm == 0
        assert inst.operands[0].mem.base == clear.operands[0].mem.base
    for rva in (0x1334160, 0x1335992, 0x133B6AD, 0x133E5BB, 0x1341433, 0x1341F9D, 0x134274F):
        seq = list(decoder.disasm(pe.read_rva(rva, 16), rva, count=3))
        assert seq[0].mnemonic == "call" and seq[0].operands[0].imm == 0x132C390
        assert seq[1].mnemonic == "cmp" and seq[1].op_str == "al, 0x3b" and seq[2].mnemonic == "je"
    print("PASS three rejection blocks and seven cell evaluator callers")

    for options in range(8):
        slopes, uneven, obstacles = options & 1, options & 2, options & 4
        block = signature_block(options << 3)
        for site in PATCHES:
            i = site.rva - LOW
            code[i:i+20] = block[i:i+20]
        for rva, active, original, dest in (
            (0x133E2DC, slopes, "jne", 0x133E32C),
            (0x13376EF, obstacles, "je", 0x1337749),
        ):
            branch = ins(rva)
            assert branch.size == 2 and branch.mnemonic == ("jmp" if active else original)
            assert branch.operands[0].imm == dest
        # Samples still feed the alignment code. A self-compare takes JBE for any finite span.
        assert ins(0x1331E51).operands[0].imm == 0x1331FC7
        diff = ins(0x1331E70)
        assert diff.mnemonic == "vcomisd" and diff.op_str == ("xmm1, xmm1" if uneven else "xmm1, xmm0")
        branch = ins(0x1331E74)
        assert branch.mnemonic == "jbe" and branch.operands[0].imm == 0x1331F52
        for rva in (0x132C5AD, 0x132C79E, 0x132C7AD):
            assert ins(rva).mnemonic == "mov" and ins(rva).operands[1].imm == (0x3B if obstacles else 0x2A)
        assert ins(0x132C7A3).operands[1].imm == (0x3B if slopes else 0x2E)
        assert ins(0x132C7A8).mnemonic == "cmove"
        for rva, reason in ((0x132C521, 0x23), (0x132C5B4, 0x26), (0x132C5BB, 0x25)):
            assert ins(rva).operands[1].imm == reason
    print("PASS eight terrain configurations, jump destinations, alignment and unrelated cell codes")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
