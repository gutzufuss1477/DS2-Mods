# High Density Backpack

Equip up to 30 backpack modules and eight charms. Main version packs models neatly and hides excess visuals; optional Classic Overlap keeps the crowded look. Install one main variant only. The optional Backpack Visibility Add-on hides installed modules, physical charms and the attached chiral crystal container together.

[Current downloads and installation instructions on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/68)

## Current published files

| File / variant | Nexus file version | Nexus file ID |
|---|---|---|
| High Density Backpack 1.1.0 | 1.1.0 | 318 |
| High Density Backpack 1.1.0 - Classic Overlap | 1.1.0 | 325 |
| Backpack Visibility Add-on 1.0.0 (optional) | 1.0.0 | [617](https://www.nexusmods.com/deathstranding2onthebeach/mods/68?tab=files&file_id=617) |

File versions above are the actual download versions; the Nexus page version can differ.
Only current published files are listed. Archived releases, comparisons and explicitly labelled tests are excluded.

## Source and build

Main-mod source comes from the published-release workspace; its ASIs remain at 1.1.0. No new main-mod runtime test was performed for that source import.

The [Backpack Visibility Add-on](addons/invisible-attachments/) is a separate 1.0.0 release with its own source, build scripts and validation. Hiding was confirmed by the tester in backpack customization and gameplay alongside Clean 1.1.0 on 2026-12-09. Classic Overlap compatibility was checked offline.

## Optional visibility add-on

With the game closed, copy `DS2_BackpackVisibility.asi` and `DS2_BackpackVisibility.ini` beside `DS2.exe` in the active ASI-loader folder. Keep one main Backpack variant installed. Load only one copy of the add-on.

```ini
[BackpackVisibility]
HideAttachmentsAndCrystalContainer=1
```

`1` hides installed module models, both native charm models and the attached crystal container together; `0` disables the add-on. Restart after changing the INI. Equipment, effects and crystal inventory are retained. The backpack itself, cargo, protective cover and uninstalled placement preview remain visible.

To remove only this visual add-on, close the game and remove its ASI; no equipment removal is required. Removing the main mod still requires unequipping extra charms and restoring a vanilla-compatible module layout first. See the included [English](addons/invisible-attachments/README_EN.txt) or [German](addons/invisible-attachments/README_DE.txt) instructions.

## Release metadata

See `nexus.json` for the immutable file IDs and SHA-256 values.
Build outputs, original game data, private diagnostics and credentials are kept out of Git.
Third-party licenses remain with their respective source directories.
