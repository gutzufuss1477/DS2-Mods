"""Create the complete portable release. Never modifies source payloads."""
import argparse, hashlib, json, tempfile, zipfile
import os
import re
import shutil
import subprocess
import uuid
from pathlib import Path, PurePosixPath
from prepare import verify_debug_log_default

def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()


def validate_native_member(name, raw, expected):
    suffix = Path(name).suffix.lower()
    manager = name == 'DS2ModManager.exe'
    catalog_plugin = name in expected and suffix in {'.asi', '.dll'}
    if not (manager or catalog_plugin):
        if raw.startswith(b'MZ') or suffix in {'.exe', '.asi', '.dll'}:
            raise ValueError(f'Unlisted native file: {name}')
        return False

    # The supported game, loader and manager are all Windows x64 binaries.
    offset = int.from_bytes(raw[0x3c:0x40], 'little')
    if (not raw.startswith(b'MZ') or offset < 0x40 or offset + 26 > len(raw)
            or raw[offset:offset + 4] != b'PE\0\0'
            or int.from_bytes(raw[offset + 4:offset + 6], 'little') != 0x8664
            or int.from_bytes(raw[offset + 24:offset + 26], 'little') != 0x20b):
        raise ValueError(f'Expected a Windows x64 PE file: {name}')
    characteristics = int.from_bytes(raw[offset + 22:offset + 24], 'little')
    if bool(characteristics & 0x2000) != catalog_plugin:
        raise ValueError(f'Unexpected executable/DLL type: {name}')
    return True


def verify_control_flow_guard(path):
    reader = shutil.which('llvm-readobj')
    if not reader:
        reader = Path(os.environ.get('ProgramFiles', 'C:/Program Files')) / 'LLVM/bin/llvm-readobj.exe'
        if not reader.is_file():
            raise FileNotFoundError('LLVM llvm-readobj is required to verify the native release files.')
    result = subprocess.run([reader, '--file-headers', '--coff-load-config', path],
                            capture_output=True, text=True, check=True)
    required = ('IMAGE_DLL_CHARACTERISTICS_GUARD_CF (', 'CF_INSTRUMENTED (', 'CF_FUNCTION_TABLE_PRESENT (')
    count = re.search(r'^\s*GuardCFFunctionCount:\s*(\d+)\s*$', result.stdout, re.MULTILINE)
    if not all(flag in result.stdout for flag in required) or not count or int(count[1]) == 0:
        raise ValueError(f'Missing Control Flow Guard instrumentation or target table: {path.name}')


def validate_members(files, expected):
    # Windows extraction is case-insensitive and has reserved device names.
    seen = {"manifest.json"}
    for name in files:
        if not isinstance(name, str) or not name or "\\" in name:
            raise ValueError(f"Unsafe archive member: {name!r}")
        path = PurePosixPath(name)
        parts = name.split("/")
        if path.is_absolute() or any(
            not part or part in {".", ".."} or part.endswith((" ", ".")) or
            any(ord(ch) < 32 or ch in '<>:"|?*' for ch in part) or
            re.fullmatch(r"(?:CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³]|CONIN\$|CONOUT\$)", part.split(".")[0], re.I)
            for part in parts
        ):
            raise ValueError(f"Unsafe archive member: {name!r}")
        key = name.casefold()
        if key in seen:
            raise ValueError(f"Duplicate archive member: {name}")
        seen.add(key)
    if not set(expected).issubset(files):
        raise ValueError("Expected catalog member missing")
    for key in seen:
        parts = key.split("/")
        if any("/".join(parts[:i]) in seen for i in range(1, len(parts))):
            raise ValueError(f"File/directory collision: {key}")


def publish_verified(out, stage, flavor, filename, manifest):
    # TemporaryDirectory is deliberately private. On NTFS, renaming a child
    # out of that directory may retain its private ACL. Copy into a newly
    # created directory inheriting the caller-selected output permissions.
    # Do not grant broader permissions or alter the private scratch ACL.
    publish = out / (".publish-" + uuid.uuid4().hex)
    publish.mkdir()
    try:
        copied = publish / flavor
        shutil.copytree(stage / flavor, copied, copy_function=shutil.copyfile)
        shutil.copyfile(stage / filename, publish / filename)
        if digest(stage / filename) != digest(publish / filename):
            raise ValueError("Published archive copy mismatch")
        root = copied / "DS2-Mod-Suite"
        for name, record in manifest.items():
            if digest(root / name) != record["sha256"]:
                raise ValueError(f"Published member copy mismatch: {name}")
        if digest(root / "manifest.json") != digest(stage / flavor / "DS2-Mod-Suite" / "manifest.json"):
            raise ValueError("Published manifest copy mismatch")
        if (out / flavor).exists() or (out / filename).exists():
            raise FileExistsError("Release destination already exists")
        copied.rename(out / flavor)
        try:
            (publish / filename).rename(out / filename)
        except OSError:
            (out / flavor).rename(copied)
            raise
    finally:
        shutil.rmtree(publish)


def write_variant(out, flavor, version, files, expected, guarded_files=()):
    validate_members(files, expected)
    if flavor not in {"complete", "manager-only"} or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.-]*", version):
        raise ValueError("Unsafe release name")

    filename = (f'DS2_Mod_Suite_v{version}.zip' if flavor == 'complete'
                else f'DS2_Manager_Only_v{version}_diagnostic.zip')
    archive = out / filename
    if archive.exists() or (out / flavor).exists():
        raise FileExistsError(f'Choose a fresh release destination: {out / flavor}')
    manifest = {}
    native_hashes = {}
    with tempfile.TemporaryDirectory(dir=out) as scratch:
        stage = Path(scratch)
        folder = stage / flavor / 'DS2-Mod-Suite'
        folder.mkdir(parents=True)
        for name, source in sorted(files.items()):
            raw = source.read_bytes()
            sha = hashlib.sha256(raw).hexdigest()
            if name in expected and sha != expected[name].lower():
                raise ValueError(f'Catalog hash mismatch: {name}')
            manifest[name] = {'sha256': sha, 'bytes': len(raw)}
            target = folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(raw)
            if name in guarded_files:
                verify_control_flow_guard(target)
        meta = {'variant': flavor, 'version': version, 'files': manifest}
        (folder / 'manifest.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
        members = sorted([*manifest, 'manifest.json'])
        with zipfile.ZipFile(stage / filename, 'w', compression=zipfile.ZIP_DEFLATED,
                             compresslevel=9) as packed:
            for name in members:
                packed.write(folder / name, 'DS2-Mod-Suite/' + name)
        with zipfile.ZipFile(stage / filename) as packed:
            if packed.namelist() != ['DS2-Mod-Suite/' + name for name in members]:
                raise ValueError('Archived file list mismatch')
            if json.loads(packed.read('DS2-Mod-Suite/manifest.json')) != meta:
                raise ValueError('Archived manifest mismatch')
            for name, record in manifest.items():
                raw = packed.read('DS2-Mod-Suite/' + name)
                if hashlib.sha256(raw).hexdigest() != record['sha256']:
                    raise ValueError(f'Archived file hash mismatch: {name}')
                if validate_native_member(name, raw, expected):
                    native_hashes[name] = record['sha256']
        publish_verified(out, stage, flavor, filename, manifest)
    return {'archive': str(archive), 'sha256': digest(archive), 'bytes': archive.stat().st_size,
            'exe_sha256': manifest['DS2ModManager.exe']['sha256'], 'file_count': len(manifest) + 1,
            'native_files': native_hashes}


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--payload-root',type=Path,required=True)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--include-diagnostic',action='store_true')
    args=parser.parse_args()
    base=Path(__file__).resolve().parent
    version=json.loads((base/'package.json').read_text())['version']
    data=json.loads((base/'src-tauri/generated/data.json').read_text(encoding='utf-8'))
    args.out.mkdir(parents=True,exist_ok=True)
    common={'DS2ModManager.exe':args.exe,'README.md':base/'README.md'}
    for f in args.payload_root.iterdir():
        if f.is_file() and (f.name.startswith('LICENSE') or f.name.startswith('THIRD_PARTY')):common['licenses/native/'+f.name]=f
    deps=json.loads((base/'build-dependencies.json').read_text(encoding='utf-8-sig'))
    notices=['# Rust / Tauri dependencies','', 'Versions and original license notices shipped with this build.','']
    for p in sorted(deps['packages'],key=lambda p:(p['name'],p['version'])):
        if not p.get('source'):continue
        notices.append(f"- {p['name']} {p['version']} — {p.get('license','see included notices')}")
        root=Path(p['manifest_path']).parent
        for f in root.iterdir():
            if f.is_file() and any(f.name.lower().startswith(s) for s in ['license','licence','notice','copying','copyright']):common[f"licenses/rust/{p['name']}-{p['version']}/{f.name}"]=f
    notices_path=args.out/'THIRD_PARTY_NOTICES.md';notices_path.write_text('\n'.join(notices)+'\n',encoding='utf-8')
    common['THIRD_PARTY_NOTICES.md']=notices_path
    manifests={}
    for flavor in (['manager-only','complete'] if args.include_diagnostic else ['complete']):
        files=dict(common)
        expected = {}
        guarded_files = set()
        if flavor=='complete':
            example = base.parents[2] / 'validation/mod-logging/DS2ModDiagnostics.ini'
            verify_debug_log_default(example.read_text(encoding='utf-8-sig'), example.name)
            example_member = 'examples/' + example.name
            files[example_member] = example
            expected[example_member] = digest(example)
            specs=[data['catalog']['loader']]+[f for m in data['catalog']['mods'] for f in m['files']]
            for f in specs:
                name = f['payload']
                if f['sha256'].upper() in data['catalog'].get('quarantinedBinaries', {}):
                    raise ValueError(f'Quarantined catalog binary: {name}')
                if name in expected and expected[name].lower() != f['sha256'].lower():
                    raise ValueError(f'Conflicting catalog hashes: {name}')
                expected[name] = f['sha256']
                if f.get('requireControlFlowGuard'):
                    guarded_files.add(name)
                files[name] = args.payload_root / name
        manifests[flavor] = write_variant(args.out, flavor, version, files, expected, guarded_files)
    (args.out/'artifacts.json').write_text(json.dumps(manifests,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(manifests,indent=2))
if __name__=='__main__':main()
