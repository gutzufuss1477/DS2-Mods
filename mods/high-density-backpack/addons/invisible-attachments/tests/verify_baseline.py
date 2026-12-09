"""Read-only EXE, instruction, artifact and coexistence validation."""
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

import capstone
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generate_baseline import EXPECTED_SHA, load_exe

def signatures(text):
    for rva,length,raw in re.findall(r'\{0x([0-9A-Fa-f]+)u?,(\d+),\{([^}]+)\}',text):
        yield int(rva,16),int(length),bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]+)',raw))[:int(length)]

def main():
    data,pe,get=load_exe(sys.argv[1])
    guards=list(signatures((ROOT/'src/baseline.hpp').read_text()))
    assert len(guards)==24
    for rva,length,raw in guards:
        assert len(raw)==length and get(rva,length)==raw,hex(rva)
    md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64);md.detail=True
    start,end=0xB3B170,0xB3DC3A
    instructions=list(md.disasm(get(start,end-start),start))
    assert instructions[-1].address+instructions[-1].size==end
    by_address={x.address:x for x in instructions}
    hook=by_address[0xB3DC22]
    assert hook.mnemonic=='call' and hook.size==5 and hook.operands[0].imm==0x2AC7EA0
    assert by_address[0xB3B19F].mnemonic=='mov'
    assert by_address[0xB3B19F].op_str=='qword ptr [rsp + 0x70], rcx'
    assert by_address[0xB3B17B].mnemonic=='sub' and by_address[0xB3B17B].op_str=='rsp, 0x288'
    # Audit every native write to RDI. The original argument spill at RSP+70
    # is reused by inventory-vector helpers later and must NOT be read at exit.
    writes=[]
    for ins in instructions:
        _,written=ins.regs_access()
        if capstone.x86.X86_REG_RDI in written or capstone.x86.X86_REG_EDI in written:
            writes.append((ins.address,ins.mnemonic,ins.op_str))
    assert writes==[
        (0xB3B19C,'mov','rdi, rcx'),
        (0xB3C46D,'xor','edi, edi'),
        (0xB3C52A,'mov','rdi, qword ptr [rsp + 0x70]'),
        (0xB3DB48,'add','rdi, 0x5440'),
        (0xB3DBF3,'add','rdi, 8'),
        (0xB3DC37,'pop','rdi'),
    ]
    assert by_address[0xB3DBF7].op_str=='ebx, 2'
    assert by_address[0xB3DBFA].mnemonic=='jb' and by_address[0xB3DBFA].operands[0].imm==0xB3DB50
    # Every return goes through this common epilogue; no branch can enter the
    # overwritten displacement, and the 8-byte CAS preserves surrounding bytes.
    assert [x.address for x in instructions if x.mnemonic=='ret']==[0xB3DC39]
    for ins in instructions:
        if (ins.mnemonic.startswith('j') or ins.mnemonic=='call') and ins.operands:
            op=ins.operands[0]
            if op.type==capstone.x86.X86_OP_IMM:
                assert not 0xB3DC22<op.imm<0xB3DC27,(hex(ins.address),hex(op.imm))
    assert get(0xB3DC20,8)==bytes.fromhex('33 cc e8 79 a2 f8 01 c5')
    # Verify the actual instructions proving the crystal field, not only C pseudocode.
    assert next(md.disasm(get(0xF36254,4),0xF36254)).op_str=='rbx, qword ptr [rax + 0x28]'
    assert next(md.disasm(get(0xF364B2,7),0xF364B2)).op_str=='qword ptr [rdi + 0x2b8], rsi'
    main_root=ROOT.parents[1]/'source'
    source=(main_root/'src/high_density_backpack_modules.cpp').read_text()
    main_patches=[]
    for name in ['PATCHES','INLINE_HOOKS']:
        body=source.split(' '+name+'[] = {',1)[1].split('\n};',1)[0]
        main_patches += [(a,a+n) for a,n,_ in signatures(body)]
    body=source.split(' HOOKS[] = {',1)[1].split('\n};',1)[0]
    main_patches += [(int(a,16),int(a,16)+5) for a in re.findall(r'\{0x([0-9a-fA-F]+),0x',body)]
    assert len(main_patches)==63,len(main_patches)
    def overlaps(a,b,c,d): return a<d and c<b
    for a,b in main_patches:
        assert not overlaps(a,b,0xB3DC20,0xB3DC28),'Patch conflict with main mod'
        for c,n,_ in guards:
            assert not overlaps(a,b,c,c+n),f'Guard conflicts with main mod at {a:X}'
    for c,n,_ in signatures((main_root/'src/baseline_signatures.h').read_text()):
        assert not overlaps(c,c+n,0xB3DC20,0xB3DC28),'Main-mod guard conflicts with add-on'
    er,es=struct.unpack_from('<II',data,pe+24+112+24)
    functions=list(struct.iter_unpack('<III',get(er,es)))
    owner=next((a,b,u) for a,b,u in functions if a<=0xB3DC22<b)
    assert owner[0]==0xB3DC18 and owner[1]==end
    # MSVC emits chained unwind ranges for this function's partial epilogues.
    # Resolve the chain rather than mistaking the last range for another function.
    root=owner
    seen=set()
    while get(root[2],1)[0]>>3 & 4:
        assert root[2] not in seen,'Unwind cycle'
        seen.add(root[2])
        count=get(root[2]+2,1)[0]
        chain=root[2]+4+((count+1)&~1)*2
        root=struct.unpack('<III',get(chain,12))
    assert root[0]==start
    print(f'PASS: exact EXE hash, {len(guards)} guards, crystal field, common epilogue, branches and native unwind range')
    print(f'PASS: no intersection with {len(main_patches)} main-mod patches or guards (Clean/Classic Overlap; either load order)')
    binary=ROOT/'dist/DS2_BackpackVisibility.asi'
    assert binary.exists()
    report={'exe_sha256':EXPECTED_SHA,'exe_version':'1.10.89.0','guard_count':len(guards),
            'main_mod_windows_checked':len(main_patches),'call_rva':'0xB3DC22',
            'atomic_window_rva':'0xB3DC20','native_function_rva':hex(root[0]),
            'asi_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
            'in_game_tested':False}
    (ROOT/'build/baseline-report.json').write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
