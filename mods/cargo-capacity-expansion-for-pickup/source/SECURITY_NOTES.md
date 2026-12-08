# Runtime behavior — 1.1.0

This is an in-process ASI for DS2. No networking, registry writes, cross-process
memory access or telemetry are used.

The worker reads the adjacent INI, validates PE/x64 bounds and all requested
original instructions, prepares nearby code caves and marks them RX, rechecks
the sites, then applies four pack-area patches, three item-limit hooks (when
the target exceeds 160), two optional rear-display hooks and two optional menu-display hooks as one
coordinated set.
No new patch is applied when preflight fails. A write error attempts rollback
including the failing site. A cave is never freed if rollback leaves uncertain
live jumps. Status reports failures explicitly.

Item hooks only expand the known 160-item limit for owner kind 6 and main slot 0.
They cover initialization, cloning and updates under the game's existing lock.
Other limits are preserved. Display hooks read current slot+0x24/+0x26 and
+0x36/+0x37. They alter temporary display registers, never cargo state.
The red/full display combines the existing packing flag with the item-count
comparison. Other owners and slots use their original display inputs.

There are no per-hook allocations or calls. Temporary registers and flags are
preserved except the native outputs of the replaced instructions. Startup code
patching follows the existing ASI loader lifecycle; no live hot reload is offered.
Configuration changes require a complete game restart.

MSVC builds use conventional DLL startup, static CRT, GS, CFG, ASLR, NX and
high-entropy ASLR. LLVM fallback retains the documented minimal CRT-free build.
The public binary is unsigned. Gameplay validation is bounded as documented in VALIDATION.md.

Menu hooks adjust display registers only. The common renderer checks statistics
owner kind 6 and denominator 160; the list hook additionally checks main slot 0
and a non-null owner. Signed/special native values are preserved. They do not
write statistics, slot limits or cargo counters. Status includes the process ID.
