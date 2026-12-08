# Pickup Cargo Capacity 1.1.0 (Nexus V4)

Expand the Off-road Pickup's cargo space and individual package limit, with
rear load lights and cargo-menu percentages scaled to the configured capacity.
For Steam DS2.exe 1.10.89.0 on Windows x64; an x64 ASI loader is required.

## Install or update

Close the game. Copy PickupCargoCapacity.asi and PickupCargoCapacity.ini from
the archive beside DS2.exe. Keep one copy of the mod. The ASI loader is not
included; retain an existing shared loader. Restart after changing settings.
When updating, preserve your chosen CapacityUnits and add the new settings below.

## Configuration

```ini
[PickupCargoCapacity]
Enabled=1
CapacityUnits=320
MaxCargoItems=0
RearIndicatorScaling=1
MenuCapacityScaling=1
```

- CapacityUnits: 160..480 size units, rounded down to a multiple of 16.
  The default remains 320. S/M/L/XL packages use 1/2/4/6 units.
- MaxCargoItems: independent package-count limit, 160..480. The default 0
  follows the effective CapacityUnits. Both size and count limits apply.
- RearIndicatorScaling: 1 scales both rear displays using whichever limit is
  more heavily used; red/full also accounts for the package-count limit.
- MenuCapacityScaling: 1 scales the menu percentage, circular gauge and
  vehicle-list bar to CapacityUnits, including loading/unloading previews.
- Enabled: 0 disables the mod; 1 enables it. Restart to apply any change.

For 480 size units and up to 480 packages, set CapacityUnits=480 and
MaxCargoItems=0 (or 480). Larger containers use more space, so fewer fit.
The menu percentage measures size units, not weight or a separately reduced
MaxCargoItems. Rear lights account for both limits and round upward in steps.

## Validation

The user confirmed 303 S packages with CapacityUnits=480: the menu shows 63%
and seven rear segments remain white. This verifies that particular load and
menu display in game. The release preserves the tested hooks; only version and
status text changed from 1.1.0-test.2. The 480/481-package boundary, mixed-size
packing and save/reload above 160 packages remain unverified for this update.
Native tests execute the generated hooks across all 21 capacity settings and
cover filtering, registers/flags/stack, display inputs and failure rollback.
See VALIDATION.md and TEST_PLAN.md for the precise scope.

## Status and removal

PickupCargoCapacity_STATUS.txt reports startup installation. With both display
options enabled and MaxCargoItems above 160, expect STATE=READY, 11 patch sites,
ITEM_COUNT_LIMIT=ACTIVE_INIT_COPY_SET,
REAR_INDICATORS=ACTIVE_AREA_AND_ITEM_SCALING and
MENU_CAPACITY_DISPLAY=ACTIVE_DETAILS_AND_LIST.
PROCESS_ID identifies the writing instance; check it matches the current game
before interpreting a status left by another launch. READY means hooks were
installed, not that every gameplay case was tested.

Before removing the mod or lowering limits, unload to fit both new limits.
For complete removal, first reduce cargo to at most 160 units AND 160 packages,
then close the game and remove this mod's ASI/INI. Keep shared loader files.

## Source and build

[Source on GitHub](https://github.com/gutzufuss1477/DS2-Mods/tree/main/mods/cargo-capacity-expansion-for-pickup/source)

Build with scripts/build-msvc.cmd in an x64 Visual Studio 2022 environment.
Run scripts/test-native.cmd, then python tests/rear_indicator_static_test.py
<DS2.exe>. Build the archive with scripts/build-package.ps1. Tests use synthetic
objects and do not launch or control the game. No game binaries are distributed.
