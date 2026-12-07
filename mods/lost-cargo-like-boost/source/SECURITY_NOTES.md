# Security notes

This ASI is an in-process DS2 plugin. It checks the executable timestamp and image size before enabling.

The v1.1.2 implementation uses hardware execute breakpoints plus a vectored exception handler on two validated paths:

1. The Lost Cargo Like writer at `DS2.exe+0x1E1335D` with validated caller `DS2.exe+0x1E14C74`.
2. The Connection update path located at runtime through the validated instruction signature used by the connection-level update.

The Like hook requires the validated caller, `RBX > 1`, `R8 == 0`, readable record data, arithmetic bounds, and consecutive components correlated to the same Reward entry and Cargo source. A traced Standard Order used separate Reward entries and is therefore excluded.

After the Like bonus is armed, Connection synchronization is allowed only when the same thread reaches the matching Connection record, the Like record is exactly `ConnectionRecord + 0x18`, and the boosted visible total confirms the bonus write. The configured amount is added exactly once to the current Connection Points. Matched, stale, or conflicting transaction state is cleared so one unusual reward cannot disable later bonuses.

The plugin does not directly write the star level and does not force level 5. DS2 continues through its own Connection update logic after the point synchronization.

Version 1.1.2 fixes the 16-byte alignment of the Windows x64 `CONTEXT` structure.
The previously bundled binary passed a misaligned stack buffer to `GetThreadContext`,
which failed with error 998 and left its breakpoints inactive in the reproduced test.
Breakpoint handling now uses the per-context Resume Flag instead of a shared
single-step owner. Thread setup checks suspension failures and refuses to replace
foreign active DR0/DR1 slots. Cleanup preserves breakpoints owned by other code.

The release is built with the standard static Windows CRT, ASLR, NX, stack cookies
and Control Flow Guard through `tools/native/build_suite.py` at the repository root.
Its isolated tests verify thread setup, reward synchronization and 2,000 actual
breakpoint hits across two threads. Those tests do not replace a complete in-game
delivery test of this exact binary.

The ASI does not edit save files directly, use networking, or modify the registry. It is build-guarded to the validated executable. Revalidate after a DS2 game update before publishing or using the mod on the new build.
