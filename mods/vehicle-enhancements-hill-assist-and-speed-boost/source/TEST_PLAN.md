# Truck Cargo Protection in Vehicle Enhancements 2.1.0

Target is Steam PC 1.10.89.0. REA identified the installed x64 PE and its
SHA-256 matched the DS2.exe used by the Ghidra project.

`bf3d1c665545930bc850d8f5df486f7395885bb729d4fd408fdb03390de0765b`

## Evidence on this build

Chiral 1.0.0, `SDK/reference/classes.txt` lines 42594, 42653–42658 and
42875–42877 describe the fall scale, height limits and wall impact curve.
Lines 15588–15591 distinguish the two durability values. Line 45427 assigns
carrier 6 to Truck, 5 to Bike and 1 to Player. The separate slot enum on
line 45435 assigns 6 to RightWaist.

All addresses below are RVAs. Static disassembly and Ghidra show the following.

| Source | Path to the per-item damage routine |
| --- | --- |
| Impact | `1F1EA50` uses `1F1E9D0` to read the speed curve at +158/+160. The call at `1F1F2B2` reaches `119AC70` and then `12333F0`. |
| Landing | `1F1F790` reads +B4/+B8 and +BC/+C0 and the shared scale at +90. The fragile and ordinary routes call `119AD60` and `119AE60`. Both call `12333F0`. |
| Carrier | `1233469` reads the slot from item +98. The slot's +8 points to a carrier. Byte +10 goes into R13B. A missing slot leaves R13B zero. R12B holds the slot type. |
| Durability | The handler reads the case and contents at +84/+88 and writes them at `1234CF1` and `123508B`. |

With protection enabled the check at `1233560` takes the existing exit
at `1235D89` for Truck, before either damage write. Other carriers retain
the checks of flag bits 1 and 20. The game re-reads the carrier on each
event. No item identities or durability snapshots are cached. The check
uses the item's direct carrier. Special scripted events outside this handler
and items ejected before damage are outside this verification.

## Offline results

- MSVC x64 Release build passed. The ASI imports only KERNEL32.dll.
- Existing physics tests, guarded RTTI callback and 20 load/unload cycles passed.
- The compiled switch accepted the supplied INI and rejected missing, disabled
  and invalid settings. Changed code, mismatched build and wrong page protection
  were refused. The test verified page restoration and no edits outside the site.
- Emulating the original and modified lookup and branch blocks produced the
  expected exits in 2,088 paired cases. These cover all byte values, eight
  flag combinations and a sequence of transfers, including a missing slot.
  The test skips unrelated game-state checks and does not simulate driving.
- The main ZIP contains just the ASI and three INIs. Its files match the
  release build and configuration. All eight module combinations passed,
  including no INIs, cargo alone and all modules together. Custom grip,
  normal speed and boost settings survived switching protection off.
- The executable code section and all three default INIs are byte-identical
  to the published 2.1.0-test1 installer. See [release verification](RELEASE_VERIFICATION.md).

## In-game regression check

The author reported positive feedback on the test release. No separate
driving session was performed for this repackaging.

Use a truck and the same terminal ramp that previously caused damage.
Check for `Truck Cargo Protection: ACTIVE` in the current startup log.
Note the case and contents percentages of loaded items, including one
previously damaged item if available. Drive the ramp at the usual modded
speed. Both readings should be unchanged while the cargo stays loaded.
Report the before/after values and the log if a percentage changes.
