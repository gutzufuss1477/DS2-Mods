# Catapult Pod Range 1.2.0 checks

## In game

The author tested the Steam PC build 1.10.89.0 on 25 December 2026 with `RangeMeters=1300`. Both profiles ran in the same game session.

| Flight | Aim panel | Largest sampled horizontal distance from the launcher | Outcome |
| --- | ---: | ---: | --- |
| Six packages, no passenger | 600 m boundary | 584.7 m | The player confirmed the cargo was retained. |
| Sam with chute steering | 1,315.8 m estimate | 1,154.8 m | Direct steering was recorded during both flight stages. |
| Sam, full power at 31.5°, late chute | 1,315.7 m estimate | 1,302.8 m | The map showed 1,302 m after landing. |

The peak is sampled while the pod is linked to the launcher. It can differ from the final map distance. Package counts were six at launch and after five seconds. The link later stopped reporting counts, so the retention check also relies on the player's observation.

A full 256-point curve triggered the level-ground estimate in game. The development HUD in two of the screenshots predates the revised boundary marker. No claim is made about every location, the exact distance at which the game unloads cargo, or a guaranteed safe distance.

## Offline

Both CTest suites passed. Checks include all 1,151 accepted integer settings, loader compatibility, profile switching, validation of the supported executable, conflicting resources, control response, window behavior and 100 simulated cargo launches at 30–240 Hz. At 1,500 m the level-ground simulation reached approximately 1,500 m. That setting has not been verified in game.

A synthetic trajectory test used a 21.3° launch at 137.7 m/s. The shorter path ended at 967.1 m. The full sample buffer ended at 1,480.9 m without a confirmed impact. The HUD displayed a 971.9 m level-ground estimate for that case.

## Release files

The packaged ASI matches the copy used for the in-game tests. The archive includes the default 600 m INI and English and German guides. It excludes the loader, game assets, local settings, logs and save data.

| File | SHA-256 |
| --- | --- |
| `DS2_Catapult_Pod_Range_v1.2.0.zip` | `f1d71013f50d6b3621b2b23bacda6e52096d5b8a9aba7724e6fe109d2fce9ba6` |
| `ds2_catapult_pod_range.asi` | `aedcf0d71f0835d81babb0600002a2cee1c1ecd8422e4cec0210bed6ef301ffd` |

The ZIP checksum identifies the prepared archive. A local rebuild can produce different archive metadata.
