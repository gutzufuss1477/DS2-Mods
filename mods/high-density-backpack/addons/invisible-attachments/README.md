# Backpack Visibility Add-on

Optional companion ASI for High Density Backpack 1.1.0 and Classic Overlap.
`HideAttachmentsAndCrystalContainer=1` hides installed module models, the two
native charm models and the attached chiral crystal container together. `0`
installs no hook. Restart the game after changing the INI. Config and log paths
are relative to this ASI, including when loaded from a separate loader folder.

Version: **1.0.0**. Available as an optional file on the
[High Density Backpack Nexus page](https://www.nexusmods.com/deathstranding2onthebeach/mods/68?tab=files).
On 2026-12-09 the tester confirmed hidden visuals in backpack customization and
gameplay with Clean 1.1.0. The screenshot shows three installed modules and a
bare backpack. This confirms the tested setup, not every module/charm variant
or Classic Overlap. The release changes only the version label and documentation
from that tested build; hiding logic is unchanged. Offline checks were repeated
against the release binary.

See [German instructions](README_DE.txt), [English instructions](README_EN.txt)
and [technical validation](VALIDATION.md). Install the add-on in addition to one
existing Backpack ASI. It can also target native backpack slots without changing
their limits, but the intended pairing is the existing Backpack mod.

## Build and check

Requires LLVM for Windows, 64-bit Python and Capstone 5.

```powershell
./scripts/build.ps1
./tests/run.ps1
python ./tests/verify_baseline.py 'path/to/DS2.exe'
python ./scripts/package.py
```

The verifier accepts only the exact supported game executable. The generator
in `tools/generate_baseline.py` is for reproducing existing signatures, not
porting to another game version. Packaging requires matching build/validation
hashes. Build products and archives stay outside Git.

This add-on does not alter the published main ASIs, their sources, charm INI,
equipment limits or save data. No third-party runtime DLL is bundled.

## Release history

- **1.0.0 (2026-12-09):** first public optional release. One combined INI option
  hides installed modules, both native charm models and the attached crystal
  container. Includes German/English instructions and a hash manifest.
