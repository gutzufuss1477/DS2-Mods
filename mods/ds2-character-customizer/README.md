# DS2 Character Customizer

[English guide](source/README_EN.txt) · [Deutsche Anleitung](source/README_DE.txt) · [Nexus Mods #138](https://www.nexusmods.com/deathstranding2onthebeach/mods/138) · [Download 1.1.0](https://www.nexusmods.com/deathstranding2onthebeach/mods/138?tab=files&file_id=683)

**1.1.0 · Immersion & Equipment Update**

DEATH STRANDING 2 ON THE BEACH · Steam PC 1.10.89.0 · Windows x64

Play as the Masked Porter, Bandit or Fragile. Pick an outfit at a delivery terminal, turn the character in the game's 3D preview and save one look per character. Select Sam to restore the game's usual appearance.

## What's new in 1.1.0

- **Rain hoods.** Choose Auto for the porter or bandit. The hood follows the game's rain signal, with DS2's folding animation and sound. The preview shows the hood raised. The bandit switches back to a collar when it is dry. A helmet turns off Auto. Fabric can briefly shift or clip at the collar.
- **Equipment.** Use **Follow game** to display Sam's equipped exoskeleton on the porter or bandit, or hide it while keeping its effects. Some armor combinations may overlap. The porter's thigh straps can be shown independently of cargo and mounts.
- **Private room.** The selected NPC wears the base outfit in the room. Your field outfit returns when you leave. The porter and bandit keep their chosen faces and masks, including while eating and drinking.
- **Fragile.** Choose short or wet short hair. The short hairstyle now covers the nape in the field and editor. Her shower fades to black after the hand close-up, or after the faucets on other takes. DS2 then skips the shot when possible. Otherwise the scene plays behind the fade. The porter and bandit still use Sam's original shower.

## Upgrading from 1.0

Back up `MaskedPorter.characters.ini` and any custom INI settings. Close DS2 and replace all three mod files, including the selector in the `masked_porter` folder. Keep the character profile. The first launch after an update starts as Sam. Your saved NPC looks are retained. Restore the backup if you roll back to 1.0.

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
2. Extract `DS2_Character_Customizer_1.1.0.zip` beside `DS2.exe`. Keep `MaskedPorter.asi` and `MaskedPorter.ini` there. The selector belongs in `LocalCacheWinGame/package/masked_porter/package.00.00.core`. Leave the base game's package in the parent folder untouched.
3. Allow the mod to write its local data. Back up `MaskedPorter.characters.ini` to keep your looks. To remove the mod, close the game and remove those two mod files and the mod's own `masked_porter` subfolder. Keep any loader used by other mods.

Appearance changes leave inventory, weight and equipment effects intact. Cargo management can show gear hidden in the field. Sam's voice and animations remain. Special suits and independently staged scenes can still show Sam. Character switching, the bandit and Fragile are experimental. Some combinations may clip. A delayed change can take effect on the next suit load.

### Private room options

Use borderless or windowed mode for the overlay. Private room support is experimental. Change these settings in `MaskedPorter.ini` with DS2 closed.

| Setting | Result |
| --- | --- |
| `PrivateRoomSkin=0` | Use Sam in the private room. |
| `FragileSwim=0` | Restore the original DS2 shower. |
| `FragileQuickShower=0` | Keep the fade but play the full audio and scene behind it. |

## Build from source

Use Visual Studio 2022 with x64 C++20, MASM, a Windows SDK, CMake 3.21+ and PowerShell. Run the commands from [source](source/). A short build path helps on Windows.

For the ASI alone, the repository contains all source inputs.

```powershell
cmake -S . -B C:\temp\ds2cc-asi -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build C:\temp\ds2cc-asi --config Release --target MaskedPorter
```

For the offline tests and package, copy the mod's 44,814-byte selector from `LocalCacheWinGame/package/masked_porter/package.00.00.core` in the 1.1.0 ZIP or matching installation to `source/config/package.00.00.core`. This local build input is excluded from Git. Its SHA-256 is `9223c826de60283c918929810a3696d1c0954881b9ec44484bf9dec38955da6a`. The script checks both this file and the installed game executable.

```powershell
.\build.ps1 -Game 'D:\SteamLibrary\steamapps\common\DEATH STRANDING 2 - ON THE BEACH' -BuildDir 'C:\temp\ds2cc-build'
```

Use your own game path. The script builds, runs CTest and writes the archive to `source/dist`. The optional fourth test runs when the Reverse Trike cache contains `streaming_graph.core`. Use `-Trike` to set the cache folder. [Release metadata and hashes](nexus.json) identify the 1.1.0 ZIP and ASI.

## Verification

The release checks cover the editor, loader, Steam and Trike10 data, profile migration, room transitions and the seven known shower takes. The in-game shower test covered two runs of the hand close-up variant. The fade hides visible seams in the underlying shower model. The other six takes were checked offline only.

## Credits

Special thanks to [prophunterrrrr](https://forums.nexusmods.com/profile/194732397-prophunterrrrr/) for the original masked porter idea, the backpack reference and guidance on straps, cargo mounts and face variants. Developed and tested by gutzufuss1477 with coding assistance from OpenAI Codex. Original game characters and equipment belong to their respective owners and are loaded from the player's installation.
