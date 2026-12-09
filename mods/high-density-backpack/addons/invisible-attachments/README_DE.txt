DS2 Backpack Visibility Add-on 1.0.0

Optionales Add-on fuer High Density Backpack (Normal oder Classic Overlap).
Download: https://www.nexusmods.com/deathstranding2onthebeach/mods/68?tab=files
Eine gemeinsame INI-Option blendet installierte Rucksackmodule, die beiden
sichtbaren Anhaenger und den Chiral-Kristallbehaelter samt Untermodellen aus.
Die sechs zusaetzlichen Anhaenger des Hauptmods sind bereits unsichtbar.
Ausruestungseintraege, Modulwirkungen, Anhaenger-Boni und Kristallbestand
werden vom Add-on nicht veraendert.

INSTALLATION
1. Spiel beenden.
2. DS2_BackpackVisibility.asi und DS2_BackpackVisibility.ini gemeinsam in den
   aktiven ASI-Loader-Ordner kopieren, normalerweise neben DS2.exe.
3. Die vorhandene High-Density-Backpack-ASI beibehalten. Dieses Add-on wird
   ZUSAETZLICH installiert. Weiterhin nur eine Version des Hauptmods verwenden.
4. Alte Versionen dieses Add-ons entfernen; nur eine BackpackVisibility-ASI laden.
5. Spiel starten. DS2_BackpackVisibility.log neben der Add-on-ASI kontrollieren.
   status=PATCH_APPLIED bestaetigt den installierten Hook.

EINSTELLUNG
Datei: DS2_BackpackVisibility.ini, immer im selben Ordner wie die Add-on-ASI.

[BackpackVisibility]
HideAttachmentsAndCrystalContainer=1

1 = Rucksackmodule, Anhaenger und Kristallbehaelter gemeinsam ausblenden.
0 = Add-on deaktivieren; es installiert dann keinen Hook.
Nach jeder Aenderung das Spiel neu starten. Nur 0 oder 1 sind gueltig.
Fehlende Datei/Option: Standard 1. Ungueltiger Wert: Add-on bleibt inaktiv.

UMFANG
Die lokale Rucksackdarstellung wird in Gameplay, Rucksackanpassung und
Fracht-/Ausruestungsansicht behandelt. Ein noch nicht installiertes Modul
bleibt als Platzierungsvorschau sichtbar. Das Add-on entfernt keine Objekte
aus Inventar oder Spielstand und erweitert selbst keine Modul-/Anhaengerlimits.
Der Rucksack selbst, Fracht, Schutzhuelle und sonstige Ausruestung gehoeren
nicht zum Ausblendumfang dieser Version.

DEINSTALLATION
Spiel beenden und nur DS2_BackpackVisibility.asi entfernen. INI und Log
koennen ebenfalls entfernt werden. Die Ausruestung muss dafuer nicht abgelegt
werden. Beim naechsten Start gilt wieder die Darstellung des Hauptmods/Spiels.
Fuer eine Entfernung des Hauptmods gelten weiterhin dessen eigene Hinweise.

KOMPATIBILITAET UND TESTSTATUS
Unterstuetzte EXE: DS2.exe 1.10.89.0 (Steam).
SHA-256: BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B
Getrennte Patchstelle: keine Ueberschneidung mit den 63 geprueften Fenstern
von High Density Backpack 1.1.0 / Classic Overlap. Andere Mods an derselben
Add-on-Patchstelle werden abgelehnt; allgemeine Fremdmod-Kompatibilitaet ist
nicht bestaetigt.

Kompilierung, native Hook-/ABI-Tests, Ausblendlogik, INI-Auswertung,
Spielversion und Patchkompatibilitaet sind fuer Version 1.0.0 offline geprueft.
Am 09.12.2026 wurde das Ausblenden in Rucksackanpassung und Gameplay mit
Clean 1.1.0 vom Tester bestaetigt. Getestet wurde 0.1.0-test.1; dieses Release
aendert nur Versionsbezeichnung und Dokumentation, nicht die Ausblendlogik.
Nicht alle Modul-/Anhaengervarianten, Classic Overlap, Wiederherstellung nach
Deaktivieren/Neustart, Zwischensequenzen und separate Kristallaktionen sind
visuell geprueft.
RENDER_HIDE_REACHED im Log bestaetigt den Codepfad, nicht das endgueltige Bild.

WEITERE PRUEFUNGEN FUER DEINE KONFIGURATION
- Bestehenden Spielstand mit Modulen laden: Module, Anhaenger und Behaelter
  pruefen, bevor erstmals ein Ausruestungsmenue geoeffnet wurde.
- Rucksackanpassung sowie Fracht-/Ausruestungsmenue oeffnen und schliessen.
- Ein Modul anbringen/entfernen; Eintraege und Modulwirkung kontrollieren.
- Kristalle einsammeln/verwenden und den Kristallbestand kontrollieren.
- INI auf 0 setzen, neu starten: Darstellung muss wiederhergestellt sein.
- Beide Hauptmod-Varianten bei Bedarf getrennt testen, nie gemeinsam laden.
