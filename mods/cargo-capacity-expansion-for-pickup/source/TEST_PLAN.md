Bereits bestaetigt am 08.12.2026: 303 S-Pakete bei 480 Kapazitaet,
63 Prozent im Menue und sieben weisse Hecksegmente. Weitere Punkte unten
sind ein Testplan und keine Behauptung bereits bestandener Spieltests.

# Spieltest — Pickup 1.1.0



Lokales Testprofil: CapacityUnits=480, MaxCargoItems=480, RearIndicatorScaling=1,

MenuCapacityScaling=1.

Das Spiel wird vom Nutzer gestartet und bedient.



1. Vorher einen manuellen Spielstand behalten. Spiel vollständig neu starten.

   PickupCargoCapacity_STATUS.txt prüfen: READY, 480/480, beide Erweiterungen

   ACTIVE, neun Patchstellen. Bei ERROR nicht mit überladener Fracht weitertesten.

2. Zuerst mit der vorhandenen Beladung pruefen: 303 S-Pakete sollen 63%

   im Frachtmenue und weiterhin sieben weisse Hecksegmente ergeben. Kreis und

   Listenbalken sollen ungefaehr zu zwei Dritteln gefuellt sein. Ein-/Ausladen

   auch in der Vorschau pruefen, einschliesslich Abbrechen einer Aenderung.

   Einen vorhandenen Pickup mit mindestens 161 kleinen Einzelpaketen beladen.

   Die Stückzahl zählen; die Kilogramm- oder Prozentanzeige allein reicht nicht.

3. Möglichst bis 240, 320 und 480 S-Pakete mit je einer Größeneinheit erhöhen.

   Bei 240: fünf von zehn Hecksegmenten; bei 480: alle Segmente und rot.

   Das 481. Paket muss abgewiesen werden. 160/161 S-Pakete entsprechen ungefähr

   vier Segmenten; die Packflächenanzeige ist stufig, keine exakte Prozentzahl.

4. Einzelnes und mehrfaches Ein-/Ausladen sowie automatisches Anordnen testen.

   Wieder unter 480 entladen: Rot muss verschwinden, sofern der Laderaum nicht

   weiterhin durch größere Pakete vollständig belegt ist.

5. Mit mehr als 160 Paketen speichern, Spiel beenden und neu laden.

   Prüfen, ob Anzahl, Inhalt, Umladbarkeit und Heckanzeige erhalten bleiben.

6. Wenn möglich auch einen neu erzeugten Pickup, gemischte Paketgrößen und

   Garagenwechsel testen. Andere Fahrzeuge/Schränke dürfen unverändert bleiben.



Für Rückmeldung: Paketanzahl, Größeneinheiten/Prozentanzeige, Hecksegmente/Farbe,

vorhandener oder neuer Pickup sowie PickupCargoCapacity_STATUS.txt festhalten.



Vor Rollback oder niedrigerer Konfiguration erst auf höchstens 160 Größeneinheiten

UND 160 Pakete entladen. Die lokale Rollback-Datei liegt im Installationsnachweis.
