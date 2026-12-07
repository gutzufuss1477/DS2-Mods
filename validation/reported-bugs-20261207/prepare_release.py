from pathlib import Path
import hashlib, json, shutil

repo=Path(__file__).resolve().parents[2]
manager=repo/'mods/ds2-mod-suite-all-in-one-installer-and-manager/desktop-rust'
out=Path('D:/DS2-Rust-Manager-build/bugfix-2026-12-07')
out.mkdir(parents=True,exist_ok=True)
shutil.copytree('D:/DS2-Rust-Manager-build/release-1.16.1/input',out/'input',dirs_exist_ok=True)
binary=repo/'build/reported-bugs-20261207/lost-cargo-likes-booster/ds2_lost_cargo_likes_booster.asi'
newhash=hashlib.sha256(binary.read_bytes()).hexdigest().upper()
catalog_path=manager/'catalog.json'
catalog=json.loads(catalog_path.read_text(encoding='utf-8'))
catalog['suiteVersion']='1.16.2'
mod=next(m for m in catalog['mods'] if m['id']=='lost-cargo-likes-booster')
mod['version']='1.1.2'
f=next(f for f in mod['files'] if f['kind']=='binary')
if f['sha256']!=newhash and f['sha256'] not in f['previousHashes']:
    f['previousHashes'].append(f['sha256'])
f['sha256']=newhash
shutil.copy2(binary,out/'input'/f['payload'])
catalog_path.write_text(json.dumps(catalog,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
for relative in ['package.json','package-lock.json','src-tauri/Cargo.toml','src-tauri/Cargo.lock','src-tauri/tauri.conf.json','ui/index.html']:
    p=manager/relative
    p.write_text(p.read_text(encoding='utf-8').replace('1.16.1','1.16.2'),encoding='utf-8')
print(json.dumps({'version':'1.16.2','lostCargoVersion':'1.1.2','binarySha256':newhash,'input':str(out/'input')}))
