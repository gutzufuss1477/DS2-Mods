# Vehicle Enhancements - Hill Assist and Speed Boost

[Download 2.1.0 on Nexus](https://www.nexusmods.com/deathstranding2onthebeach/mods/53?tab=files&file_id=677) · [Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/53) · [Deutsch / English](README.txt)

For DEATH STRANDING 2 on Windows, Steam **1.10.89.0**. Version 2.1.0 adds Truck Cargo Protection to the main download. One shared ASI loads up to three modules. Each supplied INI enables one feature.

## Install or update

Close the game. Use an existing x64 ASI loader or install [Ultimate ASI Loader by ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) separately. The ZIP is for manual installation. Put the files beside `DS2.exe`.

| Your setup | Files to copy |
| --- | --- |
| New installation | Copy `DS2VehicleCore.asi` and the INIs for the features you want. Copy all four files to enable everything. |
| Already using Hill Assist or Speed Boost | Replace `DS2VehicleCore.asi` and add `TruckCargoProtection.ini` for protection. Keep your existing INIs to preserve your settings. |
| Already using 2.1.0-test1 | Replace just the ASI. Keep your INIs. Add the cargo INI if you previously skipped it and want protection. |

Back up old files outside the game folder. Keep only one copy of the core active. Remove any legacy standalone `PickupTruckHillAssist.asi` from the loader's search path.

## Settings

| File | Effect with the supplied defaults |
| --- | --- |
| [PickupTruckHillAssist.ini](source/config/PickupTruckHillAssist.ini) | Increases pickup grip on slopes. Assistance starts at 6° and reaches full strength at 22°. `GripPercent=400`. |
| [VehicleSpeedBoost.ini](source/config/VehicleSpeedBoost.ini) | Sets normal and boost top speeds to 150% for the pickup and Tri-Cruiser. Tune each separately. Use 100 for stock speed. |
| [TruckCargoProtection.ini](source/config/TruckCargoProtection.ini) | Protects the contents and cases of cargo stowed in the pickup from new impact and landing damage. |

Existing damage stays unchanged. Normal damage rules resume when you unload a package. The truck itself, cargo on Sam and cargo on the Tri-Cruiser remain unprotected. Cargo can still fall out, and scripted mission events may still apply.

Set `Enabled=0` or remove the corresponding INI to turn a module off. Set `Enabled=1` to turn it on. Leave scan and stop settings unchanged. Restart DS2 after edits. With cargo protection on, look for `Truck Cargo Protection: ACTIVE` in the latest startup entries of `DS2VehicleCore.log`.

To uninstall, close the game and remove the core and its three INIs. Keep the loader if other mods use it.

[Changelog](CHANGELOG.md) · [Build instructions](source/BUILDING.md) · [Verification](source/RELEASE_VERIFICATION.md) · [Cargo tests](source/TEST_PLAN.md) · [SHA-256](SHA256SUMS.txt) · [Runtime changes](source/SECURITY_NOTES.md)
