# Validation and implementation

Target: DS2.exe 1.10.89.0, SHA-256
`BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B`.
Status: **1.0.0 release checks passed; user-confirmed visuals in backpack
customization and gameplay with High Density Backpack Clean 1.1.0**.

## In-game evidence (2026-12-09)

The tester supplied a customization screenshot showing three installed modules
(grenade pouch, stabilizer level 3, extra battery level 4) and the bare backpack,
and confirmed that hiding also worked in gameplay. The screenshot has no equipped
charms, so it does not validate charm appearance. The local log records
`PATCH_APPLIED` and reached paths for gameplay, equipment preview, two local
backpack contexts and the chiral crystal container. Those log markers establish
execution, not separate visual confirmation of every object or preview context.

The tested ASI was `0.1.0-test.1`, SHA-256
`BC4C4DA88E5634CC3C0213E0CD90097A7F7FD5A9EDCB71E4B394A836020E50DA`.
Version 1.0.0 changes only the log version label and release documentation/package
metadata; its hook and hiding logic are unchanged. The automated checks below
were repeated for the release binary.

Classic Overlap, every module/charm variant, disable/restart restoration,
cutscenes, detached crystal actions, bonus magnitudes and save-switch behavior
have not been separately validated in game.

## Native evidence

- `B3B170` updates the native backpack info. Every return uses the common
  epilogue at `B3DC18`. At exit RDI is info, or info+5450 after the two-charm
  customization outline loop. All native RDI writes are audited in the verifier.
  **Do not use RSP+70:** the initial argument spill is later reused by native
  inventory-vector helpers. The adapter resolves RDI against live local info
  addresses before dereferencing either candidate.
- The sole modified instruction is the five-byte call at `B3DC22`. It originally
  calls `2AC7EA0` (`__security_check_cookie`). The adapter calls that original
  function first, preserves its volatile register outputs, then passes the RDI
  cursor to rendering postprocessing. Caller frame size is `288`; adapter
  frame is `D8`, with valid Windows x64 unwind metadata. The original function's
  partial epilogues have chained unwind records; the verifier follows them to
  `B3B170` rather than assuming a single `.pdata` range.
- An aligned 64-bit compare-exchange at `B3DC20` updates only the call
  displacement. Surrounding bytes and the E8 opcode are unchanged. The relay is
  complete and executable before publication. Original target and relay remain
  valid for concurrent callers. The ASI is pinned; live unload is unsupported.
- No hook/guard intersects the 63 main-mod patch windows. The main mod's guards
  also do not inspect this new patch. This supports either startup order with
  Clean and Classic Overlap without rebuilding either main ASI.
- Module entities: `info+45F8+slot*60`, native records at `info+45B0+slot*60`.
  Physical charm entities: `info+5440` and `info+5448`. Logical equipment fields
  are read only. Uninstalled placement preview `info+5288` is not targeted.
- `DSBackpackComponentResource.ChiralCylinderEntity` is resource offset `28`.
  `F36130` loads it (`F36254`), creates the entity (`F362FD`) and stores it at
  component offset `2B8` (`F364B2`). The component must belong to info's weak
  owner and satisfy `component+360 == info`. This is checked afresh each update.
- Entity children use `+88`, sibling `+90`, parent `+80`. A bounded local visited
  set handles container submodels and rejects cycles/foreign child links.
- Models use count `+50`, nodes `+58`, node stride `30`, mesh `+28`, owner `+8`
  and owner renderer `+C8`. `22A8D0(renderer,index,0)` hides render output;
  `33B480(model,0)` disables model shadows. Visibility flags `node+2C/+2D`,
  inventory, entity activation, resources and save fields are not modified.
- Local contexts use the same three manager slots, live equipment-preview
  resolver and fresh-save gameplay resolver as the established main mod.
  Unrelated/NPC contexts are rejected, and no actor/model pointer survives a call.
- 24 executable/data guards check the above assumptions. Only immutable RTTI
  size/alignment fields are guarded: type-range IDs assigned during game startup
  must not be compared to their on-disk initial bytes.

Evidence was cross-checked using Ghidra 12.2 / Ghidra MCP 7.1.0, the local type
schema and Capstone against the exact on-disk EXE. Larger local decompilations
are kept in the workspace analysis folder, outside this source package.

## Automated checks

- LLVM `/W4 /WX` compilation and linking without an external CRT.
- Exact executable hash, 24 guard windows, original call destination and complete
  instruction boundaries. No branch targets the replaced call's interior.
- Nonintersection with all 63 main-mod patch windows and baseline guard ranges.
- Synthetic execution of the actual native prologue/common epilogue through the
  installed near relay. Validates stack alignment, cookie check input, both RDI
  exit states with the reused RSP+70 spill deliberately poisoned, native
  return-register preservation, enabled/disabled behavior and
  atomic patch/rollback refusal for a conflicting owner.
- All 30 module slots, two physical charms, crystal root and child models;
  repeated visibility restoration by a simulated native/main-mod pass followed
  by add-on suppression. Complete info-buffer comparison confirms no logical
  equipment writes. Uninstalled previews and unrelated objects remain visible.
- All five contexts, alternating gameplay/preview, preview teardown, fresh-save
  fallback, wrong player type, missing owners, removed entities, incomplete model
  nodes, count bounds, cycle/foreign child links and exact cylinder-owner checks.
- Real Windows INI parsing: enabled, disabled, missing file/key, invalid value
  and truncated value. Invalid values leave the add-on inactive.
- Binary PE64/import/unwind inspection and archive/hash verification.

Automated checks alone do not prove final frame visibility or gameplay bonus
magnitudes. The add-on and Clean 1.1.0 were installed for the authorized visual
test described above. The EXE and saves were not modified by the installation.
Both bundled READMEs include additional checks for other equipment/setups.

## Deliberate scope

One startup-only INI switch controls modules, native charms and the attached
crystal container together. The backpack, cargo and protective cover remain
outside this feature. A detached crystal used by a separate action/cutscene is
not identified by this backpack ownership path; that behavior is unverified.
The bounded traversal handles up to 128 entities per attachment. Logs report
reached render paths and do not claim a visually confirmed result.
