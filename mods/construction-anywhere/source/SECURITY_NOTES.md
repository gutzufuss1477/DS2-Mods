# Construction Anywhere 1.1.0

- Runtime target gating by PE timestamp, image size, and exact signatures at every enabled patch site; the offline validator additionally checks the full executable SHA-256.
- Exact 20-byte signature validation at every enabled RVA.
- Fail-closed behavior: all enabled sites are preflighted before the first write.
- One-byte writes only; no on-disk executable modification.
- Instruction-cache flush and full 20-byte read-back after each write.
- Page protection restoration and multi-site rollback on any write failure.
- A fully identical selected patch is accepted and never claimed for rollback. A partial match aborts the transaction. The three adjacent cell result edits share a single signature.
- The optional `PermittedArea` whitelist bypass is disabled by default.

The mod changes the running game's placement checks. It never writes to the executable or save files. The game can still save newly placed structures. Use a backed-up save for an offline first test, especially near story geometry.

## Terrain checks on Steam PC 1.10.89.0

SkrrrChen's [Remove Steep Slope Check](https://www.nexusmods.com/deathstranding2onthebeach/mods/139) and [Less Obstacle Collisions](https://www.nexusmods.com/deathstranding2onthebeach/mods/121) inspired this update. Both archives were inspected offline. Neither ASI was run or included. The first mod identifies the invalidation stores at RVAs `0x133E31E` and `0x133773B`. The second returns success for the entire cell evaluator. Construction Anywhere keeps the evaluator and handles its slope and obstacle results individually.

| Game code | Edit and retained behavior |
|---|---|
| `CheckGround` | Jump at `0x133E2DC` to `0x133E32C` before recording the slope reason. Continue the sample loop. |
| `CheckCollisionPlayerToFacility` | Jump at `0x13376EF` to `0x1337749` before recording the obstacle. Keep cleanup. |
| `AroundOutTransform` | At `0x1331E70` compare the sampled height difference with itself. The existing JBE takes the ordinary alignment path at `0x1331F52`. The no-sample path at `0x1331E51` is unchanged. |
| Cell evaluator at `0x132C390` | Map selected immediate results to `0x3B`. Slope is `0x2E` at `0x132C7A4`. Obstacle is `0x2A` at `0x132C5AE`, `0x132C79F` and `0x132C7AE`. Other results and output arguments are preserved. |

Chiral Framework 1.0.0 for 1.10.89.0 lists the corresponding HUD reasons in `SDK/reference/classes.txt` lines 31682 and 31685. Lines 31686–31687 list ground contact and unstable contact separately. HUD field offsets are not code addresses. The game uses a reason flag array at context offset `0x4F8`. The cell callers compare AL with `0x3B`. A failure sets the indexed flag and clears validity at `0xA8`. The direct rejection blocks set `0x522` for obstacles and `0x526` for slopes.

REA identified both supplied ZIPs and the local x64 PE. Ghidra and offline PE inspection confirmed the branches and the construction vtable slots at RVAs `0x32953F8`, `0x3294A70` and `0x3295438`. The validator checks the reference build digest and uniqueness of each 20-byte signature. All addresses above are relative to the executable image.

## Reproducing the checks

From `source` on Windows x64 with Python 3.10+, LLVM and the Python capstone package, run the following commands. Supply the local executable path in `$exe`.

```powershell
python tools/validate_target.py $exe
python tests/test_runtime.py
python tests/test_terrain.py $exe
./scripts/package-release.ps1
```

The native fixture runs the production worker on synthetic data using Windows INI parsing and simulated protection and flush calls. The terrain test disassembles copies of the relevant instructions. Neither test starts DS2. They cannot establish final placement or collision behavior in game.
