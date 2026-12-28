# Open Roads 1.0.0 verification

## In-game evidence

The author tested build 0.1.0 on Steam PC 1.10.89.0. The startup log reported `ACTIVE  5/5 visual changes applied`. Both the [daytime](media/01-open-roads-day.png) and [nighttime](media/02-open-roads-night.png) screenshots show an open road with the level 2 indicator visible. The author reported that it looked like a level 1 road.

The runtime source files in 1.0.0 are unchanged from this playtest. The release binary has a new version string. The exact 1.0.0 binary was checked offline. Junctions, gameplay bonuses, roof collision and compatibility with other road mods still need separate in-game checks.

## Release checks

| Artifact | SHA-256 |
|---|---|
| DS2.exe 1.10.89.0 | `bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b` |
| ds2_open_roads.asi 1.0.0 | `4ba50563e8362218afbd2a768eaf00f496ac0fd4b6cc5fd84ed13f7aefa6d1f9` |
| DS2_Open_Roads_v1.0.0.zip | `ee7f74e4129caba789bda2b48ac1953d3699bd5e4c1a9bae28d92d69297f6563` |

Both CTest suites passed. The loader test checks repeated initialization, unloading, an unsupported host and INI settings. The image test reads the PE header and code section into private, non-executable memory. It compares the entire 46,223,360-byte code section and allows exactly five one-byte differences. It also checks an incorrect build, 15 conflicting edits, an unreadable page and rollback after a simulated cache flush failure.

The decision model covers road levels 0 through 3, visibility changes and 64 junction input combinations. This models branch selection without rendering any frames. The [technical notes](docs/TECHNICAL.md) list the inspected functions and the limits of the evidence.

The installation ZIP contains the plugin, its INI and two text guides. The build compares every unpacked entry with its input by SHA-256.

## Recheck in game

On the same upgraded road, compare the default setting with `Enabled=0` after restarting. Check the terminal level, the open view through a junction, the transition to a lower-level road and the expected gameplay effects under comparable conditions.
