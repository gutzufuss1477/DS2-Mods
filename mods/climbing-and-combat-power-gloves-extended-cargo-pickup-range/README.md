# Climbing and Combat Power Gloves - Extended Cargo Pickup Range

[Download 1.1.4 on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/76?tab=files&file_id=669) · [Requirements and installation](https://www.nexusmods.com/deathstranding2onthebeach/mods/76)

Climbing and Combat Power Gloves share the magnetic cargo pickup range for each level. The defaults are 30 m for Level 1 and 50 m for Level 2. This release targets Steam PC 1.10.89.0 and requires an x64 ASI loader.

## Updating to 1.1.4

Close DS2 and replace only `ds2_climbing_gloves_range.asi` beside `DS2.exe`. Keep your existing INI. For a new installation, extract both files from the archive. Restart after changing the INI.

Version 1.1.3 could leave both glove types inactive if the game had already registered its item types when the mod started. Version 1.1.4 recognizes the different startup states and checks the game's type registry when an index has been assigned. If validation fails, the mod retries for up to five seconds. A persistent mismatch stops the mod before it changes anything.

## Settings and troubleshooting

- `Level1RangeMeters` accepts 8–100 m and `Level2RangeMeters` accepts 10–100 m. Keep Level 2 at least as high as Level 1. Use 8 and 10 for the original Climbing Gloves ranges.
- Combat Gloves use these same ranges when `EnableCargoPickup=1`. Combat action costs and vehicle pickup are unchanged in 1.1.4.
- After loading a save, look for `ACTIVE` in `ds2_climbing_gloves_range.log`. A `WAIT` followed by recovery and `ACTIVE` means startup succeeded. If a check keeps failing, the log names it. Save the full log before restarting because each launch replaces it.

The [offline tests](source/TEST_PLAN.md) passed. In-game verification of this update is pending. See [release checksums](source/SHA256SUMS.txt) and [Nexus file details](nexus.json).
