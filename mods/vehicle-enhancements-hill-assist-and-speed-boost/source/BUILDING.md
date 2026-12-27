# Building DS2 Vehicle Physics Core

Run from this directory with Visual Studio 2022 Build Tools for x64,
Windows SDK, CMake 3.21 or newer and 64-bit Python. The release was built
with MSVC. ClangCL is optional and requires the VS ClangCL toolset.

The ASI uses standard DLL CRT startup, static CRT, stack cookies (`/GS`), Control
Flow Guard, ASLR/NX and version resources. No extra runtime installation is needed.

Output: `build/DS2VehicleCore.asi`. Historical release/reference binaries stay
unchanged; a rebuilt binary has a different SHA-256.

Set `$env:DS2_EXE` to the full path of the supported Steam DS2.exe.
Unicorn is only required for offline emulation. Run the following in PowerShell.

```powershell
python -m pip install --target build/testpackages --only-binary=:all: unicorn==2.1.4
.\scripts\build-msvc.cmd "-DDS2_EXE:FILEPATH=$env:DS2_EXE"
ctest --test-dir build/msvc -C Release --output-on-failure --no-tests=error
python scripts/package.py
python tests/test_installer.py "$env:DS2_EXE"
```

The tests cover truck/bike speed rules, slope matching and modification, duplicate
prevention, a guarded indirect RTTI callback, and repeated real DLL load/unload
cycles in an unsupported host. Check that both CTest cases ran. Cargo tests
use a private memory fixture and CPU emulation. The installer test copies the
EXE into a temporary directory with a loader placeholder. The tests never
launch DS2 or modify saves. The packaging script pins the ASI hash inside
the packaged Setup.ps1 and verifies the contents of both archives.
