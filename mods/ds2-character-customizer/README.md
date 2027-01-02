# DS2 Character Customizer

[Download 1.2.1 on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/138?tab=files&file_id=690) · [Changelog](CHANGELOG.md) · [English guide](source/README_EN.txt) · [Deutsche Anleitung](source/README_DE.txt)

**1.2.1 · DEATH STRANDING 2 ON THE BEACH · Steam PC 1.10.89.0 · Windows x64**

Choose Sam, a Masked Porter, a Bandit, Fragile or a Soldier from Neil's unit at a delivery terminal. Adjust the outfit in a live 3D preview and save a personal look for each NPC. Choose Sam and save to return to the original appearance.

## What's new since 1.1.0

- The experimental Soldier has an original uniform and twelve alternatives. Pick a uniform first, then adjust individual parts.
- The Porter can wear a raincoat with a matching right bag. Use the original jacket for the left bag. Select Inner only for more space around the left hand. The Bandit's harness and pouches stay together in normal mode.
- Under **Details → Private room → Accessories**, Porter and Bandit can keep selected gear. The Porter's utility vest and front pouch follow your choice. Both double pouches and both left hip pouches stay outside to keep the seated pose clear. Your saved equipment returns in the field.
- The camera supports smooth zoom, pan and tilt. Switching back to Sam restores his boots in the preview. The editor handles delayed previews and pauses input on Alt+Tab.
- Fragile's full shower scene uses the updated model. The original DS2 scanner remains the default.

## Installation and upgrades

1. Close DS2. Back up the existing mod folder, `MaskedPorter.asi`, `MaskedPorter.ini` and `MaskedPorter.characters.ini` together. Keep your existing x64 ASI loader or install [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) separately. Disable Sam Equipment Visibility and avoid other player model replacements.
2. Extract the complete Nexus ZIP beside `DS2.exe`, preserving the folders. The ASI and INI go next to the executable. Place `package.00.00.core`, `fragile-h3.bin` and the `.stream` file under `LocalCacheWinGame/package/masked_porter/`. Leave the original package in the parent folder untouched. The mod needs write access to prepare local data.
3. The first launch after upgrading selects Sam. Later launches remember the character you saved in this version. Select your NPC and use **My Look** to recall the saved outfit. If you downgrade, restore the matching profile with your old mod files.

To uninstall, close DS2 and remove the ASI, INI and only the mod's own `masked_porter` folder. Keep the character profile to retain your looks. Leave the loader in place if other mods use it.

## Using the editor

At a delivery terminal, open the crafting and management submenu and choose **Character Editor** where **Customize Look** is available. The original menu remains available. German game text selects the German panel, all other settings use English.

| Action | Mouse and keyboard | Xbox or Steam Input in gamepad mode |
| --- | --- | --- |
| Pan | Right-drag | Left stick |
| Rotate and tilt | Left-drag | Right stick |
| Zoom | Wheel | LT / RT |
| Reset camera | Middle-click | Click right stick |
| Recall My Look | M | Y |
| Save | Enter | Menu or A on Save |
| Cancel | Esc | B |

## Compatibility and limits

The editor changes appearance. Inventory, weight and protection stay intact. Character switching, private rooms and several NPC features are experimental. Sam's voice and animations remain. Special scenes or suits can show Sam. Shoulder bags can intersect the exoskeleton or holster and some poses can cause clipping. Fragile's neck can show a color difference in some lighting. Borderless mode is recommended.

Edit `MaskedPorter.ini` with DS2 closed. Keep `PorterScanner=0` for the original scanner. Set `PrivateRoomSkin=0` to use Sam in the private room or `FragileSwim=0` to restore the original shower.

## Build from source

Use Visual Studio 2022 with x64 C++20, MASM, a Windows SDK, CMake 3.21+ and PowerShell. Run the commands from [source](source/). A short build path helps on Windows.

For the ASI alone, the repository contains all source inputs.

```powershell
cmake -S . -B C:\temp\ds2cc-asi -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build C:\temp\ds2cc-asi --config Release --target MaskedPorter
```

For the offline tests and package, place these files from `LocalCacheWinGame/package/masked_porter/` in the 1.2.1 Nexus ZIP under `source/config/`. All three are excluded from Git. The build script validates their hashes and the game executable. The ASI reconstructs the outfit stream from the local installation and fitted panels and verifies the result before use.

| Local input | Bytes | SHA-256 |
| --- | ---: | --- |
| `package.00.00.core` | 58,598 | `87a28fc79846ae3b41c1cafd5c6ed390427cf6745e601f419bc59f304f8559bc` |
| `fragile-h3.bin` | 7,011,770 | `2a9eeea6d725cecc069770e407e17fcb63078c320ae6effeb5f9f90aa6aabfe7` |
| Skin stream named after its SHA-256 with a `.stream` suffix | 11,206,660 | `c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42` |

```powershell
.\build.ps1 -Game 'D:\SteamLibrary\steamapps\common\DEATH STRANDING 2 - ON THE BEACH' -BuildDir 'C:\temp\ds2cc-build'
```

Use your own game path. The script builds, runs CTest and writes the archive to `source/dist`. The optional fifth test runs when the Reverse Trike cache contains `streaming_graph.core`. Use `-Trike` to set the cache folder. [Release metadata and hashes](nexus.json) identify the 1.2.1 ZIP and ASI.

## Verification

The released ZIP was reproduced byte for byte from the published source and the three matching inputs. All five test groups passed, covering equipment, the editor, the loader, Steam and Trike10. Checks include upgrades from 1.1.0, 192 combinations of room and field gear, 64 cases for Sam's boots and 512 left-stick samples.

The 1.2.1 in-game check confirmed the Porter's seated pose with the vest, the return of the selected pouches in the field, reloading and character switching. Other outfits and poses can still clip. For a report, include the game version, character, equipment and steps to reproduce it. Keep a local copy of `MaskedPorter.log` before restarting.

## Credits

Special thanks to [prophunterrrrr](https://forums.nexusmods.com/profile/194732397-prophunterrrrr/) for the original masked porter idea, the backpack reference and guidance on straps, cargo mounts and face variants. Developed and tested by gutzufuss1477 with coding assistance from OpenAI Codex. Original game characters and equipment belong to their respective owners and are loaded from the player's installation.
