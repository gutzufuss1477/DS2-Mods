# In-Game Test Plan

## Startup validation v1.1.4

**Pending in game.** Replace just the ASI with DS2 closed. Keep the same INI, loader and other mods. Repeat a full restart and load the same save several times. Each time check the two `ACTIVE` messages for Climbing and Combat Gloves (only Climbing if combat pickup is off). Try a familiar cargo pickup within your configured range. Save any failing session's entire log before the next launch.

### Reproduction and evidence

The reported 1.1.3 message comes from a single startup check before the resource loop. That message does not identify which check failed on the player's machine. On Steam PC 1.10.89.0 the engine itself changes the descriptor that 1.1.3 compared with 24 bytes from disk.

- Local Chiral SDK 1.0.0, `SDK/reference/classes.txt` lines 17535, 17550 and 17559 identify DSItemParameter (size 0xA0, descriptor RVA 0x43320A0), Params (+0x68) and DSItemSystem (size 0x58, descriptor RVA 0x4332200).
- REA offline PE inspection and SHA-256 of the installed EXE and Ghidra input agree on `BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B`. All addresses here are RVAs. Ghidra confirmed the constructor at 0xBAC790 and ID lookup at 0xBAD380.
- The list at 0x3C79590 includes the descriptor at slot 0x3C7D728. The loop at 0x77EA70 calls the registry's second virtual method. The implementation at 0x2204340 calls 0x107680. Together they set bits 0x02 and 0x04 at +5.
- 0x100370 builds the type table at 0xA1B9A20. The traversal at 0xFFBA0 sets a signed 16-bit index at +0, writes the descriptor into that slot and finishes the descendant count at +2. DSItemParameter has no derived types in this build. The cache passes at 0xFFC20 and 0xFFD40 update +5 again. All other header bytes and the pointer checks remain exact. The RTTI getter must point to this descriptor, and a completed index must resolve back to it.

### Offline results on 2026-12-27

Rebuilding tag `combat-gloves-v1.1.3` (16455b2) with MSVC reproduced the archived ASI hash `377546EBFF1C2C3B47152C4FF11CB486B28D87C6D9F5B5BC6F66B5A8858DC7DE`. The test reads the verified EXE as data, relocates the checked pointers into a private buffer and simulates registration. It never runs the game.

| Simulated descriptor | 1.1.3 | 1.1.4 |
| --- | --- | --- |
| Original disk state | Pass | Pass |
| Unassigned, flags 02 or 06 | Block | Pass |
| Valid index, flags 06, 16, 1E or 5E | Block | Pass |
| Wrong registry target, unexpected flags or changed lookup code | Block | Block |

MSVC and LLVM passed the synthetic tests for all 256 flag values in each index state, metadata and signature mutations, final-attempt recovery and persistent failure. The log tests cover recovery and a specific failure reason. Pickup tests passed at 8/10, 30/50, 16.5/27.25 and 100/100 m. No real mod combination has been tested with this build.

Run from the source directory with `$exe` set to the local game executable.

```powershell
python -B tools/validate_target.py $exe
.\scripts\package-release.ps1 -Toolchain MSVC
python -B tests/test_startup.py $exe
```

## Shared pickup ranges v1.1.3

On Steam build 1.10.89.0, the targeting query at RVA 0xFFCFEB reads the equipped glove's Params[6] and squares it for distance checks. The search at 0xEDC341 also reads this slot. Combat action 8 at RVA 0xE9E46B reads the same slot for cost. The private pickup array supplies the configured distance, and the existing glove cost hook supplies the original cost for that action.

The synthetic tests read INIs with 8/10, 30/50, 16.5/27.25 and 100/100 m. They check the distance on both glove types, original combat costs on both tiers, signature mismatch and resource reattachment.

The tester confirmed the 8/10 m fix before release. To repeat the distance check, set 8/10 and restart. On flat ground, try the same cargo at roughly 6, 9 and 13 m with each combat tier. At 6 m both should reach it, at 9 m only Level 2, and at 13 m neither. Repeat with the climbing tiers, check a combat attack and check cargo pickup from a vehicle.

## Production cleanup v1.1.2

- Automated MSVC build and synthetic tests passed on 2026-10-02, including the native catch regression tests and execution through the new seven-hook installer.
- The installer rejects a mismatched signature before any write, leaves a retired diagnostic site untouched, protects generated code as executable/read-only, and detects changes to a jump destination.
- Local Microsoft Defender scans found no threats in the exact ASI and ZIP listed in SHA256SUMS.txt. This does not establish a Nexus or multi-engine verdict.
- Pending manual restart test: Combat pickup from both truck sides and from the bike, on-foot cargo pickup, glove attacks, and Climbing Gloves tier switching. Earlier 1.1.1 confirmations below do not count as testing this new binary.

## Vehicle pickup fix v1.1.1

- 2026-10-02, live patch: user confirmed that both truck sides now stow cargo and that bike pickup also works.
- Trace: three right-hand catches reached state 3 / handler RVA 0x10293D0 and consumed the pending cargo instead of letting its timer expire.
- Automated regression: require a fresh pending cargo ID, free candidate/hand, inactive right action, Combat Gloves, and vehicle state. Check native fallback and read-only memory.
- Packaged-build restart check passed: v1.1.1 loaded, native right-catch trace reached three activations, and the user confirmed both vehicle sides stow correctly. Bike was confirmed in the preceding live session. On-foot pickup and glove attacks were not manually repeated for this update; historical tests below describe their original release versions.

This plan applies to `v1.0.0` with the default ranges of `30 m` for Level 1 and `50 m` for Level 2.

## Confirmed release behavior

The following behavior was confirmed in game before the v1.0.0 release:

| Equipment state | Observed result |
|---|---|
| Climbing Power Gloves Level 2 | Cargo can be picked up from a long distance. |
| Switch from Level 2 to Level 1 | Pickup range becomes noticeably shorter immediately. |
| No Climbing Power Gloves | Cargo requires the normal close pickup distance. |

This confirms tier separation and confirms that the ordinary no-glove pickup range is not globally increased.

## 1. Preconditions

1. Validate `DS2.exe` with `tools/validate_target.py`; every check must report `OK`.
2. Confirm the supported Steam build: `DS2.exe 1.10.89.0`, SHA-256 `BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B`.
3. Install the ASI and INI next to `DS2.exe`, then fully restart the game.
4. For diagnostics, start with `DebugLog=1` and verify that both glove resources are detected successfully.

## 2. Native baseline

1. Set `Enabled=0` and restart the game.
2. Test Level 1 around 6, 8, 10, and 15 m.
3. Test Level 2 around 8, 10, 12, and 15 m.
4. Expected result: approximately `8 m` for Level 1 and `10 m` for Level 2. Record any variation caused by cargo size or player position.

## 3. Tier separation with default values

1. Set `Enabled=1`, Level 1 to `30`, and Level 2 to `50`, then restart the game.
2. Test Level 1 at approximately 10, 20, 29, 31, and 40 m.
3. Expected result: pickup works to approximately 30 m; 31 and 40 m remain outside the configured range.
4. Test Level 2 at approximately 12, 30, 49, 51, and 60 m.
5. Expected result: pickup works to approximately 50 m; 51 and 60 m remain outside the configured range.
6. Equip Level 1 again and confirm that it does not inherit the 50 m Level 2 range.
7. Remove the gloves and confirm that normal close-range pickup is restored.

The qualitative Level 2, Level 1, and no-glove separation in steps 4 through 7 has already been confirmed. Exact distance-boundary measurements remain useful for regression testing.

## 4. Scope and gameplay regression

- Test without Climbing Power Gloves and with other glove types; normal hand pickup must not be extended.
- Test one cargo item, several nearby items, and items of different sizes.
- Test height differences, slopes, obstacles, and targets outside the view direction; native restrictions should remain in effect.
- Test pickup on foot and from the Pickup Off-Roader.
- Check the Sticky Gun and Sticky Cannon; their range and behavior must remain unchanged.
- Play normally for several minutes and watch for incorrect targets, animation problems, cargo teleport issues, stutter, or crashes.

## 5. Persistence regression

These checks are still recommended even though the core tier behavior is confirmed:

- Save and reload while either glove tier is equipped.
- Change areas and return.
- Sleep, fast travel, or use another normal transition that reloads gameplay resources.
- Repeatedly switch between Level 1, Level 2, and no gloves after each transition.
- Confirm after every transition that Level 2 remains longest, Level 1 remains shorter, and no gloves remain close-range only.

## 6. Configuration and fail-safe behavior

- Set both values to the same range, for example `30/30`; both tiers should then have equal reach.
- Test the native lower bounds `8/10` and the upper bounds `100/100`.
- Test invalid input: Level 1 below 8, Level 2 below 10, either value above 100, or Level 2 below Level 1. The mod must abort safely and log the reason.
- `Enabled=0` must leave both native resource values untouched.
- The patch must remain inactive on an unsupported or modified executable.

## 7. Issue report checklist

Include the following with any reproducible issue:

- Game version and EXE hash
- Complete INI configuration
- Equipped glove tier
- Approximate distance and cargo type
- Whether the player was on foot or in a vehicle
- Relevant excerpt from `ds2_climbing_gloves_range.log`
- Short reproduction steps and, if practical, a screenshot or video

## v1.1.0 Combat Power Gloves regression

- Equip Combat Power Gloves and confirm remote cargo prompt beyond normal hand range.
- Execute remote pickup and confirm no crash.
- Confirm normal strike/attack still works.
- Switch back to Climbing Power Gloves and confirm their remote pickup still works.
- Set EnableCargoPickup=0, restart, and confirm Combat remote pickup is disabled.
