# Construction Anywhere 1.1.0

Place a generator beside a timefall shelter, build in tested facility no-build zones and give PCC structures more room on steep or uneven ground. You can adjust each placement rule separately.

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/69?tab=files&file_id=688) · [Playable ZIP on GitHub](https://github.com/gutzufuss1477/DS2-Mods/releases/download/construction-anywhere-v1.1.0/DS2_Construction_Anywhere_v1.1.0.zip) · [Deutsch](#deutsch)

## What inspired 1.1.0

Thanks to **SkrrrChen** for [Less Obstacle Collisions](https://www.nexusmods.com/deathstranding2onthebeach/mods/121) and [Remove Steep Slope Check](https://www.nexusmods.com/deathstranding2onthebeach/mods/139). Those two mods gave us the idea to extend Construction Anywhere to steep slopes and uneven ground. Construction Anywhere implements these options directly. Neither standalone mod is required.

## Install or update

1. Back up your save and close DS2. This build targets **Steam PC 1.10.89.0 on Windows x64**. Keep your working x64 ASI loader or follow the [Ultimate ASI Loader instructions](https://github.com/ThirteenAG/Ultimate-ASI-Loader). The loader is separate.
2. Extract `ds2_construction_anywhere.asi` and `ds2_construction_anywhere.ini` next to `DS2.exe`. If you customized the previous INI, replace only the ASI. Missing keys use the defaults below.
3. Keep one copy of Construction Anywhere. Disable `ds2_no_slope_check.asi` and `ds2_nocellcheck.asi` if you have them installed. Their placement changes overlap with this version.
4. Restart DS2 after editing the INI. To uninstall, close the game and remove the two Construction Anywhere files. Keep the shared loader. Structures you already built can remain in your save.

## Settings

Edit the `[ConstructionAnywhere]` section of `ds2_construction_anywhere.ini`. The first three options are new in 1.1.0. Set all three to `0` to keep the 1.0.0 placement rules.

| Option | Default | Effect |
|---|---|---|
| `AllowSteepSlopes` | 1 | Skips the steep slope rejection. |
| `AllowUnevenGround` | 1 | Allows larger height differences across the base of a structure. |
| `RemoveObstacleCheck` | 1 | Ignores selected obstacle hits. Set to 0 to keep obstacle checks on slopes. |
| `RemoveProximityLimit` | 1 | Allows closer spacing between structures. |
| `AllowRestrictedAreas` | 1 | Allows ordinary PCC structures in tested facility no-build zones. |
| `IgnorePermittedAreaWhitelist` | 0 | Setting this to 1 can affect mission-specific build areas. Experimental. |
| `DebugLog` | 0 | Set to 1 for a startup log beside the ASI. |
| `Enabled` | 1 | Set to 0 to turn off the entire mod. |

## Limits and testing

The ground keeps its shape. On extreme slopes, parts of a structure may float or sink into the ground. Other ground contact, material, road, network and special monorail checks can still reject a location.

All 64 combinations of the six placement options passed offline tests. **In-game confirmation of the new options is pending.** Try a backed-up save offline. If placement still fails, report the structure, location, INI settings and warning you saw.

## Deutsch

**Neu in 1.1.0** sind drei getrennte Optionen für steile Hänge, Höhenunterschiede unter einem Bauwerk und einzelne Hindernisse. Die Idee dafür kam uns durch die beiden oben verlinkten Mods von **SkrrrChen**. Vielen Dank dafür!

Schließe das Spiel und sichere deinen Spielstand. Kopiere ASI und INI neben `DS2.exe`. Wenn du bereits eine angepasste INI hast, ersetze nur die ASI. Den vorhandenen x64-ASI-Loader kannst du behalten. Deaktiviere die beiden Einzelmods, da sie dieselben Platzierungsregeln betreffen.

Auch mit einer älteren INI sind alle drei neuen Optionen aktiv. Möchtest du am Hang bauen und die Hindernisprüfung behalten, ergänze `RemoveObstacleCheck=0` im Abschnitt `[ConstructionAnywhere]`. Für die bisherigen Regeln setze zusätzlich `AllowSteepSlopes=0` und `AllowUnevenGround=0`. Starte das Spiel nach jeder Änderung neu.

Auf sehr steilem Gelände können Gebäudeteile schweben oder im Boden versinken. Die Offline-Tests sind bestanden. Die Prüfung im Spiel steht noch aus.

## Source and credits

See the [build and verification notes](source/SECURITY_NOTES.md) and [version record](nexus.json). The release ZIP contains only the ASI and INI.

Thanks to ShadelessFox for Odradek and the DS2 RTTI tools, and to everyone who tested earlier versions. OpenAI Codex assisted with code, tests and documentation for 1.1.0.
