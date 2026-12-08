# DS2 Mod Suite 1.18.0-dev.1

Development reference for the 32-component offline Suite. The catalog includes the 13 rebuilt components with verified Control Flow Guard and the original Remote Orders V4 standalone. The other 19 components use their 1.17.1 binary identities. Ten additional diagnostic changes are still at source level for this catalog. [Development validation report](../../../validation/mod-logging/development.md)

1. Close Death Stranding 2. Extract the **entire ZIP into a new folder**.
2. Start `DS2ModManager.exe` from the extracted folder.
3. Check the detected game folder, choose mods/settings, then **Apply changes**.

Version 1.17.0 includes the published Pickup Cargo Capacity V4 (1.1.0, Nexus file 581).
MaxCargoItems=0 follows CapacityUnits, or set an individual package limit of 160–480.
MenuCapacityScaling controls the cargo menu and vehicle list. Rear lights account for
both limits. Unload excess cargo before reducing either limit or removing the mod.

In 1.17.1, All Containers Small, Climbing and Combat Gloves, and Extended BT
Cord Cutting Range create a diagnostic log only when their INI setting DebugLog
is enabled. The default is 0. Select 1 and restart the game to log the next
session. Each mod checks its log file before replacing its contents.

Version 1.16.2 introduced Lost Cargo Likes Booster 1.1.2. It fixes a Windows x64
thread-context alignment error that prevented the previous bundled build from
arming its hooks. Instruction breakpoints now resume independently per thread.
The fix passed isolated Windows runtime and reward-transaction tests; a full
delivery in DS2 with this exact build still needs gameplay verification.

Chiral Bandwidth keeps the game's original costs when set to Native. Enter 0
for free construction or a number for a custom cost, then restart DS2.
Backup restoration still validates mod binaries and the ASI loader against the
built-in catalog. Personal INI values are retained.

Existing installations are detected. Your current INI values, comments and
personal keys are retained. Do not copy the payload folders into the game by hand.
The manager runs with your Windows account's permissions. Installing and restoring
mods requires write access to the game folder and its backup directory. For a
protected library, use **Run as administrator** if your account is authorized.
Keep the EXE and its payload folder together. The old manager does not need to run.

Windows 10/11 x64 and Microsoft Edge WebView2 Runtime are required. WebView2 is
normally present on Windows; if it is missing, install it from Microsoft:
https://developer.microsoft.com/microsoft-edge/webview2/
The manager checks the supported game fingerprint before making changes.

## Included

- 32 components, including All Containers Small, APAS and optional Free Mining.
- 412 editable settings in 25 INIs, with JSON profile import/export.
- English, German, French, Spanish, Italian, Simplified Chinese, Japanese,
  Korean, Brazilian Portuguese and Russian interface.
- Automatic dependencies, mutually exclusive variants and checked file backups.

**Crafting Overhaul 1.10.2** includes the ATLAS boot model selector and the
Lv. 3 Bokka combat skeleton. Both settings are in the central editor. The manager
upgrades the previous stable release and the separate boot selector test while
preserving your settings. The Chiral Boots addon takes priority over the boot model.

**Remote Orders Overlay V4 (4K)** includes the original German/English standalone with adjustable scale. The multilingual 0.2.0 overlay is also selectable. The two variants share game filenames, so the manager installs one at a time. [Standalone V4 on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/59?tab=files&file_id=243)

The bundled ATLAS Chiral Boots update preserves existing cache work files and
checks the contents of each new cache before replacing the previous copy.

If you use a graphics mod with an additional dxgi.dll, winhttp.dll or d3d12.dll,
confirm the listed filenames belong to that graphics mod before applying changes.
Two recognized ASI loaders still require choosing a single loader.

**Free Mining is a beta alternative to Infrastructure One Unit.** Choose one.
Construction settings are shared. The manager sets the mining mode automatically;
the standard mining-cost value is preserved for switching back. Extraction with
zero crystals in inventory has not yet been confirmed in game.

APAS keeps its cost, Unlock All and Early Access settings. Progression-changing
options are off by default. Unlocks and other changes saved by the game can persist.
The new APAS lifecycle build has offline validation; a fresh in-game test of that
exact build is still outstanding.

Climbing and Combat Gloves 1.1.4 share one pickup distance per glove level.
The manager checks APAS and glove files against the hashes of quarantined
Nexus releases before copying them into a backup or restoring from a backup.

## Optional diagnostic files

The manager defaults every exposed `DebugLog` switch to off. It preserves an explicit opt-in when applying changes. Both updated High Density Backpack variants use the `HighDensityBackpack` section of `DS2ModDiagnostics.ini`. An example is included under `examples/` for manual use. To enable backpack logging, copy it beside the installed ASI, set that section's `DebugLog` to `1` and restart the game. The same example has a separate section for the development Crafting and ATLAS builds.

## Update, remove and restore

Use the new manager with your existing game folder, review the detected selection
and apply. Deselected known mod binaries are removed; INIs and unfamiliar files
are retained. Select **Restore backup** to undo the latest operation by this
manager. Backups are in `DS2SuiteBackups` inside the game folder. Existing backups
from the old C# manager remain on disk; they are not imported into this restore UI.
Game saves are not backed up or restored by the manager.

Support: https://www.nexusmods.com/deathstranding2onthebeach/mods/72
Source: https://github.com/gutzufuss1477/DS2-Mods

## Build

The desktop application uses Rust/Tauri and a local embedded interface. Native
mods remain ordinary ASI/DLL/INI files, verified against the compiled catalog.
There are no remote payload downloads or changes to antivirus settings.

From an extracted 1.16.2 release, stage 1.17.0 with `python stage_release.py --baseline <DS2-Mod-Suite> --pickup-archive <V4-zip> --out <fresh-input>`. Every staged payload is checked against its catalog hash.

Use `stage_release.py --help` to stage the 1.14 baseline, Container ASI and
Nexus archives (files 243, 245, 260, 429 and 430). Supply the cache-fixed
Chiral Boots ASI built by the addon's `build-api.ps1` with `--atlas-boots-asi`.
Then run `build.ps1 -PayloadRoot <staged-folder> -OutputRoot <fresh-folder>`.
Lost Cargo and Chiral Bandwidth use the Control Flow Guard builds from the Suite
and the configuration templates from their standalone archives. To stage freshly
compiled ASIs, pass their native build output directory with `--native-build-dir`.
Packaging checks the staged ASIs with LLVM's `llvm-readobj` before writing the release ZIP.
Rust MSVC, Visual Studio C++ Build Tools, Node/npm and Python are required. Cargo
and npm lockfiles are checked in. Release builds use the Windows `asInvoker`
manifest. Installation tests use a temporary copy of the supported game executable.
