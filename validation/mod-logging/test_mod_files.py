"""Check optional files from local standalone builds in a disposable non-game host."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
from check_release import HOST

ROOT = Path(__file__).resolve().parents[2] / "mods"
BACKPACK = "high-density-backpack/source/dist/DS2_HighDensityBackpackModules_v1.1.0"
CASES = [
    ("cargo-capacity-expansion-for-pickup/source/build/PickupCargoCapacity.asi",
     "PickupCargoCapacity.ini", "PickupCargoCapacity", "PickupCargoCapacity_STATUS.txt", b"DISABLED"),
    ("sam-s-stats-boost/source/reference/SamStatsBooster.asi",
     "SamStatsBooster.ini", "SamStatsBooster", "SamStatsBooster.log", b"DISABLED_BY_INI"),
    (BACKPACK + ".asi", "DS2ModDiagnostics.ini", "HighDensityBackpack", "DS2_HighDensityBackpackModules.log", b"v1.1.0"),
    (BACKPACK + "_Classic_Overlap.asi", "DS2ModDiagnostics.ini", "HighDensityBackpack",
     "DS2_HighDensityBackpackModules.log", b"Classic Overlap"),
    ("sam-overhaul-cargo-movement-autodrive-and-truck-weapons/source/build/public/DS2_Sam_Overhaul_v1.1.0.asi",
     "ds2_sam_overhaul.ini", "Diagnostics", "ds2_sam_overhaul.log", b"BASELINE_REJECTED"),
]


def main():
    compiler = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    with tempfile.TemporaryDirectory(prefix="ds2-mod-log-") as temp:
        root = Path(temp)
        source = root / "Host.cs"
        source.write_text(HOST, encoding="ascii")
        host = root / "ModDiagnosticsTest.exe"
        subprocess.run([compiler, "/nologo", "/platform:x64", "/out:" + str(host), source], check=True)
        for index, (build, config, section, name, expected) in enumerate(CASES):
            artifact = ROOT / build
            for case in ("off", "existing", "on", "hardlink"):
                folder = root / str(index) / case
                folder.mkdir(parents=True)
                plugin = folder / artifact.name
                shutil.copyfile(artifact, plugin)
                # Some mods locate the INI relative to the host, others relative to the ASI.
                probe = folder / host.name
                shutil.copyfile(host, probe)
                value = int(case in ("on", "hardlink"))
                (folder / config).write_text(f"[{section}]\nEnabled=0\nDebugLog={value}\n", encoding="ascii")
                log = folder / name
                sentinel = b"preserve this file"
                target = folder / "original.txt"
                if case == "existing":
                    log.write_bytes(sentinel)
                if case == "hardlink":
                    target.write_bytes(sentinel)
                    os.link(target, log)
                subprocess.run([probe, plugin, "2000"], cwd=folder, check=True, timeout=10)
                if case == "off":
                    passed = not log.exists()
                elif case == "on":
                    passed = log.exists() and expected in log.read_bytes()
                else:
                    passed = log.read_bytes() == sentinel and (not target.exists() or target.read_bytes() == sentinel)
                if not passed:
                    raise RuntimeError(f"{artifact.name}: {case} failed")
            print(f"{artifact.name}: 4 checks passed", flush=True)


if __name__ == "__main__":
    main()
