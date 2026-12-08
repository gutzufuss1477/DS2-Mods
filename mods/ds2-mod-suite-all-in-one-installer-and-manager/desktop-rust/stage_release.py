"""Stage the offline Suite from the previous release and verified standalone files."""
import argparse
import hashlib
import json
import shutil
import zipfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True,
                        help="Suite 1.14 input folder, or extracted DS2-Mod-Suite folder")
    parser.add_argument("--container-asi", type=Path)
    parser.add_argument("--updated-payload-root", type=Path,
                        help="Optional rebuilt files at their catalog-relative paths. All hashes must match the catalog.")
    parser.add_argument("--atlas-boots-asi", type=Path,
                        help="Cache-fixed ATLAS Chiral Boots ASI. May be omitted for baselines that already include it.")
    parser.add_argument("--crafting-archive", type=Path)
    parser.add_argument("--pickup-archive", type=Path, help="Pickup Cargo Capacity V4, Nexus file 581")
    parser.add_argument("--remote-archive", type=Path, help="Published Remote Orders Overlay V4, Nexus 59/file 243")
    parser.add_argument("--lost-cargo-archive", type=Path)
    parser.add_argument("--bandwidth-archive", type=Path)
    parser.add_argument("--gloves-archive", type=Path)
    parser.add_argument("--native-build-dir", type=Path,
                        help="Output of the Suite native build. Defaults to the checked 1.14 baseline for guarded modules.")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    archives = {
        "climbing-power-gloves-range": args.gloves_archive,
        "pickup-cargo-capacity": args.pickup_archive,
        "crafting-unlocks": args.crafting_archive,
        "remote-orders-scaled": args.remote_archive,
        "lost-cargo-likes-booster": args.lost_cargo_archive,
        "chiral-bandwidth-costs": args.bandwidth_archive,
    }
    catalog = json.loads(Path(__file__).with_name("catalog.json").read_text("utf-8"))
    for mod in catalog["mods"]:
        archive = archives.get(mod["id"])
        expected = mod.get("source", {}).get("archiveSha256")
        if archive and expected and hashlib.sha256(archive.read_bytes()).hexdigest() != expected.lower():
            raise ValueError(f"Standalone archive hash mismatch: {mod['id']}")
    args.out.mkdir(parents=True, exist_ok=False)
    specs = [(None, catalog["loader"])]
    specs.extend((mod["id"], f) for mod in catalog["mods"] for f in mod["files"])
    for mod, f in specs:
        override = args.updated_payload_root / f["payload"] if args.updated_payload_root else None
        if override and override.is_file():
            raw = override.read_bytes()
        elif mod in {"lost-cargo-likes-booster", "chiral-bandwidth-costs"} and f.get("requireControlFlowGuard"):
            source = (args.native_build_dir / mod / f["target"] if args.native_build_dir
                      else args.baseline / f["payload"])
            raw = source.read_bytes()
        elif archives.get(mod):
            with zipfile.ZipFile(archives[mod]) as archive:
                names = [n for n in archive.namelist() if Path(n).name == f["target"]]
                if len(names) != 1:
                    raise ValueError(f"Missing or ambiguous archive target: {f['target']}")
                raw = archive.read(names[0])
        elif mod == "all-containers-small" and args.container_asi:
            raw = args.container_asi.read_bytes()
        elif mod == "atlas-chiral-boots" and args.atlas_boots_asi:
            raw = args.atlas_boots_asi.read_bytes()
        else:
            raw = (args.baseline / f["payload"]).read_bytes()
        if hashlib.sha256(raw).hexdigest().lower() != f["sha256"].lower():
            raise ValueError(f"Hash mismatch: {f['payload']}")
        dest = args.out / f["payload"]
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(raw)
    licenses = args.baseline / "licenses" / "native"
    for f in (licenses if licenses.is_dir() else args.baseline).iterdir():
        if f.is_file() and f.name.startswith(("LICENSE", "THIRD_PARTY")):
            shutil.copyfile(f, args.out / f.name)
    print(f"Staged {len(specs)} verified payload entries.")


if __name__ == "__main__":
    main()
