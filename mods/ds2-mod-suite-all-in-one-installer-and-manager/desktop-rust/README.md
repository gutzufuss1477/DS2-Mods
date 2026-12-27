# DS2 Mod Suite 1.19.2

Schließe DS2 und entpacke das gesamte ZIP in einen neuen Ordner. Öffne DS2ModManager.exe neben dem Ordner payload. Prüfe den Spielpfad, wähle Mods und Einstellungen aus und klicke auf „Änderungen anwenden“. Die Suite enthält 34 Komponenten. Alle Moddateien liegen lokal im Paket.

## Neu in 1.19.2

- Remote Orders Overlay V4 (4K) 4.0.1 wurde für die Suite aus den mehrsprachigen Quellen neu entwickelt. Auto passt die Anzeige an die Höhe des Spielfensters an. Möglich sind auch 1080p, 1440p, 2160p, 4K und ein eigener Faktor von 0,75 bis 2,50. Bei kleinen Fenstern wird die Größe begrenzt, damit alle Zeilen sichtbar bleiben.
- Pickup Cargo Capacity 1.1.1 bricht die Initialisierung bei ungültigen oder zu langen Dateipfaden ab. Dadurch vermeidet die Mod falsche Ziele für Konfiguration und Diagnose.
- Die Suite erkennt beide Vorgängerversionen. Persönliche Einstellungen bleiben beim Aktualisieren erhalten. Dateiprotokolle sind standardmäßig deaktiviert.

## Changes in 1.19.2

The new Remote Orders V4 Suite build adds automatic and manual scaling to the multilingual overlay. Pickup now rejects invalid or truncated paths for configuration and optional diagnostic files.

## Changes in 1.19.1

The manager updates cookie to 0.18.3, form_urlencoded to 1.2.3, serde_json to 1.0.157 and url to 2.5.9. The bundle contains the same 34 mod components and default INIs as 1.19.0.

## Changes in 1.19.0

- Catapult Pod Range 1.2.0 adds steering and flight preview. The default range is 600 m. Use 351–1500 m for Sam or 350 to disable. Cargo without Sam uses at most 600 m. Restart DS2 after changes.
- Backpack Visibility 1.0.0 hides attachments, charms and the crystal container while preserving effects. Selecting it adds High Density Backpack Clean unless Classic is already selected.
- Both new components are Suite builds with optional file diagnostics. The manager recognizes their standalone release binaries and preserves supported settings.
- Additional DLLs beside DS2.exe have a separate review step. Installation and recovery stop when DS2 is running.
- The bundle includes APAS 4.1.0-preview.3 and All Containers Small 1.0.1 with the visual-access fix from the local 1.18.6 build.

## Installation

1. Close Death Stranding 2. Extract the **entire ZIP into a new folder**.
2. Start `DS2ModManager.exe` from the extracted folder.
3. Check the detected game folder, choose mods/settings, then **Apply changes**.

This Suite includes Pickup Cargo Capacity 1.1.1 with the V4 settings from 1.1.0.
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
The fix passed isolated Windows runtime and reward-transaction tests. A full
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
normally present on Windows. If it is missing, install it from Microsoft:
https://developer.microsoft.com/microsoft-edge/webview2/
The manager checks the supported game fingerprint before making changes.

## Included

- 34 selectable components, including Catapult Pod Range and Backpack Visibility.
- 417 editable settings in 27 INIs, with JSON profile import/export.
- English, German, French, Spanish, Italian, Simplified Chinese, Japanese,
  Korean, Brazilian Portuguese and Russian interface.
- Automatic dependencies, mutually exclusive variants and checked file backups.

**Crafting Overhaul 1.10.2** includes the ATLAS boot model selector and the
Lv. 3 Bokka combat skeleton. Both settings are in the central editor. The manager
upgrades the previous stable release and the separate boot selector test while
preserving your settings. The Chiral Boots addon takes priority over the boot model.

**Remote Orders Overlay V4 (4K)** is a new Suite implementation based on the multilingual 0.2.0 sources. It supports 18 languages, automatic scaling with the client height and manual presets. The original 0.2.0 overlay remains selectable. Both variants use the same game filenames, so the manager installs one at a time.

The bundled ATLAS Chiral Boots update preserves existing cache work files and
checks the contents of each new cache before replacing the previous copy.

If the manager finds an unfamiliar dxgi.dll, winhttp.dll or d3d12.dll beside DS2.exe, check the file’s Properties → Details and Digital Signatures. Only confirm when you know its origin and have verified that it is not an ASI loader. If unsure, leave the box unchecked. The manager keeps these files. Use a single ASI loader.

**Free Mining is a beta alternative to Infrastructure One Unit.** Choose one.
Construction settings are shared. The manager sets the mining mode automatically.
The standard mining-cost value is preserved for switching back. Extraction with
zero crystals in inventory has not yet been confirmed in game.

APAS keeps its cost, Unlock All and Early Access settings. Progression-changing
options are off by default. Unlocks and other changes saved by the game can persist.
The new APAS lifecycle build has offline validation. A fresh in-game test of that
exact build is still outstanding.

Climbing and Combat Gloves 1.1.4 share one pickup distance per glove level.
The manager checks APAS and glove files against the hashes of quarantined
Nexus releases before copying them into a backup or restoring from a backup.

## Optional diagnostic files

The manager defaults every exposed `DebugLog` switch to off. It preserves an explicit opt-in when applying changes. Both updated High Density Backpack variants use the `HighDensityBackpack` section of `DS2ModDiagnostics.ini`. An example is included under `examples/` for manual use. To enable backpack logging, copy it beside the installed ASI, set that section's `DebugLog` to `1` and restart the game. The same example has a separate section for Crafting and ATLAS. Catapult Pod Range and Backpack Visibility use the CatapultPodRange and BackpackVisibility sections of that same file. Without an explicit opt-in their diagnostic files stay off.

## Update, remove and restore

Use the new manager with your existing game folder, review the detected selection
and apply. Deselected known mod binaries are removed. INIs and unfamiliar files
are retained. Select **Restore backup** to undo the latest operation by this
manager. Backups are in `DS2SuiteBackups` inside the game folder. Existing backups
from the old C# manager remain on disk. They are not imported into this restore UI.
Game saves are not backed up or restored by the manager.

[Nexus support](https://www.nexusmods.com/deathstranding2onthebeach/mods/72?tab=posts) | [Source](https://github.com/gutzufuss1477/DS2-Mods)

## Verification and source

The manager checks the supported game build and the bundled file hashes.
[Release checks](publication/release-1.19.2.json) cover the ZIP and isolated installation, migration and restoration.
A complete gameplay test is still pending. The [VirusTotal report](https://www.virustotal.com/gui/file/73ec7ee52b8804eba0e9ff12adb723e85642858ea075ef922bd8b90c65cf745c/detection)
recorded five detections for this ZIP on 26 December 2026 UTC. The cause is unresolved.
Keep your security software enabled.

## Build the desktop manager

Use Windows x64, Visual Studio 2022 C++ Build Tools with the Windows SDK,
Rust with the MSVC toolchain, Node.js with npm and Python 3.11 or newer.
The repository contains the program, catalog, UI, settings schema and language files.
The build also needs the original [1.19.2 download](https://www.nexusmods.com/deathstranding2onthebeach/mods/72?tab=files&file_id=668)
for the loader, native notices, component files and INIs. Check the ZIP against
the [published SHA-256](publication/release-1.19.2.json) and extract it into a new folder.
Leave all files together. The example uses an extracted copy at `C:\DS2Build\DS2-Mod-Suite`.

From this directory in PowerShell, use a fresh output folder outside the input directory.

```powershell
.\build.ps1 -PayloadRoot 'C:\DS2Build\DS2-Mod-Suite' -OutputRoot 'C:\DS2Build\out-1192'
```

The script stages the files, runs package and Rust tests, generates the catalog,
builds the Tauri executable and writes a local archive under `packages`.
The five integration tests need separate local fixtures and are skipped by default.
The command leaves the game folder alone. Build dependencies may require internet access.
The packaged manager works offline.

See [Suite native sources](../suite-native/) for the two components rebuilt in 1.19.2.
The other 32 components are carried forward from 1.19.1. Some older native inputs
have incomplete build provenance. The hashes identify the released files.
Compiler versions, timestamps and these updated instructions can change a local ZIP.
