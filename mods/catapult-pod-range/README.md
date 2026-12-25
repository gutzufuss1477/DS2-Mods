# Catapult Pod Range - Smooth Steering and Flight Preview

**DEATH STRANDING 2: ON THE BEACH · Steam PC · 1.2.0 · gutzufuss1477**

Aim with a side view of your flight path. Hold a movement key or move the left stick to turn the pod, then steer the parachute toward the landing area. Sam and unaccompanied cargo use separate range settings automatically.

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/131) · [English guide](README_EN.txt) · [Deutsche Anleitung](README_DE.txt) · [Test results](VALIDATION.md) · [Technical notes](docs/TECHNICAL.md)

![Sam aiming the catapult with a yellow flight profile showing 602 m and a launch angle of 31.5 degrees](media/01-sam-flight-preview.png)

## Set the range

Edit **ds2_catapult_pod_range.ini** beside DS2.exe and restart the game. The download starts at **600 m**. To try the long Sam flight, use this example.

```ini
[CatapultPodRange]
RangeMeters=1300
```

| RangeMeters | Sam in the pod | Cargo sent on its own |
| --- | --- | --- |
| 350 | Mod disabled | Mod disabled |
| 351–600 | Selected target | Same target with a distance brake |
| 601–1500 | Selected target | 600 m launch profile and distance brake |

Power and drag adjust automatically. Aim near 30° at full power for a long shot. In one test at 1,300 m the map showed **1,302 m** after Sam landed. Your result depends on the terrain, the launch angle, your steering and when you open the chute. The full 1,500 m setting has been simulated offline.

## Read the preview

- **Solid curve** follows the game's trajectory samples.
- **Dashed curve** estimates level-ground range when the game cannot confirm an impact. A ridge or valley can change the actual landing point.
- **Orange marker** shows where the predicted path reaches the cargo boundary. The brake slows outward motion and accounts for height relative to Sam. You can still steer sideways or back.

The panel is visible while aiming. During flight, use the game's parachute prompt. If the panel is missing in exclusive fullscreen, try borderless mode.

![Pod over the valley during flight with the game's parachute prompt](media/02-pod-in-flight.png)

**Why limit cargo?** In longer tests the game marked packages as lost before the pod landed. In the 600 m test the player confirmed that the cargo arrived. The brake reduces risk. Normal loss rules still apply, so try expendable cargo first. On the map, the pod icon can cover its contents.

![Earlier development screenshot of the orange cargo warning at 605 m](media/03-cargo-limit-preview.png)

*The two aiming screenshots show a development build. The older 605 m reading shows the unbraked prediction. Version 1.2.0 marks the boundary on the curve. All three images are original gameplay captures.*

## Install or remove

1. Use Windows x64, Steam **DS2.exe 1.10.89.0** and a working [x64 ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader). The loader is separate.
2. Close DS2. Place `ds2_catapult_pod_range.asi` and `ds2_catapult_pod_range.ini` beside `DS2.exe`.
3. Launch the game normally. The regular upgrades still apply, including the Aeronautical Engineer's upgrade for Sam. Use one catapult flight mod at a time.

To uninstall, close DS2 and remove those two files. You can also remove the optional log. Keep the loader if other mods use it. No game executable or game archives are edited on disk.

## Credits

Thanks to **Razorfibs** for [Cargo Catapult Pod Steering Upgrade](https://www.nexusmods.com/deathstranding2onthebeach/mods/127). Its approach to steering during both flight stages inspired this project. That mod also offers automatic leveling and low hovering. This standalone implementation keeps vertical motion under game control and focuses on adjustable range, a separate cargo brake and the aiming display. It uses its own code and includes no files from #127. Neither mod requires the other.

gutzufuss1477 directed development and tested the mod in game. OpenAI Codex generated the implementation, tests and documentation. The screenshots come from the author's gameplay. Thanks to the DS2 modding community and the developers of Odradek and Ghidra.

## Build from source

Use Visual Studio 2022 with MSVC x64, the Windows SDK, CMake 3.21+ and PowerShell. Run from this folder with your local game executable.

```powershell
.\build.ps1 -GameExe 'C:\Games\DEATH STRANDING 2 - ON THE BEACH\DS2.exe'
```

The script checks the executable hash, compiles the ASI, runs both offline test suites and verifies the four files in the ZIP under `dist`. Building does not launch DS2 or install the mod. The game and ASI loader are separate dependencies.
