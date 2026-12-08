Pickup Cargo Capacity 1.1.0 (Nexus V4)

Mehr Laderaum und mehr einzelne Pakete fuer den Pickup-Gelaendewagen.
Heckleuchten und Menueanzeigen beruecksichtigen die erweiterte Kapazitaet.
Voraussetzung: Windows x64, Steam DS2.exe 1.10.89.0 und ein x64-ASI-Loader.

Installation: Spiel beenden. PickupCargoCapacity.asi und PickupCargoCapacity.ini
neben DS2.exe kopieren. Nur eine Version behalten. Der Loader ist nicht enthalten.
Nach INI-Aenderungen das Spiel neu starten. Beim Update eigene Kapazitaetswerte
beibehalten und MaxCargoItems=0 sowie MenuCapacityScaling=1 ergaenzen.

Standardkonfiguration:
[PickupCargoCapacity]
Enabled=1
CapacityUnits=320
MaxCargoItems=0
RearIndicatorScaling=1
MenuCapacityScaling=1

CapacityUnits: 160 bis 480, abgerundet auf ein Vielfaches von 16.
S/M/L/XL belegen 1/2/4/6 Einheiten. Standard bleibt 320.
MaxCargoItems: separate Paketanzahl 160 bis 480; 0 folgt CapacityUnits.
Beide Grenzen gelten gleichzeitig. 480 grosse Pakete passen deshalb nicht hinein.
RearIndicatorScaling=1: Heckanzeigen folgen der staerker ausgelasteten Grenze.
MenuCapacityScaling=1: Prozentzahl, Kreis und Listenbalken folgen CapacityUnits.
Die Menue-Prozentzahl misst Platz, nicht Gewicht oder eine separat verringerte
Paketanzahl. Die Heckleuchten beruecksichtigen beide Grenzen und runden stufig.

Im Spiel bestaetigt: 303 S-Pakete bei 480 Kapazitaet, 63 Prozent und sieben
weisse Hecksegmente. Die 480/481-Grenze, gemischte Paketgroessen und Speichern/
Neuladen mit mehr als 160 Paketen sind fuer dieses Update noch nicht bestaetigt.

Status: PickupCargoCapacity_STATUS.txt sollte READY und bei Standardoptionen
elf Patchstellen melden. PROCESS_ID muss zur laufenden Spielinstanz passen.

Vor Entfernen auf maximal 160 Groesseneinheiten UND 160 Pakete entladen.
Vor niedrigeren Einstellungen entsprechend entladen. Spiel beenden, dann die
Mod-Dateien entfernen; gemeinsam genutzte ASI-Loader beibehalten.
