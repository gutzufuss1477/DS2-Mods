# Building DS2 Vehicle Physics Core 1.2.0

Vehicle Enhancements 2.1.0 targets Steam PC 1.10.89.0. Run the commands below
from `source` with Visual Studio 2022 Build Tools for x64, the Windows SDK,
CMake 3.21 or newer, Windows PowerShell and 64-bit Python. Set `$env:DS2_EXE`
to the full path to the supported Steam executable.

```powershell
python -m pip install --target build/testpackages --only-binary=:all: unicorn==2.1.4
.\scripts\build-msvc.cmd "-DDS2_EXE:FILEPATH=$env:DS2_EXE" "-DBUILD_TESTING=ON"
ctest --test-dir build/msvc -C Release --output-on-failure --no-tests=error
python scripts/package.py
python tests/test_package.py
```

Check that both `vehicle_physics` and `truck_cargo` ran and passed before
packaging. The tests read DS2.exe offline and use private fixtures. They
never launch DS2 or change saves. Unicorn is only used for offline emulation.

The output is `build/DS2VehicleCore.asi`. It uses the static CRT, stack
cookies, Control Flow Guard, ASLR/NX and version resources. A different
compiler or linker can change the binary hash.

Packaging reads the ASI product version, rejects prerelease builds and
creates `../dist/Vehicle_Enhancements_2.1.0.zip` and `../SHA256SUMS.txt`.
The package test loads the extracted ASI in a temporary directory and uses
the compiled configuration reader to check all eight module selections
and custom settings. The old installer and its test are historical only.
