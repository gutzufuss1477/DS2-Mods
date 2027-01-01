# Weather and Time Control - Custom Daily Schedules

**0.5.0 beta** · DEATH STRANDING 2: ON THE BEACH · Windows x64 · Steam 1.10.89.0

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/140) · [English guide](source/README_EN.txt) · [Deutsche Anleitung](source/README_DE.txt) · [Support my mods on Ko-fi](https://ko-fi.com/gutzufuss)

![Weather and Time main menu with the four regional weather choices](media/01-weather-and-time.png)

Want a dry start to a delivery and Timefall on the way back? Open **F8** in free roam. Set the time, pick a weather type or let the in-game clock run a daily schedule. The game keeps running while the menu is open.

## Try a morning delivery

1. Set **06:00** and open **Schedule weather**. The first draft has sunshine at 06:00 and Timefall at 08:00.
2. Choose **Start schedule**. Walk until the clock reaches 08:00 or set it yourself. Both routes select Timefall. Moving back to 07:59 selects sunny weather again.
3. For a dry evening, add **18:00 Sunny**. Each entry runs until the next, including across midnight.

![Daily schedule with an editable 06:00 and 08:00 example](media/02-schedule.png)

- Set up to eight times per region, or start from one of 14 templates. Schedules run with the menu closed and are kept in memory for the current session.
- **Sunny**, **Cloudy**, **Timefall** and **Storm** are direct choices. Picking one ends the active schedule in that region. **Stop schedule** attempts to restore the original forecast.
- Use the mouse, keyboard or XInput. Hold both stick buttons for half a second and release to toggle the menu. Use Shift or LB for one-minute steps. The mod follows DS2's text language, with German for German clients and English otherwise.

## Install and remove

Back up your save and close DS2. Use one working x64 ASI loader. If you already run ASI mods, keep your existing loader. Otherwise see [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases). The loader is separate.

Extract `WeatherTime.asi` and `WeatherTime.ini` next to `DS2.exe`. Change `MenuKey=F8` in the INI if another mod uses F8. Restart after editing. Borderless windowed mode is recommended. On upgrades you can keep your INI.

To remove the mod, close the game and remove these two files and the optional `WeatherTime.log`. DS2 can save changes to the clock and weather. Removing the files does not undo saved changes.

## Compatibility

Only the verified Steam build loads. Missions, local effects, region boundaries and scripted weather may delay or prevent a change. The mod leaves special events under game control. Native DualSense navigation requires an XInput mapping. The gallery shows the mod's own renderer with simulated data.

## Build and test

From `source`, run the following in PowerShell with Visual Studio 2022 C++ Build Tools, the Windows SDK and CMake 3.21 or newer.

```powershell
.\build.ps1 -Game 'D:\SteamLibrary\steamapps\common\DEATH STRANDING 2 - ON THE BEACH'
```

Use the directory containing your own supported DS2.exe. Tests inspect the executable as data and run the schedule, UI, input and weather logic against fixtures. The script verifies the archive in `source/dist`. It does not launch the game.

| Release file | SHA-256 |
|---|---|
| `WeatherTime.asi` | `c0957202ae6a7d0e70c6fe4135b717a81f991dae9d221f8a90822f9977e46eb6` |
| `DS2_WeatherTime_0.5.0_Beta.zip` | `eb394456498a8abb06290e293e704d2aa869c7b6465bf8ea5d2b306f1da65b2f` |

By **gutzufuss1477**. AI was used to develop the code, interface, translations, documentation and promotional layouts. The author tested earlier builds in game. Thanks to Osi & Yoss Music for the [Chiral Framework](https://github.com/osiyossmusic/chiral-framework-ds2) reference. This standalone mod does not require Chiral.
