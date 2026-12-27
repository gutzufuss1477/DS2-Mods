"""Build both local archives from the tested ASI and check their contents."""
from hashlib import sha256
from pathlib import Path
import re
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[2]
src = root / "source"
out = root / "dist"
out.mkdir(exist_ok=True)
core = "DS2VehicleCore.asi"
cargo = "TruckCargoProtection.ini"
binary = (src / "build" / core).read_bytes()
digest = sha256(binary).hexdigest().upper()
full = {core: binary}
for name in [cargo, "PickupTruckHillAssist.ini", "VehicleSpeedBoost.ini",
             "INSTALL.cmd", "UNINSTALL.cmd", "Setup.ps1"]:
    data = (root / "installer" / name).read_bytes()
    if name.endswith(".ini") and data != (src / "config" / name).read_bytes():
        raise ValueError(f"Installer configuration differs from source in {name}")
    if name == "Setup.ps1":
        data, found = re.subn(rb'(?m)^\$ExpectedCoreHash = "[A-F0-9]{64}"',
                              f'$ExpectedCoreHash = "{digest}"'.encode("ascii"), data)
        if found != 1:
            raise ValueError("Missing unique installer integrity check")
    full[name] = data
full["README.txt"] = (root / "README.txt").read_bytes()


def package(variant, files):
    path = out / f"Vehicle_Enhancements_2.1.0-test1_{variant}.zip"
    with ZipFile(path, "w", compression=ZIP_DEFLATED) as archive:
        for name, data in files.items():
            archive.writestr(name, data)
    with ZipFile(path) as archive:
        assert archive.namelist() == list(files)
        assert all(archive.read(name) == data for name, data in files.items())
    print(sha256(path.read_bytes()).hexdigest(), path.name)


print(digest.lower(), core)
package("Truck_Cargo_Update", {core: binary, cargo: full[cargo]})
package("Installer", full)
