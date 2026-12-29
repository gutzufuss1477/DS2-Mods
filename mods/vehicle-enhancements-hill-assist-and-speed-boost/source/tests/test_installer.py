"""Regression check for the archived test1 installer, separate from the manual release."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

root = Path(__file__).resolve().parents[2]
core = "DS2VehicleCore.asi"
speed, hill, cargo = "VehicleSpeedBoost.ini", "PickupTruckHillAssist.ini", "TruckCargoProtection.ini"
variants = {"Speed": {speed}, "Hill": {hill}, "Both": {speed, hill}, "Cargo": {cargo},
            "SpeedCargo": {speed, cargo}, "HillCargo": {hill, cargo}, "All": {speed, hill, cargo}}
exe = Path(sys.argv[1])
expected = "bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b"
assert hashlib.sha256(exe.read_bytes()).hexdigest() == expected

with TemporaryDirectory(prefix="ds2-vehicle-test-") as folder:
    setup = Path(folder) / "installer"
    game = Path(folder) / "fixture"
    game.mkdir()
    with ZipFile(root / "dist/Vehicle_Enhancements_2.1.0-test1_Installer.zip") as archive:
        original = archive.read(core)
        assert hashlib.sha256(original).hexdigest() == "0f926ef6c508573a07e404661520739bfe12c3d5e87c694b813c612ca3d76fcb"
        archive.extractall(setup)
    shutil.copyfile(exe, game / "DS2.exe")
    # Loader placeholder keeps the real download branch out of the test.
    (game / "winmm.dll").write_bytes(b"offline fixture")

    def run(action, selection):
        assert (game / "winmm.dll").read_bytes() == b"offline fixture"
        cmd = ["powershell.exe", "-NoProfile", "-NonInteractive", "-File", str(setup / "Setup.ps1"),
               "-Action", action, "-Selection", selection, "-GamePath", str(game)]
        # Start Windows PowerShell with its own module path even from pwsh 7.
        env = {k: v for k, v in os.environ.items() if k.upper() != "PSMODULEPATH"}
        result = subprocess.run(cmd, env=env, capture_output=True, timeout=30)
        assert result.returncode == 0, (result.stdout, result.stderr)

    for key, files in variants.items():
        run("Install", key)
        assert (game / core).read_bytes() == original
        assert {p.name for p in game.glob("*.ini")} == files
        run("Uninstall", key)
        assert not (game / core).exists() and not list(game.glob("*.ini"))

    (game / core).write_bytes(b"old core")
    settings = {speed: b"[VehicleSpeedBoost]\r\nTruckNormalSpeedPercent=173\r\n",
                hill: b"[HillAssist]\r\nGripPercent=380\r\n"}
    for name, data in settings.items():
        (game / name).write_bytes(data)
    run("Install", "Cargo")
    assert all((game / name).read_bytes() == data for name, data in settings.items())
    assert (game / cargo).read_bytes() == (setup / cargo).read_bytes()
    assert any(p.read_bytes() == b"old core" for p in (game / "DS2VehicleMods_Backup").glob("*.asi"))
    (game / cargo).write_bytes(b"[TruckCargoProtection]\r\nEnabled=0\r\n")
    run("Install", "All")
    assert b"Enabled=0" in (game / cargo).read_bytes()
    run("Uninstall", "Both")
    assert (game / core).exists() and (game / cargo).exists()
    run("Uninstall", "Cargo")
    assert not (game / core).exists()
    assert hashlib.sha256((game / "DS2.exe").read_bytes()).hexdigest() == expected
print("PASS: seven install/uninstall combinations, legacy backup, settings, partial removal")
