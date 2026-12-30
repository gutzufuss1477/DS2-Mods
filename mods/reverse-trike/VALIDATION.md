# Extended Garage 1.0.1

Steam PC 1.10.89.0 · Windows x64

| File | Size in bytes | SHA-256 |
| --- | ---: | --- |
| `ExtendedGarage-1.0.1.zip` | 54,049,933 | `c8ff8e0f1c84a5542464cd5ca5140c63cf199a71bc2ee6d4787e43f26b448fe3` |
| `ReverseTrike.asi` | 65,441,280 | `bbfb362a557e3bc4b7607894352bc68d0033773e544170d045b9e813f1d2dfc8` |

## Offline checks

- Reproduced the invalid model references caused by combining a Crafting index with the previous Garage link table. Verified that the combined table resolves the expected mesh entries for the Story Coffin Board.
- Compared all 79,323 group records in each of six supported data layouts. Checked the six Extended Garage groups, the existing Crafting links and the optional ATLAS data layouts.
- Exercised both simulated load orders using Crafting & Equipment Overhaul 1.10.2's original file-open handlers with prepared inputs. Tested Win32, DirectStorage and concurrent first reads.
- Tested Garage alone, fresh and reused caches, recovery from a corrupted cache file and switching between single and combined setups. Missing, inconsistent and damaged inputs left the previous file handler in place.
- Verified the packaged ASI against the tested binary. The archive also contains the English and German instructions and the MinHook license.

## Test limits

These checks ran outside the game. The combined setup still needs an in-game launch and a check of the three garage vehicles and Story Coffin Board. Crafting & Equipment Overhaul was not changed. Other mods that redirect the same files may conflict.
