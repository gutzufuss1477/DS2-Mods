"""Check optional logs in three released ASIs in a disposable Windows directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


COMPONENTS = {
    'all-containers-small': ('ds2_all_containers_small', 'AllContainersSmall'),
    'climbing-power-gloves-range': ('ds2_climbing_gloves_range', 'ClimbingGlovesRange'),
    'extended-bt-cord-cutting-range': ('ds2_extended_bt_cord_cutting_range', 'Range'),
}

# The test host contains no game code. The plugins' supported-game checks are
# left in place. The Windows loader runs their normal initialization path.
HOST = '''
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
class Probe {
    [DllImport("kernel32", CharSet=CharSet.Unicode)]
    static extern IntPtr LoadLibrary(string path);
    static int Main(string[] args) {
        if (LoadLibrary(Path.GetFullPath(args[0])) == IntPtr.Zero) return 2;
        Thread.Sleep(args.Length > 1 ? int.Parse(args[1]) : 750);
        return 0;
    }
}
'''


def run(package):
    manifest = json.loads((package / 'manifest.json').read_text(encoding='utf-8'))['files']
    compiler = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    checks = 0
    with tempfile.TemporaryDirectory(prefix='ds2-log-tests-') as temp:
        root = Path(temp)
        source = root / 'Host.cs'
        source.write_text(HOST, encoding='ascii')
        host = root / 'DS2.exe'
        subprocess.run([compiler, '/nologo', '/platform:x64', '/target:exe',
                        '/out:' + str(host), source], check=True)
        for mod, (name, section) in COMPONENTS.items():
            rel = Path('payload/mods') / mod
            for ext in ('.asi', '.ini'):
                member = rel / (name + ext)
                if hashlib.sha256((package / member).read_bytes()).hexdigest() != manifest[member.as_posix()]['sha256']:
                    raise ValueError(f'Package member differs from manifest: {member}')
            for case in ('missing_ini', 'defaults', 'off_existing', 'on', 'on_hard_link'):
                folder = root / mod / case
                folder.mkdir(parents=True)
                asi = folder / (name + '.asi')
                shutil.copyfile(package / rel / asi.name, asi)
                ini, log = asi.with_suffix('.ini'), asi.with_suffix('.log')
                keep = folder / 'keep.txt'
                sentinel = b'Existing test file'
                if case == 'defaults':
                    shutil.copyfile(package / rel / ini.name, ini)
                elif case != 'missing_ini':
                    flag = '0' if case == 'off_existing' else '1'
                    ini.write_text(f'[{section}]\nEnabled=0\nDebugLog={flag}\n', encoding='ascii')
                if case == 'on_hard_link':
                    keep.write_bytes(sentinel)
                    log.hardlink_to(keep)
                elif case == 'off_existing':
                    log.write_bytes(sentinel)
                subprocess.run([host, asi], cwd=folder, check=True, timeout=10)
                if case in ('missing_ini', 'defaults'):
                    ok = not log.exists()
                elif case == 'on':
                    ok = log.is_file() and log.stat().st_size > 0
                else:
                    ok = log.read_bytes() == sentinel
                    if case == 'on_hard_link':
                        ok = ok and keep.read_bytes() == sentinel
                if not ok:
                    raise RuntimeError(f'{mod}: unexpected file state in {case}')
                checks += 1
    print(f'{checks} packaged diagnostic-log checks passed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('package', type=Path, help='Extracted DS2-Mod-Suite folder')
    run(parser.parse_args().package.resolve())
