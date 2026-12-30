# Farben und lokale Steuerung

Die [WLAN-Einrichtung](KOPPLUNG.md) wurde ohne Geräteschlüssel getestet. Bei der ersten WLAN-Einrichtung meldete die Leiste ihre Produktkennung, Version 3.5 und `active=0`. Der TCP-Verbindungsaufbau gelang. Das allein bestätigt keine Berechtigung für Schaltbefehle. Die [veröffentlichte Tuya-Implementierung](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/lan/tuya_lan.c#L1051-L1084) prüft den Aktivierungszustand und verwendet den lokalen Geräteschlüssel für die Steuersitzung. Nach der Aktivierung über LSC Smart Connect meldete sich dieselbe Leiste mit `active=2`. Der [Test mit einmalig freigegebenem Schlüssel](C5-HOME.md#lsc-lampe-einrichten-und-per-qr-code-hinzufügen) bestätigte das Lesen und die grüne Farbe auf der Hardware.

## Farben und Helligkeit

Eine Vorschau funktioniert ohne WLAN und ohne Schlüssel. Den C5 mit 115200 Baud und Zeilenende LF ansprechen. Zum Beispiel gibt `VORSCHAU FARBE #00FF00` die vorgesehenen Daten für Grün aus. Die Leiste erhält bei einer Vorschau keine Nachricht.

| Befehl für die Vorschau | Bedeutung |
| --- | --- |
| `VORSCHAU AN` und `VORSCHAU AUS` | Einschalten oder ausschalten |
| `VORSCHAU ROT`, `VORSCHAU GELB`, `VORSCHAU GRUEN`, `VORSCHAU BLAU` | Gesättigte Farbe mit 50 Prozent Helligkeit |
| `VORSCHAU FARBE #00FF00` | Grün mit voller Helligkeit |
| `VORSCHAU FARBE #0000FF` | Blau mit voller Helligkeit |
| `VORSCHAU FARBE #000000` | Ausschalten |
| `VORSCHAU WEISS 35` | Weißmodus mit 35 Prozent Helligkeit. Zulässig sind 1 bis 100. |

Für eine autorisierte Steuersitzung entfällt `VORSCHAU `. Das [Geräteprofil](https://github.com/make-all/tuya-local/blob/main/custom_components/tuya_local/devices/lsc_neon_ledstrip.yaml) ordnet dem Schalter Datenpunkt 20 und dem Modus Datenpunkt 21 zu. Der Farbwert in Datenpunkt 24 enthält Farbton, Sättigung und Helligkeit als drei vierstellige Hexadezimalwerte. Der Weißmodus verwendet Datenpunkt 22. Die Firmware fasst den Schalter, den Modus und den passenden Wert zusammen. Sie prüft anschließend die zurückgemeldeten Werte.

Am C5 wurden 22 Vorschauen geprüft. Die RGB-Farbwerte stimmten mit TinyTuya 1.22.0 überein. Fünf ungültige Eingaben wurden abgelehnt. Vier Schaltversuche ohne Schlüssel stoppten vor dem Versand. Nach der Freigabe wurde Grün am Gerät bestätigt. Nach dem Neustart mit gespeichertem Profil meldete die Leiste Blau mit 50 Prozent Helligkeit zurück. Die übrigen Farben und Weißstufen wurden in der Vorschau geprüft.

## Voraussetzungen

- ESP32-C5 mit 8 MB Flash und einer USB-Datenverbindung für die Testbefehle
- Gekoppelte LSC-Neonleiste mit Originalcontroller und Tuya-LAN-Protokoll 3.5
- Beide Geräte im selben privaten IPv4-Netz. Die Leiste benötigt ein 2,4-GHz-WLAN.
- Aktuelle Adresse der Leiste, beispielsweise aus der Geräteliste des Routers

Die Verbindung zwischen C5 und Leiste läuft über WLAN. Das [WLAN-Profil des C5](C5-HOME.md#erstes-wlan-einrichten-oder-wlan-wechseln) liegt dauerhaft im Flash. Zieladresse und Geräteschlüssel bleiben bis zum ausdrücklichen Speichern im Arbeitsspeicher. Ein gespeichertes Leistenprofil lädt der C5 beim Start im zugehörigen WLAN.

## Firmware bauen

Für die aktuelle Firmware zuerst die [Tapo-Bibliothek vorbereiten](C5-HOME.md#bau-der-tapo-erweiterung) und der [Bauanleitung](C5-HOME.md#lokaler-bau) folgen. Für den früheren WLAN-Versuch mit eingerichtetem Arduino-ESP32 in Version 3.3.12 im Stammverzeichnis des Projekts ausführen.

```sh
arduino-cli compile --fqbn 'esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB,PSRAM=disabled,FlashMode=dio' --warnings all firmware/LeisteWLAN
```

Der Befehl kompiliert nur. Er schreibt nichts auf ein Board.

## Ablauf nach dem Aufspielen

Den seriellen Anschluss mit 115200 Baud öffnen. Jede Eingabe mit Zeilenvorschub (LF) abschließen. Für private Daten einen vertrauenswürdigen lokalen Anschluss ohne Protokollierung, Eingabeverlauf oder Echo verwenden. Ein Eingabedialog läuft nach 60 Sekunden Inaktivität ab.

1. `WLANSTATUS` senden. Bei `PROFIL=1` lädt der C5 nach dem Start selbstständig sein WLAN. Auf `MODUS=ONLINE QUELLE=FLASH` warten. `STATUS` muss dann `WLAN=OK` melden. Mit `LEISTE STATUS` die Herkunft des aktiven Profils prüfen. Bei `C5LED QUELLE=FLASH` mit `LEISTE PRUEFEN <IPv4-Adresse der Leiste>` das Ziel abgleichen. Nur bei `LEISTE PASST` direkt mit Schritt 5 fortfahren.
2. Nur bei `PROFIL=0` oder bei einem gewollten Wechsel `WLAN` senden. Auf `NETZNAME` den Netzwerknamen und auf `PASSWORT` das WLAN-Kennwort eingeben. `WLAN START` bestätigt den Beginn des Verbindungsversuchs. Erst `WLANSTATUS` mit `PROFIL=1 MODUS=ONLINE QUELLE=USB ERGEBNIS=GESICHERT` bestätigt die Speicherung. Nach `VERBINDUNGSFEHLER` bleibt ein früheres Profil erhalten. Bei `SPEICHERFEHLER` ist die dauerhafte Speicherung nicht bestätigt.
3. `ZIEL <IPv4-Adresse der Leiste>` senden. Der C5 akzeptiert private Adressen. Vor dem Verbindungsversuch prüft er zusätzlich das eigene Subnetz. Eine neue WLAN-Auswahl löscht das bisherige Ziel.
4. `KEY` senden. Erst nach `LOCAL KEY` den Schlüssel eingeben. `KEY IM RAM` bestätigt die Länge, die Prüfung durch das Gerät folgt erst beim Lesen. Bei erneuter Zielauswahl den Schlüssel erneut eingeben. Auf Wunsch mit `LEISTE SPEICHERN` das Gerät lokal abfragen und das geprüfte Profil im C5 ablegen. `LEISTE GESICHERT` bestätigt das Zurücklesen.
5. `LESEN` senden. Nur wenn die Leiste ihren Zustand mit `LEISTE AN` oder `LEISTE AUS` meldet, mit dem Schalttest fortfahren.
6. `ZEIT <Unixzeit in Sekunden>` senden. Unter macOS und Linux liefert `date +%s` den aktuellen Wert.
7. Einen Lichtbefehl aus der Tabelle ohne das Wort `VORSCHAU` senden. Die Rückmeldung mit der sichtbaren Reaktion der Leiste vergleichen. Ein Farbbefehl schaltet die Leiste gegebenenfalls ein.
8. Nach dem Test den gewünschten Zustand wiederherstellen und `LOESCHEN` senden. Der C5 verwirft die aktiven Daten im Arbeitsspeicher und trennt das WLAN bis zum Neustart. Gespeicherte Profile bleiben erhalten. `LEISTE LOESCHEN` entfernt den LED-Eintrag, `WLAN LOESCHEN` das WLAN-Profil. Beide Befehle sind unabhängig. Sie entfernen Einträge logisch, eine sichere physische Löschung aller Flash-Kopien ist damit nicht gewährleistet. Die Kopplung der Leiste bleibt erhalten.

## Wie die Rückmeldung zu lesen ist

Der C5 liest den Zustand vor und nach einem Schaltversuch. Bei `NICHT BESTAETIGT` kann eine Änderung bereits erfolgt sein. Zuerst den Zustand erneut lesen.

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

## Optionale Dienstabfrage

`LICHTPROFIL` startet bei ausgeschaltetem WLAN ohne laufende Suche, Ziel oder Schlüssel eine einmalige Bluetooth-Dienstabfrage. Der C5 sucht sieben Sekunden lang nach der Modellkennung der LSC 3200654.1 und bricht bei mehrdeutigem Ergebnis ab. Er zählt die angebotenen Dienste und trennt die Verbindung. Er schreibt keine Werte auf die Leiste. Beim Test wurden zwei Basisdienste und ein Tuya-Dienst gemeldet. Daraus lässt sich keine Aussage über die direkte WLAN-Fernbedienung ableiten.


## LSC 3200654.1 · Bereiche über WLAN

Der angeschlossene C5 hat über das bestehende lokale Tuya-3.5-Profil die Länge in Zentimetern und die Zahl der Treibergruppen gelesen. Die Datenpunkte 46 und 47 meldeten 300 und 36. Die konfigurierte Länge wurde nicht verändert. Das [Geräteprofil der LSC-Leiste](https://github.com/make-all/tuya-local/issues/3046) führt Datenpunkt 61 für die Abschnittsauswahl. Das Format folgt der [Tuya-Beschreibung](https://developer.tuya.com/en/docs/iot/sdk?id=Kbhjudllricrx) und dem [Tuya-Referenzformat für ausgewählte Gruppen](https://github.com/Tuya-Community/tuya-ray-materials/blob/main/template/PublicPanelStripLamp/src/devices/protocols/parsers/SmearFormatter.ts).

- Zwei unabhängig gesendete Bereiche wurden quittiert. Die genaue optische Aufteilung des ersten Farbmusters war unklar.
- Kontrolltest mit durchgängigem Blau und einer einzigen roten Gruppe 18. Ein kurzer roter Abschnitt auf Blau wurde sichtbar bestätigt.
- Keine vollständige Rückmeldung für Datenpunkt 61. Die Anzeige des C5 trennt die Quittung vom optischen Nachweis.
- Die Leiste wurde auf Grün bei 50 Prozent zurückgestellt. Schaltzustand und Farbwert wurden über WLAN geprüft.

## Frei zugeordnete Startlichter

Am geprüften Streifen waren fünf Wiederholungen von Rot, Blau, Weiß und Blau sichtbar. Nummer 20 traf das freie Ende. Die darauf folgenden grünen Markierungen erschienen nicht. Der C5 verwendet deshalb im gespeicherten Profil 20 sichtbare Abschnitte und im Datenpaket weiterhin die gemeldeten 36. Die Länge der Leiste wurde nicht umprogrammiert.

Beim ersten Durchlauf wurde das wachsende Rot optisch bestätigt. Freie Abschnitte leuchteten weiter. Der Radierer und die schwarze Füllfarbe ergaben Weiß. Selbst bei zurückgelesenen 0 Prozent leuchtete der Hintergrund in der gewählten Farbe. Bei 1 Prozent Blau und einem kräftigen roten Feld sah der Beobachter schwaches Blau hinter Rot.

Der abschließende lokale Stand verwendet fünf Felder mit jeweils vier Abschnitten, 400 ms Schrittabstand und 50 Prozent Signalhelligkeit. Nach dem Aufspielen wurden das gespeicherte Profil und die Verbindung zur Leiste geprüft. Die lokale Variante Rot → Aus lieferte den Schaltzustand Aus zurück. Beim separaten Versuch am echten C-Host gingen die Signale Rot, Gelb und Grün nacheinander an den C5. Alle fünf roten Stufen und beide Folgesignale wurden im C5 erfasst. Der Controller quittierte die Befehle. Die gelesene Grundfarbe war anschließend Blau bei 1 Prozent. Die Weboberfläche zeigte das letzte gesendete Signal Grün. Keine optische Messung der einzelnen Schaltzeiten und kein Rennen mit Fahrern.

48 Tests bestanden. Darin enthalten sind nicht zusammenhängende Abschnitte, alle vier Endvarianten, die ausbleibende Freigabe und der Überlauf der Zeitbasis. Das Zuordnen, Spiegeln, Testen und Speichern wurde mit Beispieldaten bei 320, 390 und 1280 Pixeln Fensterbreite geprüft. Die am C5 geladene Oberfläche zeigte nach dem Neustart das gespeicherte Profil.

## Tapo L920-5(EU) direkt am C5

Die Leiste meldete im Einrichtungsnetz den Werkszustand und KLAP v2. Die Suche meldet L920-5(EU), die angemeldete Statusabfrage L920. Der C5 sah beim zweiten Suchlauf das Heimnetz in der Netzliste der Leiste und übernahm sie ohne App oder externes Konto. Vor der WLAN-Übergabe speicherte er das Anmeldematerial im Flash. Die Anmeldung im Heimnetz und die Zustandsabfrage funktionierten. Der C5 schaltete die neue Leiste von Weiß auf Blau mit 40 Prozent Helligkeit.

Nach einem Neustart wurde die Leiste über den gespeicherten Zugang ausgelesen. Anschließend wurden die Gerätekennung und die Hardwareadresse gesichert. Nach einem weiteren Neustart bestätigte die Heimnetzsuche die Zuordnung und die Leiste meldete weiter Blau bei 40 Prozent. Die IP-Adresse hatte sich nicht geändert. Die LSC-Startampel behielt ihr Profil mit fünf Feldern. Ein erster Fehler beim Abbau des WLAN-Netzadapters trat nach dem Wechsel auf eine durchgängige Stationsschnittstelle nicht mehr auf.

Die Browserprüfung mit Testdaten deckt Suche, Bestätigung und Fortsetzen bei 320, 390 und 1280 Pixeln ab. Bei der Einrichtung bestanden 52 automatisierte Tests.

## Tapo-Startampel mit 50 Zonen

Die direkt verbundene L920-5(EU) meldete bei der Bereichsprobe alle 50 Positionen und HSV-Werte wie gesendet zurück. Die Sichtprüfung bestätigte für die Zonen 1 bis 10 einen roten Meter und für 11 bis 50 vier dunkle Meter. Der Bereich ließ sich auch aus dem ausgeschalteten Zustand aktivieren.

Beim langsameren Einzelvergleich wurden nach jedem der sieben Bilder alle 50 Positions- und Farbwerte kontrolliert. Für die roten Stufen meldete die Tapo nacheinander 40, 30, 20, 10 und 0 Zonen mit Helligkeit null. Bei Gelb und Grün meldete sie jeweils alle 50 Zonen aktiv.

Der erste Ablauf übersprang beim Verbindungsaufbau einen Schritt. Der korrigierte C5 beginnt die Taktung mit dem ersten roten Bild. Bei der anschließenden Probe aus dem ausgeschalteten Zustand sendete er sieben Bilder. Die fünf Felder umfassen je zehn Zonen, der Sollabstand beträgt 400 ms, die Helligkeit 50 Prozent. Danach folgten Gelb und Grün. Die Abfrage der statischen Szene ergab zum Schluss 50 grüne Zonen. Der lokale Test mit vorbereiteten Verbindungen vom C-Host über den C5 an beide Leisten erreichte ebenfalls alle sieben Tapo-Bilder und beide Schlussquittungen. Die optische Latenz wurde nicht gemessen. Kein Rennen mit Fahrern.

Nach Neustart blieben die getrennten Profile beider Leisten erhalten. Ungültige Zonen, fehlende Feldnummern und veraltete Revisionen wurden zurückgewiesen. Die Weboberfläche des C5 wurde mit 320, 390 und 1280 Pixeln Breite geprüft, einschließlich der 50 Tapo-Zonen und der getrennten 20 LSC-Abschnitte. 55 automatisierte Tests bestanden.

## Gemeinsame Verwaltung auf dem 8-MB-C5

Die Übernahme der bestehenden Startprofile von LSC 3200654.1 und Tapo L920-5(EU) wurde am Gerät geprüft. Gespeichert sind die gemeldeten 3000 bzw. 5000 mm, 20 von 36 bzw. 50 von 50 Abschnitten, fünf Felder, 400 ms, 50 Prozent und der Abschluss über Gelb zu Grün. Die Längen sind Controllerangaben. Die Länge jedes einzelnen physischen Abschnitts wurde nicht gemessen.

- Bei der ersten gemeinsamen Probe lag der Versand an die Tapo nach kaltem Verbindungsaufbau hinter der LSC. Mit gemeinsamer Vorbereitung durchliefen beide Leisten alle sieben Bilder im selben Beobachtungsintervall. Die letzte Quittung lag für beide vor. Der angeschlossene C-Host löste zusätzlich Vorbereitung, Rot, Gelb und Grün über seine vorhandene Schnittstelle aus. Keine Messung am Licht selbst.
- Eine eigene Folge wurde an beiden Leisten mit vier Aufbau- und zwei Schlussbildern geprüft. Die Tapo meldete mit dem Profil für die Zonen 11 bis 30 am Ende 20 eingeschaltete und 30 dunkle Zonen. Die LSC quittiert Befehle und meldet die Zonen nicht einzeln zurück.
- Die Tapo nahm als Sektor 1 die lokalen Signale Gelb und Grün an. Der C5 wies das Signal für den unbelegten Sektor 2 ab. Anschließend wurde die Rolle Startampel wieder eingesetzt. Der aktuelle C-Host sendet keine einzelnen Sektornummern.
- Ein Testprofil mit ungleichen Breiten, 2000 mm Länge, 3000 mm Versatz, einer Gesamtstrecke von 5000 mm und eigener Folge überstand den Neustart. Danach wurden beide Standardprofile nach erneutem Start ausgelesen. Falsche Abschnittsgrenzen, ungültige Breiten, unpassende Teilstrecken, veraltete Revisionen und ungültige Schritte veränderten die gespeicherten Zuordnungen nicht.
- Die Weboberfläche wurde am C5 bei 320, 390 und 1280 Pixeln Breite geprüft. Die Bedienproben umfassten Breiten, Aufteilung nach Länge, Spiegeln, Schritte verschieben und entfernen sowie den gemeinsamen Start. 58 automatisierte Tests bestanden. Keine weiteren Leistenmodelle, kein zweites Gerät desselben Modells und kein Rennen mit Fahrern wurden getestet.

## Automatische Adresssuche und Vorschau

- Auf dem separaten C5 belegt die geprüfte Programmdatei 2.226.944 von 3.342.336 Byte. Im aktiven Programmbereich bleiben 1.115.392 Byte frei. Die Programmdatei wurde nach dem Aufspielen mit dem Inhalt des Flashs verglichen.
- Die ausgeschalteten Leisten antworteten zunächst nicht. Die Profile blieben erhalten. Nach dem Einschalten antworteten beide Leisten wieder. In einer frühen Probe fehlte die letzte Quittung der LSC. Im abschließenden gemeinsamen Durchlauf wurden für beide Leisten je sieben Bilder gesendet und das letzte Bild quittiert. Die Tapo meldete anschließend für alle 50 Zonen Grün. Bei der LSC lässt sich das sichtbare Bild nicht vollständig zurücklesen.
- Für den Adresswechsel verwendete eine separate Prüfversion die gespeicherte Kennung zur echten WLAN-Suche und blendete beim anschließenden Adressvergleich die bisherige IP im Arbeitsspeicher aus. Beide Profile durchliefen den Übernahmeweg mit erfolgreicher Statusabfrage und Ergebnis 4. Die realen IP-Adressen blieben gleich. Am Router wurde keine andere Adresse zugewiesen. Die reguläre Firmware enthält diese Teständerung nicht.
- Nach dem erneuten Aufspielen der regulären Firmware erkannte der C5 beide Geräte automatisch (2). Die manuelle Suche bestätigte beide Zugänge (3). Die Übernahme tatsächlich unterschiedlicher Adresswerte, belegte und mehrdeutige Adressen, veraltete Revisionen, fehlgeschlagene Anmeldungen und Speicherfehler wurden getrennt mit Testdaten geprüft.
- Die gespeicherten Profile mit 20 und 50 verwendeten Abschnitten lieferten die sieben Vorschauzeitpunkte 0, 400, 800, 1200, 1600, 2000 und 3300 ms. Der C5 speicherte beide unveränderten Pläne mit der bekannten Kapazität. Im Browser wurden die Vorschauen, die Speicheranzeige und die manuelle Suche bei 320, 390 und 1280 Pixeln geprüft. Für die Vorschauen waren Geräteaufrufe der Oberfläche gesperrt.
- Der lokale Webinstaller wurde in Chrome ohne externe Netzaufrufe geöffnet. Die Paketprüfung und das Starten der Oberfläche wurden im Browser geprüft. Die Zielauswahl und Schreibbereiche wurden mit einem Testobjekt für den USB-Treiber geprüft. Eine Erstinstallation auf einem leeren Board über den Browser wurde nicht durchgeführt. Der verwendete Ampel-C5 wurde direkt über USB aktualisiert.
- 60 automatisierte Tests bestanden.

## Streckenprofile übertragen und Abschnittszahl aktualisieren

Der Folgebau mit dem erweiterten Editor und Dateiexport belegt 2.229.200 von 3.342.336 Byte. Der aktive Programmbereich hat 1.113.136 Byte Reserve. Die Programmdatei auf dem Ampel-C5 wurde bytegenau bestätigt. WLAN und Geräteprofile blieben erhalten. Nach dem Neustart wurden beide Leisten automatisch erkannt und die Zugänge über eine manuelle Abfrage bestätigt.

- Die beiden Profile wurden aus dem C5 im Browser exportiert, einzeln als Entwurf geöffnet und unverändert gespeichert. Der erneute Export enthielt dieselben Geräte- und Profilwerte. Eine Auswahl mit unpassender Kapazität war deaktiviert.
- Die LSC meldete beim erneuten Auslesen 36 Gruppen. Der Entwurf mit 20 verwendeten Abschnitten blieb bestehen. Ein Wechsel auf 45 Gruppen wurde separat mit einer simulierten Antwort im Browser geprüft. Eine physische Verlängerung wurde nicht montiert.
- Ein freier Farbton von 173 Grad wurde im Browser in die Startfolge aufgenommen und in der Vorschau geprüft. Die Speicheranfrage dieses abweichenden Entwurfs wurde vor der Übertragung abgefangen. Am C5 blieben die beiden Standardabläufe bestehen.
- Bei 320, 390 und 1280 Pixeln Breite liefen die Bedienproben ohne horizontales Überlaufen. Der aktualisierte lokale Webinstaller bestand die Paketprüfung in Chrome.

## Reaktionszeit der Tapo L920-5

Auf dem Ampel-C5 wurde der vorherige Stand (2.229.200 Byte) mit dem Folgebau (2.231.024 Byte) verglichen. Die Messung verwendet dieselben sechs Farbwechsel von Grün über verschiedene Blau- und Türkistöne bei 50 Prozent Helligkeit. Erfasst wurde die Zeit über die lokale HTTP-Schnittstelle des C5 einschließlich WLAN. Die Lichtabgabe wurde nicht optisch vermessen.

| Prüfung | Vorher | Nachher |
| --- | ---: | ---: |
| Median von sechs Farbwechseln mit Rücklesen des Farbwerts | 1440 ms | 175,5 ms |
| Median bis zur Gerätequittung im Schnellmodus | – | 133,5 bis 134,5 ms |
| Erste beobachtete Quittung der lokalen 50-Zonen-Probe | 808 ms | 297 und 319 ms |

Im Schnellmodus wurden die sechs Farben zusätzlich per separater Zustandsabfrage bestätigt. Die erste Taste nach mehr als 90 Sekunden Pause benötigte auf dem C5 32 ms für die Anmeldung und 114 ms bis zur Quittung. Im Browser führten fünf weitere Eingaben mit 100 ms Abstand in zwei Versuchen jeweils zu vier Übertragungen. Die zuletzt gewünschte Farbe Grün wurde beide Male zurückgelesen.

Bei 400 ms Schrittabstand bestätigte die Tapo alle sieben Bilder der Startampel. Die Auslesung des letzten Zonenbildes ergab 50 grüne Zonen. Anschließend wurden der einheitliche grüne Ausgangszustand mit 50 Prozent Helligkeit und beide unveränderten Streckenprofile bestätigt. 64 automatisierte Tests bestanden. Der lokale Webinstaller wurde für das geänderte Programm neu erzeugt und im Browser geprüft.
