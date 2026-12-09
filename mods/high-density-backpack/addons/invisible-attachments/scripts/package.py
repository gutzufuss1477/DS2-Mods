import hashlib
import json
import zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
VERSION='1.0.0'
NAME=f'DS2_Backpack_Visibility_Addon_v{VERSION}'
out=ROOT/'release';out.mkdir(exist_ok=True)
binary=ROOT/'dist/DS2_BackpackVisibility.asi'
sha=lambda b:hashlib.sha256(b).hexdigest()
report=json.loads((ROOT/'build/baseline-report.json').read_text())
assert report['asi_sha256']==sha(binary.read_bytes()),'Binary changed after baseline validation'
runtime=json.loads((ROOT/'build/runtime-report.json').read_text())
assert runtime['passed'] and runtime['asi_sha256']==report['asi_sha256'],'Missing/mismatched passing runtime tests'
for path,digest in runtime['sources'].items():
    assert sha((ROOT/path).read_bytes())==digest,f'Source changed after runtime tests: {path}'
files={
    'DS2_BackpackVisibility.asi':binary.read_bytes(),
    'DS2_BackpackVisibility.ini':(ROOT/'config/DS2_BackpackVisibility.ini').read_bytes(),
    'README_DE.txt':(ROOT/'README_DE.txt').read_bytes(),
    'README_EN.txt':(ROOT/'README_EN.txt').read_bytes(),
}
manifest={'name':'Backpack Visibility Add-on','version':VERSION,'in_game_tested':True,
          'validation':{
              'date':'2026-12-09',
              'method':'User visual confirmation with High Density Backpack Clean 1.1.0',
              'confirmed_contexts':['backpack customization','gameplay'],
              'tested_build':'0.1.0-test.1',
              'release_changes':'Version label and documentation only; hiding logic unchanged',
              'not_visually_verified':['every module/charm variant','Classic Overlap',
                                       'disable/restart restoration','cutscenes and detached crystal actions']},
          'supported_exe_sha256':report['exe_sha256'],
          'files':{name:sha(content) for name,content in files.items()}}
files['manifest.json']=(json.dumps(manifest,indent=2)+'\n').encode()
archive=out/f'{NAME}.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as zip:
    for name,content in files.items():
        meta=zipfile.ZipInfo(name,date_time=(2026,12,9,0,0,0))
        meta.compress_type=zipfile.ZIP_DEFLATED
        zip.writestr(meta,content)
with zipfile.ZipFile(archive) as zip:
    assert zip.testzip() is None
    assert set(zip.namelist())==set(files)
    for name,content in files.items():assert zip.read(name)==content,name
(out/f'{NAME}_SHA256.txt').write_text(f'{sha(archive.read_bytes()).upper()}  {archive.name}\n')
(out/f'{NAME}_manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f'PASS: archive integrity and all {len(files)} entries verified')
print(archive)
print(f'SHA256 {sha(archive.read_bytes()).upper()}')
