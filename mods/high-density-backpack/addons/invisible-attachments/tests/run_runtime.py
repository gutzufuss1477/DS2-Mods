import ctypes
import hashlib
import json
import sys
import tempfile
from pathlib import Path

dll=ctypes.CDLL(str(Path(sys.argv[1]).resolve()))
result=dll.run_tests()
assert result==0, f'runtime_tests.cpp line {result}'
print('PASS: visibility, logical state, ownership, lifecycle, main-mod coexistence, native epilogue ABI, atomic patch/rollback')
dll.test_ini.argtypes=[ctypes.c_wchar_p,ctypes.c_int]
with tempfile.TemporaryDirectory(prefix='ds2-backpack-visibility-') as folder:
    root=Path(folder)
    cases=[('0',0),('1',1),(' 1 ',1),('2',-1),('true',-1),('01',-1),('1x',-1),('1'*80,-1)]
    for i,(value,wanted) in enumerate(cases):
        path=root/f'case-{i}.ini'
        path.write_text(f'[BackpackVisibility]\nHideAttachmentsAndCrystalContainer={value}\n',encoding='utf-8')
        assert dll.test_ini(str(path),wanted)==0,(value,wanted)
    assert dll.test_ini(str(root/'missing.ini'),1)==0
    empty=root/'empty.ini';empty.write_text('[BackpackVisibility]\n',encoding='utf-8')
    assert dll.test_ini(str(empty),1)==0
print('PASS: real Windows INI parsing, disabled/enabled/missing/invalid/truncated values')
root=Path(__file__).resolve().parents[1]
sources=sorted([*root.joinpath('src').glob('*'),*root.joinpath('tests').glob('*'),*root.joinpath('scripts').glob('*.ps1')])
source_hashes={str(p.relative_to(root)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest()
               for p in sources if p.is_file()}
report={'passed':True,'sources':source_hashes,
        'asi_sha256':hashlib.sha256((root/'dist/DS2_BackpackVisibility.asi').read_bytes()).hexdigest()}
(root/'build/runtime-report.json').write_text(json.dumps(report,indent=2)+'\n')
