# Vehicle Enhancements - Hill Assist and Speed Boost

[Download the 2.1.0-test1 installer](https://www.nexusmods.com/deathstranding2onthebeach/mods/53?tab=files&file_id=670) · [Nexus mod page](https://www.nexusmods.com/deathstranding2onthebeach/mods/53)

For DEATH STRANDING 2 on Windows, Steam build 1.10.89.0. Hill Assist improves pickup grip on slopes. Speed Boost lets you tune pickup and Tri-Cruiser speeds separately. The new **Truck Cargo Protection** module works independently of both.

## Installing the test update

Close the game, extract the full ZIP, then run `INSTALL.cmd`. Setup keeps your existing INIs and can download Ultimate ASI Loader if needed.

| Option | Modules to install |
| --- | --- |
| 1 | Speed Boost |
| 2 | Hill Assist |
| 3 | Speed Boost and Hill Assist |
| 4 | Truck Cargo Protection. Choose this to add protection to an existing setup. |
| 5 | Speed Boost and Truck Cargo Protection |
| 6 | Hill Assist and Truck Cargo Protection |
| 7 | All three modules |

To update manually with an existing loader, back up and replace `DS2VehicleCore.asi` beside `DS2.exe` and copy `TruckCargoProtection.ini`. Keep your other INIs and only one copy of the core. Use option 4 in `UNINSTALL.cmd` to remove protection while keeping the other installed modules.

## What to test

The new option is designed to prevent fresh damage to cargo contents and cases while they are loaded in the truck. It targets the damage routine used by collisions and landings. Existing damage remains. Once unloaded, cargo follows the usual damage rules. The option leaves the truck, Sam's backpack and the Tri-Cruiser unchanged. Cargo can still fall out and scripted mission events may still apply.

Set `Enabled=1` in [TruckCargoProtection.ini](source/config/TruckCargoProtection.ini) to turn protection on or `Enabled=0` to turn it off. The supplied INI enables protection. If you omit the file, protection stays off. Restart after editing. Check for `Truck Cargo Protection: ACTIVE` in the latest startup entries of `DS2VehicleCore.log`.

[Offline tests](source/TEST_PLAN.md) passed. In-game testing is still needed. Try a stretch of road or terminal ramp where you previously saw damage. Please report the speed settings and before/after percentages for contents and case.

## Speed and hill settings

Edit [VehicleSpeedBoost.ini](source/config/VehicleSpeedBoost.ini) for normal and boost speeds. The defaults are 150% for both vehicles. Set 100% for stock speed. [PickupTruckHillAssist.ini](source/config/PickupTruckHillAssist.ini) controls grip and the slope range. Leave the scan and stop settings at their supplied values.

## Source

[Build and test instructions](source/BUILDING.md) · [File hashes](SHA256SUMS.txt) · [Nexus file record](nexus.json) · [Runtime changes](source/SECURITY_NOTES.md)
