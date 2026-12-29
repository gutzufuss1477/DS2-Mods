"""Create the manual main download from the Release ASI and the three module INIs."""
from hashlib import sha256
from pathlib import Path
from subprocess import check_output
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

root = Path(__file__).resolve().parents[2]
src = root / "source"
out = root / "dist"
out.mkdir(exist_ok=True)
core = src / "build/DS2VehicleCore.asi"
version = check_output([
    "powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
    "$v = (Get-Item -LiteralPath './DS2VehicleCore.asi').VersionInfo; "
    "if ($v.IsPreRelease -or $v.ProductVersion -notmatch '^\\d+\\.\\d+\\.\\d+$') { exit 1 }; "
    "$v.ProductVersion"
], cwd=core.parent, text=True).strip()
inputs = [core, src / "config/PickupTruckHillAssist.ini", src / "config/VehicleSpeedBoost.ini",
          src / "config/TruckCargoProtection.ini"]
files = {f.name: f.read_bytes() for f in inputs}

path = out / f"Vehicle_Enhancements_{version}.zip"
# Stable timestamps make repeated packaging of identical files reproducible.
with ZipFile(path, "w") as archive:
    for name, data in files.items():
        info = ZipInfo(name, (2026, 12, 29, 0, 0, 0))
        archive.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
with ZipFile(path) as archive:
    if archive.namelist() != list(files) or any(archive.read(n) != b for n, b in files.items()):
        raise ValueError("Unexpected main archive contents")

sums = "".join(f"{sha256(f.read_bytes()).hexdigest()}  {f.relative_to(root).as_posix()}\n"
               for f in [path, *inputs])
(root / "SHA256SUMS.txt").write_text(sums, encoding="ascii")
print(sums, end="")
