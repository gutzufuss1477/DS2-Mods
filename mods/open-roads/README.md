# Open Roads — Level 2 Roads Without Roofs

**DEATH STRANDING 2: ON THE BEACH · Steam PC 1.10.89.0 · v1.0.0 · gutzufuss1477**

Keep the open view of a level 1 road after upgrading it to level 2. Open Roads hides the overhead structure and switches the associated material effects to their level 1 appearance. It works on roads you have already upgraded. No rebuilding is required.

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/135) · [GitHub release](https://github.com/gutzufuss1477/DS2-Mods/releases/tag/open-roads-v1.0.0) · [English guide](README_EN.txt) · [Deutsche Anleitung](README_DE.txt) · [Changelog](CHANGELOG.md) · [Test results](VALIDATION.md)

![Daylight view of the open carriageway with the road terminal showing St. 2](media/01-open-roads-day.png)

## Install

1. Close the game. Use a working [x64 ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader). If your other ASI mods already load, keep that loader.
2. Download **DS2_Open_Roads_v1.0.0.zip** from [Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/135?tab=files&file_id=672) or the [GitHub release](https://github.com/gutzufuss1477/DS2-Mods/releases/tag/open-roads-v1.0.0). Copy `ds2_open_roads.asi` and `ds2_open_roads.ini` into the folder containing `DS2.exe`.
3. Start DS2 normally. Check `ds2_open_roads.log` beside the ASI for **ACTIVE  5/5**.

The mod ships enabled. For the original appearance, change `Enabled=1` to `Enabled=0` in the INI and restart. To uninstall, close DS2 and remove those two files and the optional log. Leave any shared ASI loader in place.

![The same level 2 road at night with illuminated lane edges and an open sky](media/02-open-roads-night.png)

*Both screenshots are from the author's 0.1.0 playtest. “St. 2” is the German level 2 indicator. Version 1.0.0 uses the same five visual changes.*

## What stays the same

The mod leaves the stored upgrade level, construction costs and collision data alone. Existing roof collision may still be present. The author confirmed the open appearance and level 2 indicator by day and night. Individual gameplay bonuses and junctions have not been verified separately in game.

## Troubleshooting

- **No log** — Check the folder, loader and write permissions.
- **OFF** — Read the reason in the log. Check the INI, game build and any mods changing the same road code.
- **ERROR** — Exit DS2 and remove Open Roads before restarting.

The plugin checks the supported executable and affected instructions on startup. It applies its changes in memory. It does not write to the game executable, archives or saves. See [technical notes](docs/TECHNICAL.md) for the scope and checks.

## Build

Use Visual Studio 2022 with MSVC x64, Windows SDK, CMake 3.21+ and PowerShell. From this directory, pass the path to your own supported game executable.

```powershell
.\build.ps1 -GameExe 'C:\Games\DEATH STRANDING 2 - ON THE BEACH\DS2.exe'
```

The build checks the input hash, runs both offline tests and verifies all four ZIP entries under `dist`. It does not launch the game or install the mod.

## Credits

gutzufuss1477 directed development, tested the mod in game and supplied both original screenshots. OpenAI Codex generated the code, tests and documentation. Thanks to the developers of Chiral Framework, Odradek, REA and Ghidra for their analysis tools. This unofficial mod includes no game files or ASI loader.
