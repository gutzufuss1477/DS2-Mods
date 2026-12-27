Vehicle Enhancements 2.1.0-test1 | DEATH STRANDING 2 Steam 1.10.89.0

DEUTSCH
Spiel vor der Installation schliessen. INSTALL.cmd starten und die Module
auswaehlen. Option 4 ergaenzt den Ladungsschutz und behaelt vorhandene
Tempo- und Berganfahrhilfe-Einstellungen. Option 7 installiert alle drei
Module. Der Installer kann bei Bedarf den Ultimate ASI Loader herunterladen.

Fuer ein manuelles Update mit vorhandenem x64 ASI Loader reichen zwei Dateien
neben DS2.exe. Die bisherige DS2VehicleCore.asi sichern und ersetzen, dann
TruckCargoProtection.ini hinzufuegen. Keine zweite Kopie der ASI laden.

In TruckCargoProtection.ini schaltet Enabled=1 den Schutz ein, Enabled=0 aus.
Nach Aenderungen das Spiel neu starten. Die Logdatei DS2VehicleCore.log
sollte beim Start die Zeile "Truck Cargo Protection: ACTIVE" enthalten.
Solange ein Paket im Truck liegt, soll es keinen neuen Schaden an Inhalt
oder Behaelter erleiden. Vorhandene Schaeden bleiben erhalten. Der Truck
selbst, Sams Rucksack und das Motorrad sind nicht geschuetzt.
Offline getestet. Der Fahrtest im Spiel steht noch aus.

ENGLISH
Close the game. Run INSTALL.cmd and select option 4 to add cargo protection
while keeping your existing speed and hill settings. Option 7 installs all
three modules. Setup may download Ultimate ASI Loader if one is missing.

For a manual update with an existing x64 ASI loader, back up and replace
DS2VehicleCore.asi beside DS2.exe and add TruckCargoProtection.ini.
Keep only one copy of the core active.

Set Enabled=1 in TruckCargoProtection.ini to enable protection or Enabled=0
to disable it. Restart DS2 and look for "Truck Cargo Protection: ACTIVE"
in DS2VehicleCore.log. Protection covers new damage to contents and cases
while cargo is stowed in a truck. It does not repair previous damage or
protect the vehicle, Sam's backpack or the Tri-Cruiser.
Offline tests passed. In-game driving verification is pending.

UNINSTALL.cmd option 4 removes cargo protection and keeps other installed
modules. The ASI loader stays in place.
