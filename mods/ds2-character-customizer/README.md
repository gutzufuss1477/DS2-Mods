# DS2 Character Customizer

[English guide](source/README_EN.txt) · [Deutsche Anleitung](source/README_DE.txt) · [Nexus Mods #138](https://www.nexusmods.com/deathstranding2onthebeach/mods/138) · [Download 1.1.0](https://www.nexusmods.com/deathstranding2onthebeach/mods/138?tab=files&file_id=683)

**Development build 1.1.1-rc1 · Fragile H3**

Based on the 1.1.0 version linked above. This candidate plays Fragile's private-room shower in full. The fitted model, skin mapping and neck binding use the H3 revision. The game still controls the camera and animation. The mod no longer covers the scene or requests a skip, including with older settings. You can still skip manually when the game allows it.

The additional model and skin inputs stay local. The Nexus archive contains the published 1.1.0 files only. The candidate keeps the four existing characters and the 1.1 profile format. Field animations and arm positions follow the game. Some lighting can still expose a color seam at the neck.

**1.1.0 · Immersion & Equipment Update**

DEATH STRANDING 2 ON THE BEACH · Steam PC 1.10.89.0 · Windows x64

Play as the Masked Porter, Bandit or Fragile. Pick an outfit at a delivery terminal, turn the character in the game's 3D preview and save one look per character. Select Sam to restore the game's usual appearance.

## What's new in 1.1.0

- **Rain hoods.** Choose Auto for the porter or bandit. The hood follows the game's rain signal, with DS2's folding animation and sound. The preview shows the hood raised. The bandit switches back to a collar when it is dry. A helmet turns off Auto. Fabric can briefly shift or clip at the collar.
- **Equipment.** Use **Follow game** to display Sam's equipped exoskeleton on the porter or bandit, or hide it while keeping its effects. Some armor combinations may overlap. The porter's thigh straps can be shown independently of cargo and mounts.
- **Private room.** The selected NPC wears the base outfit in the room. Your field outfit returns when you leave. The porter and bandit keep their chosen faces and masks, including while eating and drinking.
- **Fragile.** Choose short or wet short hair. The short hairstyle now covers the nape in the field and editor. The porter and bandit still use Sam's original shower.

## Upgrading to the development build

Back up the entire previous mod and your settings with the game closed. Replace the ASI, INI and three mod package files together. Keep `MaskedPorter.characters.ini`. The first launch starts as Sam and retains your saved NPC looks. Restore the previous package and settings together if rolling back.

## Using the editor

Open **Character Editor** at the bottom of the delivery terminal's crafting and management submenu, wherever **Customize Look** is available. Rotate and zoom the in-game preview, change your outfit and save with Enter or with A on Save. The original menu stays available. Choose **My Look** to recall a saved outfit. Later launches remember your last saved character.

| Character | Appearance options |
| --- | --- |
| Masked Porter | Headwear, bag, vest, pouches, backpack frame and cargo mounts |
| Bandit | Hood, collar, respirator or cloth mask, pockets and separate armor pieces |
| Fragile | Short or wet short hair, top, gloves or bare hands, bracelet, cord and shoulder collar |
| Sam | Return to the game's regular appearance and equipment |

The porter and bandit each have six face and eye pairs. Masks stay in place. The game renders the preview and the mod supplies a separate control panel. The panel uses German with German game text and English otherwise. Mouse, keyboard and XInput controllers are supported.

## Install or remove

1. Close the game. Use an existing x64 ASI loader or install [Ultimate ASI Loader by ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) separately. Disable Sam Equipment Visibility and any overlapping player replacement.
2. Extract the local `DS2_Character_Customizer_1.1.1-rc1.zip` beside `DS2.exe`. Keep `MaskedPorter.asi` and `MaskedPorter.ini` there. The selector, panels and skin stream listed below belong in `LocalCacheWinGame/package/masked_porter/`. Leave the base game's package in the parent folder untouched.
3. Allow the mod to write its local data. Back up `MaskedPorter.characters.ini` to keep your looks. To remove the mod, close the game and remove those two mod files and the mod's own `masked_porter` subfolder. Keep any loader used by other mods.

Appearance changes leave inventory, weight and equipment effects intact. Cargo management can show gear hidden in the field. Sam's voice and animations remain. Special suits and independently staged scenes can still show Sam. Character switching, the bandit and Fragile are experimental. Some combinations may clip. A delayed change can take effect on the next suit load.

### Private room options

Private room support is experimental. Change these settings in `MaskedPorter.ini` with DS2 closed.

| Setting | Result |
| --- | --- |
| `PrivateRoomSkin=0` | Use Sam in the private room. |
| `FragileSwim=0` | Restore the original DS2 shower. |
| `FragileDiagnostics=1` | Log the scene and frame locally in `MaskedPorter.log`. Off by default. |

The old `FragileQuickShower` key is ignored. The model applies only to Fragile's shower. The regular suit, standing pose and other characters are unchanged.

## Build from source

Use Visual Studio 2022 with x64 C++20, MASM, a Windows SDK, CMake 3.21+ and PowerShell. Run the commands from [source](source/). A short build path helps on Windows.

For the ASI alone, the repository contains all source inputs.

```powershell
cmake -S . -B C:\temp\ds2cc-asi -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build C:\temp\ds2cc-asi --config Release --target MaskedPorter
```

For the offline tests and package, place these files from a matching local H3 candidate under `source/config/`. All three are excluded from Git. The build script validates their hashes and the game executable. The ASI reconstructs the outfit stream from the local installation and fitted panels and verifies the result before use.

| Local input | Bytes | SHA-256 |
| --- | ---: | --- |
| `package.00.00.core` | 56,426 | `1e7ec02d0947c8f917a6332dffb4e70076b458fe40edb1218462e2b9f0545f0b` |
| `fragile-h3.bin` | 7,011,770 | `2a9eeea6d725cecc069770e407e17fcb63078c320ae6effeb5f9f90aa6aabfe7` |
| Skin stream named after its SHA-256 with a `.stream` suffix | 11,206,660 | `c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42` |

```powershell
.\build.ps1 -Game 'D:\SteamLibrary\steamapps\common\DEATH STRANDING 2 - ON THE BEACH' -BuildDir 'C:\temp\ds2cc-build'
```

Use your own game path. The script builds, runs CTest and writes the archive to `source/dist`. The optional fourth test runs when the Reverse Trike cache contains `streaming_graph.core`. Use `-Trike` to set the cache folder. [Release metadata and hashes](nexus.json) identify the 1.1.0 ZIP and ASI.

## Verification

Tests cover the editor, loader, Steam and Trike10 data, scene recognition, upgrading from 1.1 settings, optional logging and rejection of damaged model or skin inputs. The earlier H3 prototype was observed in four completed showers across three takes. The packaged candidate still needs an in-game check. Verify full playback, return to the private room, the field outfit and the original shower with `FragileSwim=0`.

## Credits

Special thanks to [prophunterrrrr](https://forums.nexusmods.com/profile/194732397-prophunterrrrr/) for the original masked porter idea, the backpack reference and guidance on straps, cargo mounts and face variants. Developed and tested by gutzufuss1477 with coding assistance from OpenAI Codex. Original game characters and equipment belong to their respective owners and are loaded from the player's installation.
