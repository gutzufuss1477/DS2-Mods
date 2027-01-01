WEATHER & TIME  0.5.0    /    DEATH STRANDING 2: ON THE BEACH
Public beta for Steam on Windows x64, game version 1.10.89.0

Installation
Close the game. Place WeatherTime.asi and WeatherTime.ini next to DS2.exe.
You need a working x64 ASI loader. The archive does not include a loader.
If you're upgrading from an earlier version, replace only WeatherTime.asi
to keep your existing settings. Back up your save before trying the mod.

The menu follows the game's text language. German text selects German.
All other or unavailable language settings select English. Voice and
Windows language settings have no effect.

Quick start
In free roam with Sam, press F8 or hold both stick buttons for half a
second and release. The game keeps running. Borderless windowed mode
is recommended for the overlay.

• Use Time or Preset, then Set to change the local time. The clock keeps
  running. Hold Shift or LB for one-minute steps instead of 15 minutes.
• Select Sunny, Cloudy, Timefall or Storm to change the weather in Sam's
  region. A direct choice stops that region's active schedule and sets
  the same weather for eight native forecast periods. Reset weather
  restores the previous forecast while its original entries remain valid.

Daily weather schedule
1. Set the time to 06:00 and open Schedule weather.
2. The starting example sets Sunny at 06:00 and Timefall at 08:00.
   Choose Start schedule to apply it.
3. Use Time or Preset to jump forward, or let time pass normally.
   At 08:00 the mod requests Timefall immediately. At 07:59 it is sunny.
   The weather visuals may take a moment to catch up.

Each entry lasts until the next one, including across midnight. The
example stays rainy until 06:00 the next day. Add 18:00 Sunny for a
clear evening. Jumping forward or backward uses the weather at the
destination time. The schedule runs with the F8 menu closed.

Editing
Use Edit schedule to change an active schedule. You can set one to eight
different times. The mod sorts the entries when you start the schedule.
The gold marker shows which entry applies now. Up to four entries also
get a timeline. Changes take effect only when you choose Start schedule
or Save changes. Back leaves the running schedule untouched.

Use Add time to insert an entry. The arrows next to Custom schedule
let you choose from 14 templates. Each fills eight entries three hours
apart. Shuffle generates another sequence using the template's weights.

• Mouse – Use the arrows or scroll over a time. Click or scroll over
  the weather to change it. Click × to remove a row. Right-click to
  go back or close the menu.
• Controller – Use the D-pad or left stick. Up and down select a row.
  Left and right adjust the time. A changes the weather on a time row
  or selects a button. B goes back. X removes a time or shuffles the
  selected template when the template row is highlighted.
• Keyboard – Use the arrow keys and Enter to select. Page Down has the
  same function as X on the controller. Backspace goes back.
• Alt+Tab – The menu stays visible with its last reading. Input stops
  until DS2 has focus again. Pending commands are discarded.

Each region can have its own schedule. The mod applies it while Sam
is there. Stop schedule ends the current region's schedule and restores
the previous forecast when possible. Schedules are kept in memory only.
Loading a save, restarting or a game event can clear them.

WeatherTime.ini
MenuKey=F8      F1–F24, Insert, Home, End, Delete, A–Z or 0–9.
Mouse=1         Enable the menu cursor. Set to 0 for normal game input.
MouseSpeed=52   Cursor sensitivity, from 10 to 200.
Gamepad=1       Enable XInput navigation and filter gamepad input while
                the menu is active. Xbox controllers and Steam Input
                with an XInput layout are supported. Native DualSense
                input alone cannot navigate the menu. Set to 0 to
                disable controller navigation and filtering.
FastWeather=1   Request fast transitions. Set to 0 for normal blending.
Enabled=1       Set to 0 to disable the mod.
Restart the game after editing the INI.

Limitations
Version 0.5.0 has been tested offline. DS2 can save time and weather
changes. Uninstalling the mod does not reverse a saved change. During
missions, near borders and under local effects, actual weather can differ
from the forecast. BT Timefall, sandstorms and Watcher events block
changes. Aurora uses normal blending. Speeding up the current weather
map can also shorten a transition already underway in another region.

Troubleshooting
WeatherTime.log next to the ASI reports the menu language, active region,
times and weather requests. The codes are 0 Sunny, 1 Cloudy, 2 Timefall
and 3 Storm. target is the requested weather and sample is the local
reading. matched=1 means the reading matched for at least 300 ms.
period and remaining describe DS2's separate forecast timer. The daily
schedule uses the in-game clock. If the log says OFF, check the exact
game build and possible conflicts with other mods.

Removal
Close DS2 and remove WeatherTime.asi, WeatherTime.ini and optionally
WeatherTime.log from the game folder.
