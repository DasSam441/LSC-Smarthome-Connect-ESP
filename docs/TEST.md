# Lokaler Test mit vorhandenem Geräteschlüssel

Der Test richtet sich an Personen, die den 16 Byte langen lokalen Schlüssel für ihre eigene Leiste bereits haben. Fehlt der Schlüssel, ist die [Ersteinrichtung](KOPPLUNG.md) die offene Aufgabe. Bitte die Leiste dafür nicht zurücksetzen.

## Voraussetzungen

- ESP32-C5 mit 8 MB Flash und einer USB-Datenverbindung für die Testbefehle
- Gekoppelte LSC-Neonleiste mit Originalcontroller und Tuya-LAN-Protokoll 3.5
- Beide Geräte im selben privaten IPv4-Netz. Die Leiste benötigt ein 2,4-GHz-WLAN.
- Aktuelle Adresse der Leiste, beispielsweise aus der Geräteliste des Routers

Die Verbindung zwischen C5 und Leiste läuft über WLAN. USB dient zur einmaligen Eingabe pro Testlauf. Das Programm speichert die Zugangsdaten nicht dauerhaft.

## Firmware bauen

Mit eingerichtetem Arduino-ESP32 in Version 3.3.12 im Stammverzeichnis des Projekts ausführen.

```sh
arduino-cli compile --fqbn 'esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB,PSRAM=disabled,FlashMode=dio' --warnings all firmware/LeisteWLAN
```

Der Befehl kompiliert nur. Er schreibt nichts auf ein Board.

## Ablauf nach dem Aufspielen

Den seriellen Anschluss mit 115200 Baud öffnen. Jede Eingabe mit Zeilenvorschub (LF) abschließen. Für private Daten einen vertrauenswürdigen lokalen Anschluss ohne Protokollierung, Eingabeverlauf oder Echo verwenden. Ein Eingabedialog läuft nach 60 Sekunden Inaktivität ab.

1. `STATUS` senden. Nach einem frischen Start fehlen WLAN, Schlüssel und Ziel.
2. `WLAN` senden. Auf `NETZNAME` den Netzwerknamen und auf `PASSWORT` das WLAN-Kennwort eingeben. `WLAN START` bestätigt nur den Beginn des Verbindungsversuchs. Mit `STATUS` prüfen, ob `WLAN=OK` erscheint.
3. `ZIEL <IPv4-Adresse der Leiste>` senden. Der C5 akzeptiert private Adressen. Vor dem Verbindungsversuch prüft er zusätzlich das eigene Subnetz. Eine neue WLAN-Auswahl löscht das bisherige Ziel.
4. `KEY` senden. Erst nach `LOCAL KEY` den Schlüssel eingeben. `KEY IM RAM` bestätigt die Länge, die Prüfung durch das Gerät folgt erst beim Lesen. Bei erneuter Zielauswahl den Schlüssel erneut eingeben.
5. `LESEN` senden. Nur wenn die Leiste ihren Zustand mit `LEISTE AN` oder `LEISTE AUS` meldet, mit dem Schalttest fortfahren.
6. `ZEIT <Unixzeit in Sekunden>` senden. Unter macOS und Linux liefert `date +%s` den aktuellen Wert.
7. Einen Befehl aus `AN`, `AUS`, `ROT`, `GRUEN` oder `BLAU` senden. Die Rückmeldung mit der sichtbaren Reaktion der Leiste vergleichen. Ein Farbbefehl schaltet die Leiste gegebenenfalls ein.
8. Nach dem Test den gewünschten Zustand wiederherstellen und `LOESCHEN` senden. Der C5 verwirft den Schlüssel und trennt das WLAN. Die Kopplung der Leiste bleibt erhalten.

## Wie die Rückmeldung zu lesen ist

Der Sketch verwendet die Datenpunkte 20 für den Schaltzustand, 21 für den Farbmodus und 24 für den Farbwert aus dem [öffentlichen Geräteprofil](https://github.com/make-all/tuya-local/blob/main/custom_components/tuya_local/devices/lsc_neon_ledstrip.yaml). Er liest den Zustand vor und nach einem Schaltversuch. Bei `NICHT BESTAETIGT` kann eine Änderung bereits erfolgt sein. Zuerst den Zustand erneut lesen.

## Test ohne Zugangsdaten

Auf einem frisch gestarteten C5 mit diesem öffentlichen Sketch muss `LESEN` ohne Ziel mit `KEIN ZIEL` enden. Eine ungültige Zeichenfolge wie `ZIEL ungueltig` muss `ZIEL UNGUELTIG` liefern. Nach Auswahl der eigenen privaten Geräteadresse muss `AN` ohne Schlüssel mit `KEIN SCHLUESSEL` enden. Diese Tests dürfen keine Schaltbefehle auslösen.

## Optionaler Empfangstest im aktiven Kopplungsfenster

Der Test ist von der Steuerung getrennt und dient ausschließlich zur Diagnose. Ein laufendes Kopplungsfenster an der Leiste ist Voraussetzung für ein aussagekräftiges Ergebnis. Der C5 selbst braucht dafür kein Heim-WLAN. Die Abfrage der Funkmerkmale startet nur auf ausdrücklichen Befehl.

- `FINDEN` startet den passiven Empfang für maximal fünf Minuten bei ausgeschaltetem WLAN des C5. Währenddessen sind Schaltbefehle gesperrt.
- `FUNK` zeigt den Betriebszustand, die Zähler der Empfangsrunden und die in den letzten 16 Sekunden beobachteten Merkmale an. Die Werte können von verschiedenen Geräten stammen.
- `BLE` bedeutet, dass ein Gerät den Bluetooth-Dienst FD50 angekündigt hat. `MODELL` bedeutet, dass die Produktkennung im Klartext vorkam. Beides kann bei einer passenden Leiste fehlen.
- `AP` steht für ein mögliches Einrichtungs-WLAN. `LSC` und `OFFEN` kennzeichnen einen passenden Namensanfang beziehungsweise einen offenen Zugang. Die Merkmale sind kein Identitätsnachweis.
- Optional vergleicht `VERGLEICH <12 Hexadezimalstellen>` die bekannte WLAN-Hardwareadresse der eigenen Leiste mit diesen Einrichtungs-WLANs. `MATCH` steht für gleiche Adressen, `HINWEIS` für eine Abweichung beim lokalen Adressbit. Ein negativer Vergleich schließt die Leiste nicht aus.
- `STOPP` beendet den Empfang und löscht die Vergleichsadresse. Erst danach kann die WLAN-Eingabe starten.

Im Hardwaretest ließen sich Suche und Stopp wiederholen. Die Steuerung blieb während der Suche gesperrt. Es wurde keine Leiste aktiviert oder geschaltet.
