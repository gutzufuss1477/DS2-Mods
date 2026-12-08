# File diagnostics in the development sources

The starting catalog is Suite 1.17.1 with 32 selectable components. The table describes the source changes on this branch. The 1.17.1 ZIP predates these changes. The next complete Suite has not been assembled or tested in the game.

| Scope | Components | Diagnostic file setting |
| --- | --- | --- |
| Updated, standalone builds compiled | Hill Assist & Speed Boost, Pickup Cargo Capacity, Coffin Board, Sam Stats Booster, No Magellan Evaluation, Construction Anywhere, Construction Max Level, Weapons Anywhere, Zipline Range, Chiral Bandwidth, Infrastructure One Unit, Infrastructure Free Mining, Improved Odradek Scan, Jump Ramp Unlimited, Beach Jump with Cargo | `DebugLog=0` in the mod's supplied INI. Set it to `1` before launch to enable file output. Hill Assist uses `PickupTruckHillAssist.ini`. |
| Updated, standalone builds compiled | Proficiency Bonus Multiplier, APAS Memory Costs 4.1.0-preview.1, Sam Overhaul | `[Diagnostics]` in the respective mod's INI. Sam Overhaul uses this switch for both the main log and the construction-range log. |
| Updated, standalone builds compiled | Crafting & Equipment Overhaul, ATLAS Chiral Boots, ATLAS N02 Exoskeleton, High Density Backpack, High Density Backpack Classic | Optional `DS2ModDiagnostics.ini` beside the installed ASIs. Copy the supplied template to opt in. Crafting and both ATLAS add-ons read `[CraftingUnlocks]`. Both backpack variants read `[HighDensityBackpack]`. A missing file disables file output. |
| Already tested in the 1.17.1 ZIP | All Containers Small, Climbing and Combat Gloves, Extended BT Cord Cutting Range | 15 packaged checks in `release-1.17.1.json`. |
| Existing sources reviewed | Tri-Cruiser Cargo Capacity, Floating Carrier Cargo Capacity, Porter Grade Booster, Lost Cargo Likes Booster, multilingual Remote Orders Overlay 0.2.0 | No persistent diagnostic file in the reviewed release code paths. Lost Cargo's binary trace is a diagnostic build option. The two capacity mods' build stubs do not establish runtime file writes. |
| Published standalone inspected | Remote Orders Overlay V4 with scaling | Static analysis of Nexus file 243 found no path that creates a diagnostic file with the supplied configuration. The INI exposes language and scale. See the binary inspection below. |

## Windows tests

- `python validation/mod-logging/test_file_policy.py` compiles the shared file helpers against the Windows SDK. Five tests cover absent, disabled and invalid settings, preservation of existing files, opt-in creation and replacement, concurrent appends, refusal of directories and preservation of hard-link targets.
- `python validation/mod-logging/test_mod_files.py` runs five freshly built ASIs in an isolated non-game host. Pickup Cargo Capacity, Sam Stats Booster, both backpack variants and Sam Overhaul each passed four cases. Explicit opt-out, opt-out with a pre-existing file, opt-in producing the expected message, and opt-in with a hard link.
- APAS lifecycle tests ran in separate processes with the default settings and with `--file-log`. The default created neither an INI nor a log. With opt-in the ASI reported refusal of the non-game host exactly once after 32 concurrent initialization calls.
- The Beach Jump status test compiles assertions for its activation and restart messages. Beach Jump, APAS and Weapons Anywhere now present their critical restart warnings directly from a worker. These dialogs have not been triggered in a live game.

- Manager unit tests passed (26 regular tests, three package-fixture tests skipped). The seven package-tool tests passed. The 15 existing 1.17.1 archive checks were also rerun on the original package.

For the Hill Assist and Weapons Anywhere standard-CRT builds, run `python tools/native/build_suite.py --mod hill-assist-and-speed-boost --mod weapons-anywhere` from the source checkout.

The recovered Weapons Anywhere source matches the source hashes recorded in the native 1.12.1 build manifest (Git `47ec315`). The Free Mining sources and released beta INI come from `b06121c8dfcf9c384f4f4639a2caaf5dab2145e4`, the source commit in the Suite catalog. This preserves the released beta's `MineProductionFree=1` default.

File diagnostics and antivirus verdicts require different evidence. These checks cover local file behavior only. There is no Nexus verdict for this development branch.


## Suite 1.18.0-dev.1 reference

The catalog contains 32 components. Remote Orders V4 uses the ASI and INI from the published standalone archive. Its SHA-256 matches the file hash linked from the Nexus main file on 2026-12-08. The manager offers V4 scale and German/English language settings separately from the multilingual 0.2.0 variant. The catalog now records the 13 corrected binaries below and recognizes the 1.17.1 identities for upgrades. The other 19 component binaries keep their reference identities. [Nexus main file 243](https://www.nexusmods.com/deathstranding2onthebeach/mods/59?tab=files&file_id=243)

The packaging check found Control Flow Guard instrumentation and a populated target table in 24 of the 32 reference binaries. The standalone V4 ASI did not pass that check. The catalog now preserves those properties for the corresponding components. The revised Chiral Bandwidth source passed the check when built with the Suite's standard CRT toolchain. The standalone build failed the same check.

All 27 manager unit tests, eight package tests and five file-policy tests passed. Staging the reference payload from the standalone ZIP produced byte-identical V4 ASI and INI files. Three integration tests passed in temporary game directories with the 1.17.1 reference binaries. They covered installation, variant switching, migration and rollback. These integration tests did not launch the game.

## Development catalog logging defaults

Seven catalogued INIs have updated logging defaults or comments. Six previously unavailable `DebugLog` settings are exposed in the manager. All 17 such fields default to `0`. An existing explicit opt-in is preserved on an unrelated mod change and rollback. The optional `examples/DS2ModDiagnostics.ini` is outside the install payload and both example sections default to zero. The 13 binary identities in the table below are in the development catalog. The remaining ten source-level diagnostic changes from the set of 23 have not been integrated as new binaries.

The individual migration test installed each of the 13 catalogued CFG builds over its real 1.17.1 binary in a temporary game directory. Each rollback returned the original binary, and applicable INIs were restored byte for byte. The four rebuilt plugins covered by the non-game logging harness (Sam Stats, both backpack variants and Sam Overhaul) passed 16 checks for opt-out, opt-in and preservation of existing files. The manager suite passed 28 ordinary tests and the packaging tools passed ten tests, including verification of the optional INI in a ZIP with test payloads. No end-to-end test of a new distributable archive was performed.

## Offline checks of the ten development binaries

On 2026-12-08, all ten existing development ASIs loaded in separate temporary Windows processes. Each ran once with no diagnostic INI and once with its default diagnostic INI. Comparing the test directory contents and file hashes before launch and after process exit found no added or changed file in any of the 20 runs. Each probe observed two seconds of ordinary loading outside the game. This checks startup in the test host. Game-only code paths and transient filesystem activity were outside the observation.

| Components | Default logging configuration | Explicit opt-in in the non-game host |
| --- | --- | --- |
| Hill Assist, No Magellan Evaluation, Weapons Anywhere, Chiral Bandwidth, Infrastructure Free Mining | Each mod's own section has `DebugLog=0`. | No output observed. In-game opt-in remains unverified. |
| Pickup Cargo Capacity | `[PickupCargoCapacity] DebugLog=0` | The status file was created on opt-in, and the existing-file and hard-link tests passed. |
| APAS | `[Diagnostics] DebugLog=0` | Its separate lifecycle test invoked initialization and found a single non-game refusal message on opt-in. |
| Crafting & Equipment Overhaul | `[CraftingUnlocks] DebugLog=0` in the shared optional INI | Opt-in created a nonempty `ds2_crafting_unlocks.log`. |
| ATLAS Chiral Boots and ATLAS N02 Exoskeleton | Same shared Crafting setting | No output observed. In-game opt-in remains unverified. |

The existing packaging check found CFG instrumentation and a populated target table in all five of these ten development binaries for which the catalog requires it. The test run did not change their release identities. The unmodified 1.17.1 reference ZIP matched its recorded SHA-256. All 507 entries passed the CRC check, and the other 506 entries matched the sizes and SHA-256 values in the manifest. All 32 components were present and the V4 ASI and INI matched the standalone file 243 byte for byte. The thirteen corrected CFG builds were tested separately for individual upgrade and rollback. These results do not cover installation of a new combined archive.

## Control Flow Guard in the development builds

The previous standalone builds of the 13 variants below lost CFG when built without the Windows CRT. The Suite now builds them with the standard CRT, compiling and linking with CFG enabled. Each ASI passed both the native build check and the Suite packaging check. The PE load configurations report instrumentation and a populated function table. A second build in a separate directory produced byte-identical ASIs using the same toolchain (MSVC tools 14.44.35207, Windows SDK 10.0.26100.0). These checks cover the development ASIs. The public release and its installation tests use earlier files. [Microsoft CFG verification](https://learn.microsoft.com/en-us/cpp/build/reference/guard-enable-control-flow-guard?view=msvc-170)

| Suite component | CFG targets | ASI SHA-256 |
| --- | ---: | --- |
| beach-jump-with-cargo | 46 | `c449d85f966874425ad7ebf847703959bacd8ff99191a95e68c546adfd00181b` |
| coffin-board-all-terrain-speed | 53 | `1c8bbec7d915520e28634c7c9bf4f490d5aeb260e4c6409925b8aca47e44b771` |
| construction-anywhere | 46 | `54cc9564593ce7bb587fc755295a4585d5ee8d7d69b83ffbd51a5dbac059a96e` |
| construction-max-level-on-build | 50 | `3d3bdca86da5c6e6bd3d16f0492ea6d12dc8f67d5281fcbdde7a853dd01193ec` |
| high-density-backpack-classic | 61 | `1b3d787476d970089699b59fe2f72462c2ac2c47823c506699a2123efd8834ea` |
| high-density-backpack-modules | 65 | `2b5a6251fd16bc7e4ff7fa663b09a2e5dfc924e92815eff7caf48ceddab3b34e` |
| improved-odradek-scan | 65 | `89032b2f26b7103c60e6ce2c902e1ba387dc2724ed6d21ac053ff1e0552956dd` |
| infrastructure-one-unit | 47 | `44b10c2e581173894cdf234c53637a850bec186e07c3cff2a4aa235a5eb8f42f` |
| jump-ramp-unlimited | 45 | `992ee7718f5f0ee9b958110db8cddde93bd61bb9141457276292c712a6e177ee` |
| proficiency-bonus-multiplier | 46 | `4e3b0ca9baf78271fd7d65717f51e4b7312d91e9b6c33ea029b7a84d8ef6a268` |
| sam-overhaul | 58 | `7b9caa24b3c3b85a81d16709f4498d2b256070e8b20bbe70b93cb4f0c9276b4c` |
| sam-stats-booster | 51 | `6e5eddddb26369a9b1031f8f515688bd87ce018a227bfc63e1caa19e1f611256` |
| zipline-range | 47 | `2ae32df9808b7e63057ea264bdf48b4ec149926426335da3d4b38a9369c151b0` |

## Remote Orders V4 default logging

The ASI in Nexus main file 243 has SHA-256 `6d8e1f906addfa619dd9a9083bd94d8f026ac06fc8bb85b4309801dd17acb2c1`. Its default INI contains `Language=auto` and `Scale=auto`. [Published V4.0](https://www.nexusmods.com/deathstranding2onthebeach/mods/59?tab=files&file_id=243)

REA's complete PE import inventory found 16 imports and no delay imports or file-writing function. At the ASI's sole direct `CreateFileW` call, the access mask is `GENERIC_READ` and the creation disposition is `OPEN_EXISTING`. The caller queries the file size and closes the handle. A cross-reference and instruction check resolved the names at all 32 direct `GetProcAddress` call sites to Windows UI and graphics functions. None writes a file. On this evidence V4 does not create its own diagnostic log with the default settings. A live game filesystem trace was not collected.

REA evidence IDs for the import inventory and dynamic API references are `ev_e8f8b878cbccee074d4e74c065584b5b4574217478936bc14091196434c92d02` and `ev_dc9d709ffa62a89ca73bab869ffc3ea838e6d3270292dcf90848fb1647ef79ec`.

The Nexus files page on 2026-12-08 listed Suite 1.14.0 for download and showed the quarantine notice on 1.17.0 (file 582). The public notice did not identify a specific offending component. [Nexus files](https://www.nexusmods.com/deathstranding2onthebeach/mods/72?tab=files)
