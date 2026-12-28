# Reverse Trike · 0.9.0 beta

**DEATH STRANDING 2: ON THE BEACH** · Steam PC 1.10.89.0 · Windows x64

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/136) · [GitHub release](https://github.com/gutzufuss1477/DS2-Mods/releases/tag/reverse-trike-v0.9.0-beta) · [Deutsch](#deutsch)

Park the original Reverse Trike next to your Tri-Cruiser. Pick **Reverse Trike** in the garage to build a second kind of motorcycle. Sam rides with his backpack on, and you can load the racks on either side of the rear wheel.

![The Reverse Trike on the left and the original Tri-Cruiser on the right](media/01-two-bikes.png)

## Installation

1. Make a separate save and close DS2. Disable earlier Trike test modules, including `DS2Trike14.asi` if present.
2. Use one compatible **x64 ASI loader**. If your ASI mods already load, keep your current loader. Otherwise follow the [Ultimate ASI Loader instructions](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for the [x64 release](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases). The loader is separate.
3. Extract **only `ReverseTrike.asi`** next to `DS2.exe`. No DS1 installation, INI file, additional vehicle mod or script runtime is required.
4. Allow about **600 MB** of free space on your Windows profile drive. The first start builds a private cache from your supported DS2 installation and the data in the ASI. Later starts verify the cache.
5. Once you unlock the Tri-Cruiser, open the garage's vehicle fabrication menu and choose **Reverse Trike**. The game charges the usual motorcycle materials. Existing Tri-Cruisers stay as they are.

## Saves and removal

DS2 saves a regular motorcycle. The mod keeps track of which ones are Reverse Trikes in **`%LOCALAPPDATA%\ReverseTrike\ReverseTrike.instances`**. Back up this file alongside the matching saves with the game closed, especially before changing PCs. The mod does not sync it to the cloud or write to your saves or original archives.

To disable the mod, close DS2 and remove `ReverseTrike.asi`. Your trikes should appear as ordinary Tri-Cruisers. Keep the instances file if you might reinstall. You can delete the `Cache-1.10.89.0-09` subfolder to reclaim space. Keep the loader if other mods use it. **Unload valuable cargo and make a separate save first.** Removal with a fully loaded trike still needs testing.

## Beta notes

The model, decals and adapted riding animations come from DEATH STRANDING DIRECTOR'S CUT. DS2 still controls handling, cargo limits and automatic arrangement. Added menu text is currently in German. Some screens may show the stock vehicle name. Rider motion can look stiff and gear can clip in some poses.

Fabrication, both motorcycles in the same world, riding with cargo, garage storage and retrieval, saving and reloading have been tested in game. Other game builds and mods changing the same archives are unsupported. Disable the ASI after game updates until compatibility is confirmed.

If the entry is missing, check the loader and `%LOCALAPPDATA%\ReverseTrike\ReverseTrike.log`. Look for `cache_built` or `cache_verified` followed by `ready 9`. The entry `archives 15` indicates that all four redirected files opened. For bug reports include the game build, loader, other vehicle mods and steps to reproduce. Remove personal information from any log excerpt.

## Gallery

| Side racks and front suspension | Carrying a full backpack |
| --- | --- |
| ![Front view and side cases](media/02-front-and-racks.png) | ![Sam carrying stacked cargo on the trike](media/03-loaded.png) |

![Taking a turn with the Reverse Trike](media/04-riding.png)

## Deutsch

Das Reverse Trike steht als eigenes Motorrad neben dem Tri-Cruiser zur Verfügung. Sam behält seinen Rucksack. Zusätzliche Fracht passt links und rechts ans Heck.

1. Separat speichern, DS2 schließen und alte Trike-Testmodule deaktivieren. Einen vorhandenen x64-ASI-Loader weiterverwenden oder [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) in der x64-Version installieren.
2. Nur **`ReverseTrike.asi`** neben `DS2.exe` kopieren. DS1 und eine INI sind nicht erforderlich. Für den automatisch erstellten Cache rund 600 MB im Windows-Benutzerprofil freihalten.
3. Nach Freischaltung des Tri-Cruisers in der **Garage → Fahrzeuge herstellen → Reverse Trike** wählen. Es gelten die normalen Materialkosten. Fahrphysik, Frachtlimits und automatische Sortierung stammen aus DS2.

Die Mod verändert weder Spielarchive noch Spielstände. Bei geschlossenem Spiel die lokale Zuordnung **`%LOCALAPPDATA%\ReverseTrike\ReverseTrike.instances`** zusammen mit den Spielständen sichern und beim PC-Wechsel mitnehmen. Die Mod synchronisiert diese Datei nicht über die Cloud.

Zum Entfernen wertvolle Fracht abladen, separat speichern, DS2 schließen und nur `ReverseTrike.asi` entfernen. Die Motorräder sollten dann als Tri-Cruiser erscheinen. Der Unterordner `Cache-1.10.89.0-09` kann gelöscht werden. Die Zuordnungsdatei für eine spätere Installation behalten. Der Rückbau mit voller Beladung ist noch nicht abschließend getestet. Animationen können steif wirken und Ausrüstung kann sich überschneiden. Nach Spielupdates die Kompatibilität abwarten.

## Credits

gutzufuss1477 directed development, tested the mod in game and captured the screenshots. OpenAI Codex generated the code, tests, documentation and listing text. Thanks to the porter who asked for the old trike back.

Unofficial fan project. The original game assets remain the property of their respective rights holders. This release grants no permission to redistribute those assets. MinHook is statically linked. See [its license](MinHook-LICENSE.txt).

## Source and verification

[Release hashes and test coverage](VALIDATION.md) · [Mod metadata](nexus.json)

This folder contains the C++ runtime and offline test sources for 0.9.0 beta. The playable download is **[ReverseTrike-0.9.0-beta.zip](https://github.com/gutzufuss1477/DS2-Mods/releases/download/reverse-trike-v0.9.0-beta/ReverseTrike-0.9.0-beta.zip)**. GitHub's automatic source archives do not contain the ASI.

- `src/garage.cpp` and `src/view.h` handle the extra garage entry, vehicle preview and purchase dialogs.
- `src/records.h`, `src/vehicles.inl` and `src/ride.inl` handle bike identity and rider selection.
- `src/cache.inl`, `src/guard.h` and `src/paths.h` check inputs, build the cache and select the private files.
- `src/check.cpp` and `src/test_flow.inl` contain offline checks.

This source snapshot alone cannot rebuild the ASI. The original project uses MSVC x64, CMake 3.21+, a local MinHook source tree (`MH`), and generated inputs in `build/`. These include `resources.rc`, `change0.dat` through `change3.dat`, `identity.h`, `expected.h`, `clips.h` and `ds-offline.h`. The local generation pipeline, game-derived build inputs, game archives and user data are excluded from the source tree. Players only need the published ASI and a loader.
