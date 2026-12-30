# Extended Garage 1.0.1

![Both trikes, the DS2 bike and the Roadster outside the garage](media/00-extended-garage.jpg)

**DEATH STRANDING 2: ON THE BEACH** · Steam PC 1.10.89.0 · Windows x64

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/136) · [Download the playable ZIP on GitHub](https://github.com/gutzufuss1477/DS2-Mods/releases/download/extended-garage-v1.0.1/ExtendedGarage-1.0.1.zip) · [Deutsch](#deutsch)

## 1.0.1 · Crafting compatibility

If DS2 crashed before the main menu with both mods installed, close DS2 and replace **only `ReverseTrike.asi`**. Keep your existing Crafting & Equipment Overhaul installation, ASI loader, cache and `ReverseTrike.instances`. Each mod still works independently.

Extended Garage builds a shared resource index automatically when it recognizes Crafting's data. Allow about 60 MB of additional space per combination. If the files do not match a supported pair, Extended Garage skips its changes for that session. Check `%LOCALAPPDATA%\ReverseTrike\ReverseTrike.log` for `crafting_merged` with Crafting or `garage_standalone` with Garage alone. If you see `garage_bypassed`, avoid loading a save with extra cargo and copy the log before restarting.

Offline checks passed with Crafting 1.10.2. In-game confirmation is pending.

**Upgrading from Reverse Trike 0.9?** This is the same mod. Replace the existing `ReverseTrike.asi` with the new one. Keep the vehicle records and run only one copy of the ASI.

## Choose a vehicle

All three vehicles have separate fabrication entries. Your Tri-Cruiser and pickup stay available.

| Vehicle | What it carries | Unlock and material cost |
| --- | --- | --- |
| Reverse Trike | Two side racks. Sam keeps his backpack on. | Tri-Cruiser |
| Reverse Trike: Transporter | Two side racks plus a fixed rear carrier with two cargo rows. | Tri-Cruiser |
| Roadster | Open cockpit and six rear rack positions. The primary color covers the body, the second covers the front fenders and rims. | Pickup Off-Roader |

The models and adapted movements come from DEATH STRANDING DIRECTOR'S CUT. DS2 controls driving and suspension. The Roadster does not support pickup equipment. Available rack space depends on parcel sizes and blocked slots.

## Install or update

1. Unload the added vehicles, make a separate save, then close DS2. Back up the vehicle records below if you already use the mod.
2. Keep your working x64 ASI loader. If you need one, follow the [Ultimate ASI Loader instructions](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for the [x64 release](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases). The loader is separate.
3. Copy **only `ReverseTrike.asi`** from the ZIP to the folder containing `DS2.exe`. Replace the previous copy. Disable any older Trike test modules. No DS1 installation or configuration file is required.
4. Leave **1 GB free on your Windows profile drive** for the cache build. The mod creates its own cache on first launch and checks it on later starts. Open the garage and choose vehicle fabrication after unlocking the corresponding DS2 vehicle.
5. New descriptions and fabrication messages follow DS2's written language at startup. German uses German text. All other settings use English. Some native prompts may still show a base vehicle name.

## Saves and removal

Back up **`%LOCALAPPDATA%\ReverseTrike\ReverseTrike.instances`** with the corresponding saves while DS2 is closed. Take this file with you when changing PCs. It is local and does not sync through the mod. The ASI does not edit your saves or replace game archives.

**Empty the added vehicles before removing or downgrading the mod.** Extra cargo may be lost if you skip this step. Make a separate save, close DS2 and remove only `ReverseTrike.asi`. The trikes should appear as Tri-Cruisers and the Roadster as a pickup. Keep the records for a future reinstall. The `Cache-1.10.89.0-10` subfolder can be rebuilt. The old 0.9 cache ends in `-09`.

## Compatibility and support

Use the Steam build above. Disable the mod after a game update until compatibility is confirmed. Other mods redirecting the same game files can conflict. Some equipment can clip, especially during entry and exit. The right-side Roadster exit uses a reversed right-side entry. Camera timing and handling can differ from DS1.

If the entries are missing, check the loader and `%LOCALAPPDATA%\ReverseTrike\ReverseTrike.log` for `ExtendedGarage_1.0.1`, `menu_de` or `menu_en`, and `ready 10`. When reporting an issue, include the game version, loader, related mods, vehicle and steps to reproduce. Remove personal details from log excerpts.

## Deutsch

**Update 1.0.1 für Crafting & Equipment Overhaul**

Die Kombination beider Mods konnte DS2 vor dem Hauptmenü zum Absturz bringen. Bei geschlossenem Spiel nur `ReverseTrike.asi` austauschen. Crafting, Loader, Fahrzeugzuordnung und Cache bleiben erhalten. Beide Mods sind weiterhin einzeln nutzbar.

Extended Garage führt die Verweise beider Mods automatisch zusammen. Dafür werden pro Kombination etwa 60 MB zusätzlicher Platz benötigt. Bei unbekannten Dateipaaren setzt Extended Garage für diesen Start aus. Bei `garage_bypassed` im Mod-Protokoll bitte keinen Spielstand mit zusätzlicher Fracht laden und das Protokoll vor dem Neustart sichern. Die Offline-Tests mit Crafting 1.10.2 sind bestanden. Eine Bestätigung im Spiel steht noch aus.

**Extended Garage** ist das Update für Reverse Trike 0.9. In der Garage bleiben Tri-Cruiser und Pick-up erhalten. Die neuen Fahrzeuge haben eigene Einträge unter **Fahrzeuge herstellen**.

- **Reverse Trike** hat zwei seitliche Gepäckträger. Sam behält seinen Rucksack.
- **Reverse Trike: Transporter** hat zusätzlich einen fest montierten Lastenschweber mit zwei Frachtreihen.
- **Roadster** ist ein offener Sportwagen mit sechs Gepäckträgern am Heck. Die Hauptfarbe gilt für die Karosserie, die Zweitfarbe für die vorderen Kotflügel und Felgen. Pick-up-Komponenten sind gesperrt.

Die Trikes nutzen Freischaltung und Materialkosten des Tri-Cruisers, der Roadster die des Pick-ups. DS2 steuert Fahrverhalten und Federung. Ausrüstung kann bei einzelnen Bewegungen durch das Fahrzeug ragen. Manche Originalmenüs zeigen noch den Namen des Basisfahrzeugs.

1. Vor einem Wechsel die Zusatzfahrzeuge entladen, separat speichern und DS2 schließen.
2. Einen vorhandenen x64-ASI-Loader weiterverwenden oder [Ultimate ASI Loader für x64](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) installieren. Nur **`ReverseTrike.asi`** neben `DS2.exe` kopieren und die alte Version ersetzen. Nur eine Kopie laden. DS1 und eine INI sind nicht erforderlich.
3. Für den automatischen Cache 1 GB im Windows-Benutzerprofil freihalten. Bei deutscher Textsprache erscheinen die Zusatztexte auf Deutsch, sonst auf Englisch. Nach einem Sprachwechsel das Spiel neu starten.
4. Die Datei **`%LOCALAPPDATA%\ReverseTrike\ReverseTrike.instances`** bei geschlossenem Spiel zusammen mit den Spielständen sichern und beim PC-Wechsel mitnehmen. Die Mod ändert weder Originalarchive noch Spielstände.
5. Vor dem Entfernen oder Zurückwechseln die Fahrzeuge vollständig entladen, sonst kann zusätzliche Fracht verloren gehen. Separat speichern, DS2 schließen und nur `ReverseTrike.asi` entfernen. Die Trikes sollten dann als Tri-Cruiser erscheinen, der Roadster als Pick-up. Die Zuordnungsdatei aufbewahren.

Getestet mit Steam PC 1.10.89.0 unter Windows x64. Nach einem Spielupdate die Mod deaktivieren, bis die Kompatibilität bestätigt ist.

## Credits

gutzufuss1477 directed development, tested the vehicles in game and captured the screenshots. OpenAI Codex generated the code, tests, documentation and listing text. Thanks to the porters who asked for the original trike and the Transporter and shared driving feedback.

Unofficial fan project. All original game assets belong to their respective rights holders. This release grants no permission to redistribute those assets. MinHook is statically linked. See [its license](MinHook-LICENSE.txt).

## Gallery

The original Reverse Trike in action, from the 0.9 release.

![Reverse Trike next to the stock Tri-Cruiser](media/01-two-bikes.png)
![Front view and cargo racks](media/02-front-and-racks.png)
![Carrying cargo](media/03-loaded.png)
![Riding the Reverse Trike](media/04-riding.png)

## Source and verification

[Changelog](CHANGELOG.md) · [Release checks and digests](VALIDATION.md) · [Nexus metadata](nexus.json) · [Previous 0.9 beta](https://github.com/gutzufuss1477/DS2-Mods/releases/tag/reverse-trike-v0.9.0-beta)

Use the release ZIP to play. GitHub's automatic source archives contain the C++ runtime and offline test sources. They cannot build a playable ASI on their own. The private MSVC x64 build uses CMake, MinHook and generated inputs, including cache deltas, resource definitions, animation data and test fixtures. These inputs, game archives and player data are excluded from the source snapshot.
