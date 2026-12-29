# Extended Garage 1.0.0

Tested on Windows x64 against the Steam PC release of DEATH STRANDING 2: ON THE BEACH, build 1.10.89.0.

| File | Size in bytes | SHA-256 |
| --- | ---: | --- |
| `ExtendedGarage-1.0.0.zip` | 52,670,632 | `4d479cdfca845f6900317f63963786abc8706979a7e2de2b80a096ed9bf7db4a` |
| `ReverseTrike.asi` | 65,427,968 | `8e22f27666c9b5980a05d0727fac88537deb44eb99c75107962aa53205ca5fde` |

## In-game observations

The author tested the development builds with the stock vehicles and the added vehicles. The original Reverse Trike was stored, retrieved, saved and reloaded. The author drove the Transporter with cargo and the Roadster, and confirmed the corrected preview, seated rest pose and steering in Test 10. The final 1.0.0 build reuses the verified Test 10 vehicle cache and adds localized menu strings. The final binary has been checked offline. It has not had a separate playthrough.

## Release checks

- Rebuilt the private cache starting with a copy of the 0.9 vehicle records. Confirmed the ten existing identifiers had no variant conflicts. Checked a warm cache, a deliberately truncated file, an incompatible base and concurrent first reads.
- Reused the Test 10 cache without rebuilding any of its four files. Compared all four hashes. Checked eight DirectStorage and four Win32 reads in the offline host.
- Simulated the three added garage entries, material checks, preview assets, purchase, garage retrieval, reload, stock vehicle isolation, ambiguous records and slot reuse.
- Exercised German and English receipts and details for all three vehicles. Checked English fallback with missing, unreadable and unsupported language values.
- Exercised the cargo layouts with small parcels, mixed loads and XL parcels. Both the Transporter and Roadster accepted eight XL cases and rejected a ninth in the empty-rack simulation. Parcel combinations and locked slots affect available space.
- Replayed 147 parked poses across 49 steering angles and 291 steering updates on reused poses. Checked separate wheel and fender geometry across five levels of detail.
- Checked ZIP integrity and compared every packaged file with its input. Only the ASI, bilingual instructions and MinHook license ship in the ZIP.

## Limits

Removal with loaded vehicles, every language in game, other builds and combinations with other vehicle or archive mods have not been verified. Empty the added vehicles and save separately before uninstalling. The mod does not reproduce every DS1 handling, animation or cargo behavior. Some prompts can retain the DS2 base vehicle name.
