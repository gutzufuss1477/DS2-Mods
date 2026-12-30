# DS2 Character Customizer

[English guide](source/README_EN.txt) · [Deutsche Anleitung](source/README_DE.txt) · [Nexus Mods #138](https://www.nexusmods.com/deathstranding2onthebeach/mods/138)

**1.0.0 for DEATH STRANDING 2 ON THE BEACH, Steam PC 1.10.89.0, Windows x64.** The source is tagged separately from the Nexus download. The Nexus link becomes public when the author publishes the page.

Open **Character Editor** at the bottom of the delivery terminal's crafting and management submenu, wherever **Customize Look** is available. Rotate and zoom the in-game preview, change your outfit and save with Enter or with A on Save. The original menu stays available. On first launch and after a version change you start as Sam. Each NPC keeps one personal look. Choose **My Look** to recall it.

| Character | Appearance options |
| --- | --- |
| Masked Porter | Headwear, bag, vest, pouches, backpack frame and cargo mounts |
| Bandit | Hood, collar, respirator or cloth mask, pockets and separate armor pieces |
| Fragile | Top, gloves or bare hands, bracelet, cord and shoulder collar |
| Sam | Return to the game's regular appearance and equipment |

The porter and bandit each have six face and eye pairs. Masks stay in place. The game renders the preview and the mod supplies a separate control panel. The panel uses German with German game text and English otherwise. Mouse, keyboard and XInput controllers are supported.

## Install or remove

1. Close the game. Use an existing x64 ASI loader or install [Ultimate ASI Loader by ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) separately. Disable Sam Equipment Visibility and any overlapping player replacement.
2. Extract `DS2_Character_Customizer_1.0.0.zip` beside `DS2.exe`. Keep `MaskedPorter.asi` and `MaskedPorter.ini` there. The selector belongs in `LocalCacheWinGame/package/masked_porter/package.00.00.core`. Leave the base game's package in the parent folder untouched.
3. Allow the mod to write its local data. Back up `MaskedPorter.characters.ini` to keep your looks. To remove the mod, close the game and remove those two mod files and the mod's own `masked_porter` subfolder. Keep any loader used by other mods.

Appearance changes leave inventory, weight and equipment effects intact. Cargo management can show gear hidden in the field. Sam's voice and animations remain. Special suits, private rooms and cinematics may show Sam. Character switching, the bandit and Fragile are experimental. Some combinations may clip. A delayed change can take effect on the next suit load.

## Build from source

Use Visual Studio 2022 with x64 C++20, MASM, a Windows SDK, CMake 3.21+ and PowerShell. Run the commands from [source](source/). A short build path helps on Windows.

For the ASI alone, the repository contains all source inputs.

```powershell
cmake -S . -B C:\temp\ds2cc-asi -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build C:\temp\ds2cc-asi --config Release --target MaskedPorter
```

For the offline tests and package, copy the mod's 37,640-byte selector from `LocalCacheWinGame/package/masked_porter/package.00.00.core` in the 1.0.0 ZIP or matching installation to `source/config/package.00.00.core`. This local build input is excluded from Git. Its SHA-256 is `e103622145e14335ef8951e8501977d0f31d85ab8c3bb6acfea2b940e3746a93`. The script checks both this file and the installed game executable.

```powershell
.\build.ps1 -Game 'D:\SteamLibrary\steamapps\common\DEATH STRANDING 2 - ON THE BEACH' -BuildDir 'C:\temp\ds2cc-build'
```

Use your own game path. The script builds, runs CTest and writes the archive to `source/dist`. The optional fourth test runs when the Reverse Trike cache contains `streaming_graph.core`. Use `-Trike` to set the cache folder. [Release metadata and hashes](nexus.json) identify the exact ZIP and ASI.

## Verification

The release build passed the editor, loader, Steam and Trike10 offline suites. A second build from the Git index with the same local inputs produced the same ZIP. In-game testing of the release candidate covered controller navigation and saving, backpack removal and recovery, and the chiral container. The final NPC-to-Sam footwear fallback has offline coverage for 48 preview states. A visual check of that transition in the game is still pending.

## Credits

Special thanks to [prophunterrrrr](https://forums.nexusmods.com/profile/194732397-prophunterrrrr/) for the original masked porter idea, the backpack reference and guidance on straps, cargo mounts and face variants. Developed and tested by gutzufuss1477 with coding assistance from OpenAI Codex. Original game characters and equipment belong to their respective owners and are loaded from the player's installation.
