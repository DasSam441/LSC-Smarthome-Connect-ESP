# C5 Ampel für den C-Host

[Streckensignale öffnen](http://smart-c5.local/) · [Anleitung und QR-Import](docs/C5-HOME.md) · [Lokale Schnittstelle für den C-Host](docs/C-HOST.md)

Der separate ESP32-C5 übernimmt die Lichtsignale für eine Rennstrecke. Die vorhandene LSC-Leiste ist zunächst die Startampel. Weitere Leuchten lassen sich der Ampel oder einem der drei Sektoren zuordnen. In der Streckenansicht kannst du jede Leuchte einzeln testen. Der C5 verteilt Rennsignale auf die zugeordneten Startampeln. Jede Leiste besitzt ein eigenes Profil für Länge, Zonen und Schaltfolge. Für die drei Sektoren lassen sich einzelne Signale und allgemeine Flaggen aktivieren. Der derzeitige C-Host übermittelt allgemeine Farben. Einzelne Sektoren kannst du auf dem C5 testen.

**Wenn der Router eine neue Adresse vergibt**

Der C5 sucht gespeicherte LSC-Leuchten und direkt eingerichtete Tapo L920-5 nach dem WLAN-Start und regelmäßig zwischen den Starts. Unter **Leuchten → Jetzt prüfen** kannst du beide Verbindungen sofort prüfen. Die Farbe bleibt dabei unverändert. Auch mit ausgeschalteter Leiste kannst du einen vorhandenen Ablauf ändern und über **Vorschau** ansehen. [Automatische Adresssuche](docs/C5-HOME.md#eine-gespeicherte-leuchte-im-wlan-wiederfinden)

**Installation auf einem eigenen C5**

Der [lokale Webinstaller](docs/C5-HOME.md#lokaler-webinstaller) enthält die Firmware und benötigt zum Installieren nur einen Browser mit USB-Zugriff. Er unterstützt leere ESP32-C5 mit 8 MB und die beim Bau hinterlegten Versionen der C5 Ampel. Die aktuelle Speicherbelegung siehst du unter **WLAN → System**.

**Profile sichern und übertragen**

Unter **Import → Geräteliste herunterladen** kannst du auch die Startabläufe und Sektoreinstellungen sichern. Beim Einlesen wählst du die gewünschte Leuchte und prüfst das Profil zuerst als Entwurf. [Anleitung zur Übernahme](docs/C5-HOME.md#gespeicherte-streckenprofile-übertragen)

**Leuchten verwalten**

Öffne **Leuchten → Zuordnung ändern** und wähle Startampel, Sektor oder Reserve. Unter **Länge und Startablauf** gibst du die montierte Länge, den ersten Abschnitt und die Anzahl ein. Nach einer Verlängerung kannst du dort **Abschnitte neu auslesen** wählen. Für unterschiedlich breite Randstücke oder mehrere Controller entlang einer Strecke gibt es die erweiterten Maße. Über **Strecke → Gemeinsam testen** laufen alle gespeicherten aktiven Ampelprofile. [Zuschnitt und Verlängerung](docs/C5-HOME.md#länge-und-zuschnitt) · [Aufbau der Rennsteuerung](docs/C-HOST.md#treiber-und-rennlogik)

**Startampel** Unter **Strecke → Startampel einrichten** lassen sich bei einer geeigneten Leiste bis zu fünf rote Felder frei verteilen. Wähle die Reihenfolge der Abschnitte, den Abstand der roten Schritte, die Helligkeit und den Wechsel über Gelb oder direkt zu Grün oder Aus. **Leiste testen** probiert den Entwurf aus. **Auf C5 speichern** übernimmt ihn für den C-Host. [Beispiele zur Aufteilung](docs/C5-HOME.md#startampel-einrichten)

**Neue Tapo L920-5** Unter **Import → Neue Tapo L920-5 einrichten** übernimmt der C5 die Leiste direkt ins Heimnetz. Der Gerätezugang bleibt auf dem C5. Unter **Strecke → Tapo L920-5 → Startampel einrichten** lassen sich alle 50 Zonen auf bis zu fünf Felder verteilen. Wartende Zonen erhalten 0 Prozent Helligkeit. [Einrichtung, Adresswechsel und Speicher](docs/C5-HOME.md#neue-tapo-l920-5-ins-heimnetz-aufnehmen) · [Vorbereitung zum Kompilieren](docs/C5-HOME.md#bau-der-tapo-erweiterung)

**Weitere LSC-Lampe** Der C5 findet die Lampe im Heimnetz automatisch. Du brauchst keine IP-Adresse einzugeben. Im Heimnetz **LSC mit QR-Code importieren** öffnen, den Benutzercode aus LSC Smart Connect einfügen, den QR-Code mit der App scannen und die gewünschte Lampe wählen. Der C5 prüft die lokale Verbindung und speichert den Geräteschlüssel im eigenen Flash. Die einmalige Freigabe erfordert Internet. Spätere Lichtbefehle bleiben im Heimnetz.

**WLAN einrichten** Ohne Heimnetz das offene WLAN **Smart-C5-XXXX** wählen und [192.168.247.1](http://192.168.247.1/) öffnen. Das WLAN-Passwort lässt sich als sichtbarer Text einfügen. WLAN-Daten, Leuchtenprofile, Funktionen und Zugangspunktmodus bleiben auf dem C5 gespeichert. Die Oberfläche hat keine Anmeldung. Nur im vertrauten Netz verwenden.

## Firmware aus dem Quellcode bauen

Die [Bauanleitung](docs/C5-HOME.md#lokaler-bau) beschreibt Arduino-ESP32, den Tapo-Einrichtungsparameter, die Tests und den Bau des lokalen Webinstallers. Für die Python-Werkzeuge werden Python 3, `requests` und `pyserial` benötigt. Die Browserdateien, Bibliotheken und Lizenztexte liegen im Projekt. Die Einrichtung erfolgt auf dem eigenen C5. Zugangsdaten und vorgefertigte Firmware sind nicht im Repository enthalten.

## Frühere Versuche zur WLAN-Einrichtung einer noch ungekoppelten Leiste

Die folgende Einrichtung übergibt nur die WLAN-Daten. Sie ist für eine bereits aktivierte Leiste unnötig. Sie erzeugt keinen Schlüssel zur Steuerung.

1. Den C5 mit der [Firmware](firmware/LeisteWLAN/LeisteWLAN.ino) über USB verbinden. Für die verwendete Firmware ist ein ESP32-C5 mit 8 MB Flash vorgesehen.
2. [LSC-WLAN-einrichten.command](LSC-WLAN-einrichten.command) öffnen. WLAN-Namen und Passwort nur in die lokalen Eingabefelder eintragen.
3. Der C5 prüft die Anmeldung am 2,4-GHz-WLAN. Erst wenn die Suche beginnt, die **ungekoppelte** Leiste dreimal aus- und wieder einschalten, bis sie blinkt. Nur eine eigene Leiste gleichzeitig einrichten.
4. Die Bestätigung der Leiste abwarten. Die aktuelle Verbindung im Router prüfen. Der C5 trennt danach seine eigene WLAN-Verbindung.

Die [Anleitung zur Ersteinrichtung](docs/KOPPLUNG.md) beschreibt Voraussetzungen, Messungen und Grenzen. Zum Bauen der Firmware dient der [Arduino-Befehl](docs/TEST.md#firmware-bauen).

## Was wurde überprüft?

| Prüfung | Ergebnis |
| --- | --- |
| Test-WLAN ohne Internetzugang | Die Leiste nahm die WLAN-Daten an, meldete sich am C5 an und erhielt eine IP-Adresse. |
| Bestehendes Heim-WLAN | Die Leiste bestätigte die Übergabe. Nach der Trennung des C5 antwortete sie im Heimnetz unter ihrer bekannten Hardwareadresse. |
| Neustart des C5 | WLAN und Leistenprofil zweimal aus dem Flash geladen. Die Leiste war ohne erneute Übertragung des Schlüssels erreichbar. |
| Steuerung | [Schaltzustand, Grün und Blau](docs/C5-HOME.md#lsc-lampe-einrichten-und-per-qr-code-hinzufügen) mit dem lokalen Schlüssel der aktivierten Leiste bestätigt. Weitere Farben und Weißstufen sind im Menü verfügbar. |
| Frühere Versuche | Die [Versuche mit Tuya Cloudless](versuche/CloudlessC5/README.md) lieferten keine Kopplungsantwort. Die reine WLAN-Einrichtung nutzt das lokale Protokoll aus TuyaOpen. |

Die Originalfirmware der Leiste kann bei verfügbarem Internet selbst Verbindungen nach außen aufbauen. Der C5 ändert keine Routereinstellungen.

## Quellen und Tests

- [TuyaOpen](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/ap_netcfg.c) und [TuyaOpen-Core](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/tuya_transport/src/tls/tuya_tls.c) beschreiben die lokale Übergabe. Die Initialisierung aus TuyaOpen ist für mbedTLS angepasst. [Lizenzhinweis](firmware/LeisteWLAN/LICENSE-TuyaOpen.txt)
- Für die separate Steuerung ist [LynkTuyaLocal 1.1.0](https://github.com/F1chter/LynkTuyaLocal/tree/43d18dae0499e11a5b4d664ead58f8ffc4187ad7) mit [MIT-Lizenz](firmware/LeisteWLAN/LICENSE-LynkTuyaLocal.txt) enthalten. Der Empfangspuffer wurde auf 2048 Byte vergrößert. Die Funktion `setLightDps` sendet alle zusammengehörigen Lichtwerte in einer Anfrage. Die Debug-Ausgabe ist deaktiviert.
- Mit Python, Node.js und einem C++17-Compiler prüft `python3 -B -m unittest discover -s tests -v` die Farbumrechnung, die Übergabe über USB sowie die früheren Paketformate ohne Funk.

Keine Zugangsdaten, Gerätekennungen oder privaten Mitschnitte veröffentlichen.
