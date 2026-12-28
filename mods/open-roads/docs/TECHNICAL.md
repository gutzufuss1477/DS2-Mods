# Open Roads technical notes

## Target and scope

Steam PC 1.10.89.0, x64. The plugin verifies the executable using Windows CNG SHA-256, then checks the mapped image, function entries, level store and five local byte sequences. The release uses the same gameplay-facing code as the tested 0.1.0 build. There are no resource replacements, network hooks, polling loops or additional plugin dependencies.

Chiral Framework 1.0.0 for this build lists the separate DSRoad mesh, submesh and collision resources in `SDK/reference/classes.txt`, lines 26253–26266. Lines 26340–26345 describe DSRoadJunction. The corresponding RTTI records in Ghidra at 0x1444B90B0 and 0x1444B9840 report sizes of 0x6D0 and 0x330. REA identified the installed PE and its hash matched the Ghidra input.

Odradek identified 142 road objects, of which 58 have base meshes and 57 also have submeshes. The 1,121 paired submesh bounds reach 2.02–7.25 metres above their corresponding base mesh bounds. All four junction objects reference the same overhead resource, with a local height range of 4.55–7.27 metres. These observations informed the choice of visual paths. No extracted game resources are distributed.

## Code paths

All offsets below are RVAs for this executable only. Ghidra used image base 0x140000000. At 0x1F12F90 the engine constructs separate instance lists for base meshes, submeshes and collision. At 0x1F19030 the junction submesh at +0xF8 supplies the instance at +0x130.

| Byte RVA | Change | Effect |
|---|---|---|
| `0x1F14A68` | 02 → 03 | Take the lower-level submesh visibility path at level 2. |
| `0x1F162A2` | 02 → 03 | Keep the second material value at its lower-level value on a visibility refresh. |
| `0x1F1691B` | 02 → 03 | Adjust the shared threshold for the material values at +0x550 and +0x554. EDX retains the real level. |
| `0x1F19B59` | FD → FF | Keep the local junction material flag clear while inspecting connected roads. |
| `0x1F1A08A` | 74 → EB | Use the existing hide path for the junction submesh. |

The caller at 0x1ED5D90 still passes the actual level to 0x1F16910. The comparison and store at 0x1F16980 and 0x1F16988 retain that value. The road and junction material functions at 0x1F16BA0 and 0x1F1B530 bind the same two parameters. The plugin leaves the construction animation, street lights, collision lists and map code untouched.

## Startup and rollback

The loader entry point and process attach share one initialization guard. A worker reads the INI, verifies the executable and obtains access to all five sites before writing. Each byte is changed with a compare-and-exchange. The plugin checks the result, flushes the instruction cache and restores page protections. If a write, verification or flush fails, it attempts to roll back its edits in reverse order. A cleanup failure produces an ERROR log entry.

A new game build requires a new analysis. The supplied addresses and byte signatures only cover the executable listed in [VALIDATION.md](../VALIDATION.md).
