"""Probe the shipped Lost Cargo thread setup on a suspended disposable thread.

Never attaches to DS2 or modifies game files. Internal RVA is pinned to the
exact shipped SHA-256 and was recovered using Ghidra/REA.
"""
import ctypes as c
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

k = c.WinDLL('kernel32', use_last_error=True)
k.CreateThread.argtypes = [c.c_void_p, c.c_size_t, c.c_void_p, c.c_void_p, c.c_uint32, c.POINTER(c.c_uint32)]
k.CreateThread.restype = c.c_void_p
for name in ('SuspendThread', 'ResumeThread', 'CloseHandle'):
    getattr(k, name).argtypes = [c.c_void_p]
k.GetThreadContext.argtypes = [c.c_void_p, c.c_void_p]
k.SetThreadContext.argtypes = [c.c_void_p, c.c_void_p]
k.WaitForSingleObject.argtypes = [c.c_void_p, c.c_uint32]

tid = c.c_uint32()
thread = k.CreateThread(None, 0, c.cast(k.GetCurrentThreadId, c.c_void_p), None, 4, c.byref(tid))
assert thread
def context(offset=0):
    storage = c.create_string_buffer(1264)
    ptr = (c.addressof(storage) + 15) & ~15
    ptr += offset
    c.c_uint32.from_address(ptr + 0x30).value = 0x100013
    return storage, ptr

result = {}
try:
    for offset in (0, 8):
        storage, ptr = context(offset)
        c.set_last_error(0)
        ok = k.GetThreadContext(thread, ptr)
        result[f'context_alignment_{offset}'] = {'success': bool(ok), 'error': c.get_last_error()}
    if '--standalone' in sys.argv:
        archive=Path('D:/DS2-Rust-Manager-build/release1.15/nexus-245.zip')
        assert hashlib.sha256(archive.read_bytes()).hexdigest()=='445eeef8ebb8034d6fef734f94bd1b82899696c13bc7e152b57e340aa8fe1211'
        with zipfile.ZipFile(archive) as packed:
            raw=packed.read('ds2_lost_cargo_likes_booster.asi')
        assert hashlib.sha256(raw).hexdigest()=='ab5771528603819d193748394f7bd90a5eff6f588e110c9ed91087728e24c71a'
        artifact=Path('D:/DS2-Rust-Manager-build/bugfix-2026-12-07/standalone-nexus-245.asi')
        artifact.write_bytes(raw)
        # llvm-objdump/import cross-reference: GetThreadContext at 0x18000239c,
        # bp begins at 0x180002310 and passes aligned rsp+0x30 in this build.
        rva=0x2310
    elif '--fixed' in sys.argv:
        root=Path(__file__).resolve().parents[2]/'build/reported-bugs-20261207/lost-cargo-likes-booster'
        artifact=root/'ds2_lost_cargo_likes_booster.asi'
        manifest=json.loads((root/'manifest.json').read_text())
        assert hashlib.sha256(artifact.read_bytes()).hexdigest()==manifest['sha256'].lower()
        match=re.search(r'\?bp@@\S+\s+([0-9A-Fa-f]{16})\s+f', (root/'link.map').read_text())
        assert match
        rva=int(match[1],16)-0x180000000
    else:
        artifact = Path(r'D:\GhidraREA_12.2\inputs\ds2-bugfix-20261207\ds2_lost_cargo_likes_booster.asi')
        assert hashlib.sha256(artifact.read_bytes()).hexdigest() == '1a3024022b7dc7ccd73d0ec0442be3f8117eb969b0af63d356226d821e86ab9b'
        rva=0x2330
    dll = c.WinDLL(str(artifact))
    arm = c.WINFUNCTYPE(None, c.c_uint32, c.c_bool)(dll._handle + rva)
    arm(tid.value, True)
    storage, ptr = context()
    assert k.GetThreadContext(thread, ptr)
    result['standalone_binary' if '--standalone' in sys.argv else 'fixed_binary' if '--fixed' in sys.argv else 'shipped_binary'] = {
        'dr0': hex(c.c_uint64.from_address(ptr + 0x48).value),
        'dr7': hex(c.c_uint64.from_address(ptr + 0x70).value),
        'armed': bool(c.c_uint64.from_address(ptr + 0x70).value & 1),
    }
    # The thread never executes with a test breakpoint: clear before resuming.
    c.c_uint64.from_address(ptr + 0x48).value = 0
    c.c_uint64.from_address(ptr + 0x50).value = 0
    c.c_uint64.from_address(ptr + 0x70).value = 0
    assert k.SetThreadContext(thread, ptr)
finally:
    k.ResumeThread(thread)
    k.WaitForSingleObject(thread, 5000)
    k.CloseHandle(thread)
print(json.dumps(result, indent=2))
assert result['context_alignment_0']['success']
assert not result['context_alignment_8']['success']
assert result.get('standalone_binary',result.get('fixed_binary',result.get('shipped_binary')))['armed']==('--fixed' in sys.argv or '--standalone' in sys.argv)
