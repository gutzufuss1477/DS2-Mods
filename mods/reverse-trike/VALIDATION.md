# Reverse Trike 0.9.0 beta | Validation

Test target: DEATH STRANDING 2: ON THE BEACH, Steam PC 1.10.89.0 on Windows x64.

## Release files

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `ReverseTrike-0.9.0-beta.zip` | 29558741 | `74c6379ce92324405dd700a67e672b8d073be96e025d13adfff462f6a898b129` |
| `ReverseTrike.asi` | 36764160 | `0ce31bdfe4b4bb9a30322a8fe1b54e5da3b6a04986f2f1640d0c57efd6b459e5` |

The release ASI matches the installed playtest binary and the original portable build byte for byte. The public ZIP also contains a bilingual README and the MinHook license under `Docs/ReverseTrike/`. Archive integrity and all three extracted files were checked. Only the ASI goes next to DS2.exe.

## In-game checks

- The garage offered a separate Reverse Trike. The playtester confirmed fabrication and the final notification. Both motorcycles appeared side by side.
- The rider carried his pack. The side racks accepted cargo. The pickup retained its own driving pose during testing.
- The playtester stored and retrieved the add-on in the garage, saved and loaded. The session log also showed the cache check and vehicle association events.

## Offline checks on the same binary

- Four concurrent first readers built the four cache files. The warm run reused all four. A deliberately altered cache file triggered a single-file repair. All four outputs matched the reference files. A mismatched input was rejected.
- The offline host checked eight DirectStorage and four Win32 reads. It also checked both vehicle orders and 210 animation decisions covering the trike, stock bike and truck.
- Garage checks covered locks, material states, adjacent vehicle selections, the confirmation and completion dialogs, reloads, slot reuse, and ambiguous or broken identity data.

## Limits

These are observations on the target build. Coverage does not extend to every mission, loadout, game language or mod combination. Removal with a fully loaded trike, moving to a different PC, and future game updates need separate testing. Keep a separate save and a copy of the matching local instances file.
