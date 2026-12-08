# Validation - 1.1.0 / Nexus V4

Supported Steam DS2.exe: 1.10.89.0, SHA-256
BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B.

## In-game observations, 8 December 2026

The user loaded 303 S packages with CapacityUnits=480 and MaxCargoItems=480.
The first build showed seven white rear segments but the old 189% menu value.
The menu update then showed 63% and a matching circle, with the same seven rear
segments. The user accepted that result and requested publication.

Release 1.1.0 changes only version metadata and status text from 1.1.0-test.2;
all item, rear-light and menu-hook implementations are identical. Nexus uses
file version 4 to continue the existing V1/V2/V3 public release sequence.

These observations do not establish the 480/481-package boundary, mixed-size
packing or save/reload above 160 pieces. Those cases remain open for this update.
TEST_PLAN.md is a plan, not evidence that every listed test was performed.
TEST_REAR_INDICATORS.md records earlier V3 tests and is not validation of the
new package-count behavior.

## Local verification

All eleven original instruction anchors match the installed supported EXE.
MSVC x64 build and native synthetic hook execution pass (3,647,805 checks).
The tests cover all 21 size capacities (160..480), item initialization/copy/set,
menu denominators and transfer-preview inputs, both rear-display outputs,
red/full logic, other owners/slots, null owner handling, signed/special limits,
register/flags/stack preservation, and unchanged source data.
Eleven preflight mismatches and 22 injected write failures verify coordinated
rollback. Synthetic tests do not launch or control the game.

The public ASI uses ASLR, high-entropy ASLR, NX and CFG, with no writable and
executable PE sections. Generated caves transition from RW to RX. It is unsigned.
Payload hashes are recorded in SHA256SUMS.txt and the release manifest.

## Evidence locations

- Item initialization: VA 0x14118623F; copy: 0x141195D16; setter: 0x141197A08.
- Existing count check: 0x1412379BB..0x141237A35; packing checks stay intact.
- Rear display sites: 0x141F9369A and 0x141F93792.
- Common menu denominator: 0x141559D73 in FUN_141559C40, covering the percentage,
  circular gauge and signed loading/unloading preview. Only stats owner kind 6
  with denominator 160 is adjusted in a register; no statistics are written.
- Vehicle-list inputs: 0x14156A17C, limited to Pickup owner kind 6, main slot 0
  and native denominator 160. Other values pass through unchanged.
- Image base: 0x140000000. PROCESS_ID in status identifies the writing instance.
