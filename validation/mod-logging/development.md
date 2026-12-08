# File diagnostics in the development sources

The starting catalog is Suite 1.17.1 with 32 selectable components. The table describes the source changes on this branch. The 1.17.1 ZIP predates these changes. The next complete Suite has not been assembled or tested in the game.

| Scope | Components | Diagnostic file setting |
| --- | --- | --- |
| Updated, standalone builds compiled | Hill Assist & Speed Boost, Pickup Cargo Capacity, Coffin Board, Sam Stats Booster, No Magellan Evaluation, Construction Anywhere, Construction Max Level, Weapons Anywhere, Zipline Range, Chiral Bandwidth, Infrastructure One Unit, Infrastructure Free Mining, Improved Odradek Scan, Jump Ramp Unlimited, Beach Jump with Cargo | `DebugLog=0` in the mod's supplied INI. Set it to `1` before launch to enable file output. Hill Assist uses `PickupTruckHillAssist.ini`. |
| Updated, standalone builds compiled | Proficiency Bonus Multiplier, APAS Memory Costs 4.1.0-preview.1, Sam Overhaul | `[Diagnostics]` in the respective mod's INI. Sam Overhaul uses this switch for both the main log and the construction-range log. |
| Updated, standalone builds compiled | Crafting & Equipment Overhaul, ATLAS Chiral Boots, ATLAS N02 Exoskeleton, High Density Backpack, High Density Backpack Classic | Optional `DS2ModDiagnostics.ini` beside the installed ASIs. Copy the supplied template to opt in. Crafting and both ATLAS add-ons read `[CraftingUnlocks]`. Both backpack variants read `[HighDensityBackpack]`. A missing file disables file output. |
| Already tested in the 1.17.1 ZIP | All Containers Small, Climbing and Combat Gloves, Extended BT Cord Cutting Range | 15 packaged checks in `release-1.17.1.json`. |
| Existing sources reviewed | Tri-Cruiser Cargo Capacity, Floating Carrier Cargo Capacity, Porter Grade Booster, Lost Cargo Likes Booster, multilingual Remote Orders Overlay 0.2.0 | No persistent diagnostic file in the reviewed release code paths. Lost Cargo's binary trace is a diagnostic build option. The two capacity mods' build stubs do not establish runtime file writes. |
| Published standalone included in the development catalog; file logging unverified | Remote Orders Overlay V4 with scaling | Nexus 59/file 243 contains the ASI, its INI, a test readme and hashes. The INI configures language and scale. The matching V4 source and a file-log option have not been identified. The multilingual source has different behavior and a different binary. |

## Windows tests

- `python validation/mod-logging/test_file_policy.py` compiles the shared file helpers against the Windows SDK. Five tests cover absent, disabled and invalid settings, preservation of existing files, opt-in creation and replacement, concurrent appends, refusal of directories and preservation of hard-link targets.
- `python validation/mod-logging/test_mod_files.py` runs five freshly built ASIs in an isolated non-game host. Pickup Cargo Capacity, Sam Stats Booster, both backpack variants and Sam Overhaul each passed four cases. Explicit opt-out, opt-out with a pre-existing file, opt-in producing the expected message, and opt-in with a hard link.
- APAS lifecycle tests ran in separate processes with the default settings and with `--file-log`. The default created neither an INI nor a log. With opt-in the ASI reported refusal of the non-game host exactly once after 32 concurrent initialization calls.
- The Beach Jump status test compiles assertions for its activation and restart messages. Beach Jump, APAS and Weapons Anywhere now present their critical restart warnings directly from a worker. These dialogs have not been triggered in a live game.

- Manager unit tests passed (26 regular tests, three package-fixture tests skipped). The seven package-tool tests passed. The 15 existing 1.17.1 archive checks were also rerun on the original package.

For the two standard-CRT builds, run `python tools/native/build_suite.py --mod hill-assist-and-speed-boost --mod weapons-anywhere` from the source checkout.

The recovered Weapons Anywhere source matches the source hashes recorded in the native 1.12.1 build manifest (Git `47ec315`). The Free Mining sources and released beta INI come from `b06121c8dfcf9c384f4f4639a2caaf5dab2145e4`, the source commit in the Suite catalog. This preserves the released beta's `MineProductionFree=1` default.

File diagnostics and antivirus verdicts require different evidence. These checks cover local file behavior only. There is no Nexus verdict for this development branch.


## Suite 1.18.0-dev.1 reference

The catalog contains 32 components. Remote Orders V4 uses the ASI and INI from the published standalone archive. Its SHA-256 matches the file hash linked from the Nexus main file on 2026-12-08. The manager offers V4 scale and German/English language settings separately from the multilingual 0.2.0 variant. The catalog pins the 1.17.1 binaries for comparison. [Nexus main file 243](https://www.nexusmods.com/deathstranding2onthebeach/mods/59?tab=files&file_id=243)

The packaging check found Control Flow Guard instrumentation and a populated target table in 24 of the 32 reference binaries. The standalone V4 ASI did not pass that check. The catalog now preserves those properties for the corresponding components. The revised Chiral Bandwidth source passed the check when built with the Suite's standard CRT toolchain. The standalone build failed the same check.

Of the 23 updated development binaries, 13 still lack Control Flow Guard that was present in the corresponding 1.17.1 release files:

- Coffin Board, both High Density Backpack variants and Sam Stats Booster
- Construction Anywhere, Construction Max Level, Zipline Range and Infrastructure One Unit
- Proficiency Bonus Multiplier, Improved Odradek Scan, Jump Ramp Unlimited, Beach Jump with Cargo and Sam Overhaul

This is an observed difference in compiler protections. It does not establish the cause of a Nexus detection. The earlier quarantine and component findings are recorded in the [1.17.0 distribution record](../../mods/ds2-mod-suite-all-in-one-installer-and-manager/desktop-rust/publication/release-1.17.0.json).

All 27 manager unit tests, eight package tests and five file-policy tests passed. Staging the reference payload from the standalone ZIP produced byte-identical V4 ASI and INI files. Three integration tests passed in temporary game directories with the 1.17.1 reference binaries. They covered installation, variant switching, migration and rollback. In-game rendering and file logging in V4 remain unverified.
