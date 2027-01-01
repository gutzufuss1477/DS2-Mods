WETTER & ZEIT  0.5.0    /    DS2 Steam für Windows x64  1.10.89.0
Öffentliche Beta · offline geprüft

Installation und Update
Bei geschlossenem Spiel WeatherTime.asi und WeatherTime.ini neben DS2.exe
ablegen. Ein x64-ASI-Loader ist erforderlich und separat zu installieren.
Bei einem Update kann die bisherige INI bleiben. Nur die ASI ersetzen.

Die Textsprache von DS2 bestimmt die Menüsprache. Bei deutscher Textsprache
erscheint Deutsch, bei allen anderen oder unbekannten Einstellungen Englisch.
Die Sprachausgabe und die Windows-Sprache spielen dabei keine Rolle.

F8 oder beide Sticks gleichzeitig eine halbe Sekunde drücken und loslassen.
Im freien Spiel mit Sam testen. Das Spiel läuft während der Auswahl weiter.
Im randlosen Fenster ist das Menü am zuverlässigsten sichtbar.

Wetter nach Spieluhr planen
1. Im freien Spiel mit Sam F8 drücken und 06:00 einstellen.
2. „Wetter planen“ öffnen. Der erste Entwurf enthält bereits 06:00 Sonnig
   und 08:00 Zeitregen. „Plan starten“ übernimmt beide Einträge.
3. Im Hauptmenü die Uhr auf 08:00 setzen. Die Mod fordert sofort Zeitregen
   an. Bei 07:59 oder beim Zurückstellen auf 06:00 gilt wieder Sonne.

Jeder Eintrag gilt ab der angegebenen Ortszeit bis zum nächsten Eintrag.
Der Plan wiederholt sich täglich. Im Beispiel bleibt es von 08:00 bis
05:59 am Folgetag regnerisch. Soll es abends wieder aufklaren, ergänze
zum Beispiel 18:00 Sonnig. Die Mod folgt der normalen Spieluhr, manuell
gesetzten Zeiten und der Schnellwahl. Bei einem Sprung zählt allein das
Wetter der Zielzeit. Es gibt keine Wartefrist von zehn Minuten.

Der Plan läuft auch mit geschlossenem F8-Menü. Beim Wechsel zu einer
anderen App pausiert die Mod. Bei Rückkehr prüft sie die aktuelle Uhrzeit.
Oben steht das Wetter bei Sam, unten zeigt „Plan aktiv“ das Ziel und den
nächsten Zeitpunkt. Die Wettergrafik kann dem Wechsel kurz nachlaufen.

Plan bearbeiten
• Ein bis acht Uhrzeiten lassen sich frei wählen. Die Mod sortiert sie beim
  Start. Doppelte Uhrzeiten müssen vorher korrigiert werden.
• Maus – Pfeile oder Mausrad über der Uhrzeit ändern die Zeit. Klick oder
  Mausrad über dem Wetter wechselt den Typ. Das × entfernt eine Zeile.
• Controller oder Tastatur – hoch und runter wählen eine Zeile, links und
  rechts ändern die Zeit in 15-Minuten-Schritten. LB bzw. Umschalt halten
  für einzelne Minuten. A bzw. Enter wechselt in dieser Zeile das Wetter.
  X bzw. Bild ab entfernt den ausgewählten Zeitpunkt.
• „+ Uhrzeit hinzufügen“ ergänzt einen Eintrag. Auf der obersten Zeile
  lassen sich mit links und rechts auch die 14 Vorlagen wählen. Diese
  füllen acht Zeitpunkte im Abstand von drei Spielstunden. „Neu mischen“
  würfelt die Wettertypen nach den Gewichten der gewählten Vorlage.
• Die Leiste markiert den aktuell gültigen Eintrag in Gold. Bei bis zu
  vier Zeitpunkten zeigt eine Grafik die Verteilung über den ganzen Tag.
  Erst „Plan starten“ oder „Plan übernehmen“ aktiviert den Entwurf.
  „Zurück“ lässt den aktiven Plan unverändert.

Geltungsbereich und Stopp
Pro Region kann während einer Sitzung ein eigener Plan laufen. Er wirkt,
wenn sich Sam dort befindet. „Plan stoppen“ beendet ihn und stellt die
vorige Wetterfolge wieder her, soweit diese noch gültig ist. Bei Laden
eines Spielstands, Neustart oder wenn DS2 die Vorhersage ersetzt, kann
der Plan entfallen. Tagespläne werden nicht auf der Festplatte gespeichert.

Wetter sofort ändern
Sonnig, Bewölkt, Zeitregen oder Sturm wählen. Ein Klick, A oder Enter genügt.
Die Einzelwahl beendet einen aktiven Plan in dieser Region und setzt das
Wetter für acht Abschnitte der normalen DS2-Vorhersage. „Wetter zurücksetzen“
holt die noch gültigen Teile der ursprünglichen Vorhersage zurück.
Sandsturm, BT-Regen und Polarlicht sind Sonderzustände des Spiels.

Uhrzeit
Links und rechts ändern die Zeit um 15 Minuten. Für einzelne Minuten
Umschalt bzw. LB halten. „Schnellwahl“ bietet acht feste Uhrzeiten.
Mit „Setzen“, A oder Enter die gewählte Zeile übernehmen. Der Tag-Nacht-
Zyklus läuft anschließend weiter.

Steuerung
Maus        Der Menüzeiger bewegt sich mit der Maus. Linksklick wählt,
            das Rad ändert Werte. Rechtsklick geht zurück oder schließt.
Controller  Xbox oder Steam Input mit XInput-Gamepad-Belegung. L3 und R3
            zusammen 0,5 s halten und loslassen. Steuerkreuz oder linker
            Stick navigieren. A wählt, B geht zurück. X löscht eine Zeit
            oder mischt in der Vorlagenzeile die gewählte Vorlage neu.
Tastatur    F8 öffnet oder schließt. Pfeiltasten navigieren, Enter wählt,
            Bild ab entspricht X am Controller. Rücktaste geht zurück.
Alt+Tab     Der Editor bleibt mit dem letzten Stand sichtbar. „INAKTIV“
            bedeutet, dass der Editor keine Eingaben annimmt. Offene
            Befehle verfallen. Zurück in DS2 bleibt die Auswahl erhalten.

Konfiguration in WeatherTime.ini
MenuKey=F8     F1–F24, Insert, Home, End, Delete, A–Z oder 0–9
Mouse=1        Menüzeiger aktiv. Bei 0 erhält das Spiel die Maus zurück.
MouseSpeed=52  Empfindlichkeit des Zeigers zwischen 10 und 200
Gamepad=1      Bei aktivem Menü filtert die Mod Controller-Tasten, Sticks
               und Trigger auf den geprüften DS2-Eingabewegen. Die Bedienung
               des Menüs erfordert XInput. Native DualSense-Bedienung ohne
               XInput ist nicht implementiert. Bei 0 entfallen Menüeingabe
               und Sperre für den Controller.
FastWeather=1  Beim Wechsel den schnellen Spielübergang einmal anfordern.
               0 verwendet die ursprüngliche langsame Überblendung.
Enabled=1      Bei 0 ist die Mod deaktiviert. Änderungen nach Spielneustart.

Grenzen und Spielstände
Diese Version ist noch nicht im laufenden Spiel bestätigt. Bitte einen
gesicherten Spielstand benutzen. DS2 kann Uhrzeit und Wetterfolge beim
Speichern übernehmen. Eine Deinstallation setzt sie nicht zurück.
Nach Laden, Neustart oder einem Eingriff des Spiels kann die Rücknahme
entfallen. Bei Missionen, lokalen Effekten und Gebietsgrenzen kann das
tatsächliche Wetter abweichen. Die Mod erzwingt es nicht fortlaufend.
BT-Regen, Sandsturm und Watcher sperren die Wettereinstellung. Bei
Polarlicht bleibt die normale Überblendung aktiv. Die Beschleunigung
betrifft die Überblendung der aktuellen Wetterkarte. Sie kann auch einen
laufenden Übergang in einer anderen Region verkürzen.

Protokoll
WeatherTime.log neben der ASI nennt unter „Menu language“ die Menüsprache.
Unter „Day plan“ findest du die Region, die Ortszeit,
den gültigen Eintrag, das Ziel und alle geplanten Uhrzeiten. 06:00=0 und
08:00=2 stehen für Sonne um sechs und Zeitregen um acht. Die Codes sind
0 Sonne, 1 Wolken, 2 Regen und 3 Sturm. target ist das Ziel, sample die
lokale Messung. matched=1 bestätigt mindestens 300 ms Übereinstimmung.
period und remaining beschreiben weiterhin den separaten Wettertimer von
DS2. Für die Schaltzeiten des Tagesplans ist die Ortszeit maßgeblich.
Bei „OFF“ die Spielversion prüfen. Eine andere Mod kann bereits dieselbe
Update-Funktion belegen.

Entfernen
DS2 schließen und nur WeatherTime.asi, WeatherTime.ini und bei Bedarf
WeatherTime.log aus dem Spielverzeichnis nehmen.
