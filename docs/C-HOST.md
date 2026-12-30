# Lokale Schnittstelle der C5 Ampel

## Automatische Startampel im lokalen Teststand

Der C-Host sendet aus seiner Rennschleife per UDP-Unicast an Port 5017 des eingerichteten C5. Beide IPv4-Adressen bleiben im jeweiligen Flash gespeichert. Die Einrichtung erfolgt über [die Weboberflächen beider Geräte](C5-HOME.md#c-host-über-wlan-verbinden). Für die Lampensteuerung wird kein Browser benötigt.

Die Zuordnung ist an ein vertrauenswürdiges lokales Netz gebunden. Standardmäßig ist der Port geschlossen. Der C5 lauscht ausschließlich auf seiner Heimnetzadresse und filtert die Quelladresse. Diese Filterung bietet keine kryptografische Authentifizierung. Das Paket enthält weder Gerätezugänge noch Fahrer- oder Spieldaten.

Ein Beispiel für einen Farbwechsel

```json
{"type":"chost.light","v":1,"boot":123,"seq":4,"color":"green","time":1800000000}
```

- `boot` bezeichnet einen Senderstart, `seq` die laufende Nummer. Der Empfänger ignoriert ältere Nummern. Bei Wiederholungen derselben Nummer sendet er den letzten Bearbeitungsstand zurück, ohne den Lampenbefehl zu wiederholen. Bleibt die erste Bestätigung aus, versendet der C-Host das Paket nach 100 und 200 ms noch einmal.
- `prepare` öffnet die Verbindung und liest den Zustand. `red`, `yellow`, `green` und `off` steuern die zugeordneten Startampeln. Ein optionales ganzzahliges Feld `sector` von 1 bis 3 begrenzt das Ziel auf die jeweils aktivierten Sektorleuchten. Bei fehlendem Feld oder 0 gilt das bisherige allgemeine Signal. Der aktuelle C-Host nutzt diese Erweiterung noch nicht. Die optionale Angabe `time` ist die Unixzeit in Sekunden. Für Farbbefehle benötigt die Leiste eine gültige Zeit. Der C5 kann sie nach seinem Neustart vom C-Host übernehmen.
- `chost.ack` bestätigt mit derselben Start- und Laufnummer den Empfang (1), den Versand (2), den passenden Zustand oder die erfolgreiche Vorbereitung (3) oder einen Fehler (4). Der C-Host wartet für den nächsten Farbwechsel nicht auf diese Nachrichten. Die Zeitnahme bleibt unabhängig.
- Auf dem C-Host zeigt `GET /track-light?json=1` die letzte Messung an. `receivedUs` ist die Zeit bis zur ersten Antwort des C5, `forwardUs` die Bearbeitungszeit auf dem C5 bis zum Lampenversand, `roundTripUs` die Gesamtzeit bis zur passenden Antwort inklusive Rückweg. Alle drei Werte sind in Mikrosekunden. `ackMs` und `confirmedMs` beziehen sich auf den Lampenversand und sind in Millisekunden. −1 bedeutet, dass die Meldung fehlt. Der Farbtest hält drei Messungen unter `samples` bereit. `at` gibt den Startzeitpunkt der jeweiligen Farbe in Millisekunden ab Rot an.

Der Empfänger verarbeitet Datagramme bis 1200 Byte. Bei einem zweiten allgemeinen `red` desselben Senderstarts mit neuer Sequenznummer und `phase` 2 läuft der bereits begonnene rote Aufbau weiter. Der C5 startet die roten Felder dabei nicht neu.

## Automatische Adresssuche

`Adresspflege.h` sucht bekannte Geräte im Heimnetz nach dem WLAN-Start, nach Fehlern und im Leerlauf rund 90 Sekunden nach Abschluss der vorherigen Suche. Der Vorgang gibt Rennsignalen und der Einrichtung Vorrang. Pro Profil ist ein Suchfenster von bis zu 7,2 Sekunden vorgesehen. Eine geänderte Adresse muss eindeutig sein und die lokale Zustandsabfrage bestehen. Der C5 speichert den bestätigten Eintrag und erhöht die Listenrevision. Eine bestehende Sitzung mit alter Adresse darf für die nächste Ausgabe nicht wiederverwendet werden.

Die Weboperation `locateAll` startet eine Prüfung aller unterstützten Profile mit der aktuellen `rev`. Über `locateState` liefert der C5 `running`, `rev` und `states` nach Geräteplatz. Die Werte bedeuten 0 ungeprüft, 1 Suche, 2 im WLAN gemeldet, 3 Zugang bestätigt, 4 neue Adresse gespeichert, 5 keine Meldung, 6 mehrdeutig oder belegt und 7 Fehler. Die manuelle Suche prüft den Zugang auch bei unveränderter Adresse. Bei einer geänderten Revision die Geräteliste neu laden.

## Treiber und Rennlogik

- `Rennplan.h` beschreibt unabhängig vom Netzwerk die Geometrie, Schritte und Rennphasen. `Profil::bereich` übersetzt die Zuordnung in eine 64-Bit-Maske. Die erste Zone ist Bit 0. Ein Bild enthält die Betriebsart, Maske, Farbton, Helligkeit und Controllerkapazität.
- `Streckenprofile.h` liest und validiert die Profile pro Speicherplatz. Die alten Flash-Einträge `startlicht1` und `tapoAmpel…` werden bei fehlendem neuem Eintrag eingelesen. Beim ersten Speichern schreibt der C5 das neue Format in einen separaten Eintrag und liest es zur Kontrolle zurück. Bei Entfernen eines Profils verhindert ein leerer neuer Eintrag die erneute Übernahme einer alten Belegung.
- `Streckensignal.h` prüft Absender, Nummer und Ereignis. `Startampel.h` verwaltet die unabhängigen Abläufe der Empfänger. Das gemeinsame Testsignal bereitet vor dem ersten Schritt die Verbindungen vor. Ein Fehler einer Leiste erscheint in deren Status.
- `Lichttreiber.h` entscheidet über die unterstützten Gerätearten, validiert die Controllerkapazität und übersetzt Bilddaten in das jeweilige Protokoll. Die erste zugeordnete Tuya-3.5-Leiste nutzt die schnelle Direktverbindung. Weitere Ausgaben laufen über eine begrenzte Warteschlange mit eigenen Sitzungen. Bei Überlast gilt das neueste fällige Bild. Mehrere Leisten sind dadurch keine Garantie für optisch gleichzeitige Wechsel.

Um einen neuen Hersteller aufzunehmen, im Geräteteil dessen Zugang und Fähigkeiten beschreiben. Im Treiber Kapazitätsprüfung, Lesen, Testbild und Versand implementieren. Der Treiber muss Einfarbbetrieb, gezielte Zonen und das Verhalten bei Schwarz wahrheitsgemäß melden. Die Rennlogik bleibt davon unabhängig. Die reale Hardwareprüfung steht pro Modell separat an.

## Startprofil auf dem C5

Die Zuordnung steht im Flash des Empfängers. Ein einzelnes `red` startet den kumulativen Aufbau mit bis zu fünf Feldern oder die gespeicherte eigene Folge. Ein neues Signal beendet oder übersteuert den bisherigen Aufbau. Beim regulären Start dauert die rote Phase rund zwei Sekunden. Der C5 gibt das Rennen nie selbst frei. Für die Varianten ohne Gelb bleibt Rot bis `green` stehen. Bei den Varianten mit Aus schaltet `green` die Leiste aus. Außerhalb eines roten Starts folgen Gelb und Grün direkt den Rennsignalen. `off` bricht den Aufbau ab. Ein `prepare` verwirft den bisherigen Ablauf und bereitet die Verbindung vor.

Die L920-5 erhält je Schritt eine statische Szene mit 50 HSV-Werten über `set_lighting_effect`. Die Zonen 0 bis 49 im Protokoll entsprechen 1 bis 50 im Dialog. Außerhalb der Maske setzt der C5 `[0,0,0]`. Der C5 verwendet für die Folge dieselbe KLAP-Sitzung. Der Verbindungsaufbau zählt nicht zur Dauer des ersten roten Feldes. Arbeitet der Controller noch am vorigen Bild, erhält er anschließend das neueste fällige Bild. Bei zu langsamer Verbindung können so Zwischenschritte entfallen. Die Zeitnahme bleibt beim C-Host.

Für die Quittung am C-Host zählt das erste vom C5 angenommene Ziel in Speicherreihenfolge. Stufe 2 bestätigt die Übergabe an den Treiber. Bei `prepare` wartet Stufe 3 auch das Ende der übrigen Vorbereitungen ab. Für den Erfolg jedes einzelnen Ziels dient `raceState`. Für beide Leisten getrennt gibt `stripState` per Geräte-ID Auskunft über das zuletzt gesendete Muster. Bei der Tapo prüft `stripPaint` mit `get_lighting_effect` alle 50 Zonen. `stripInfo` nennt für lesbare statische Bilder die Anzahl der Zonen mit Helligkeit null in `dark`.

Für eine Gruppe über Datenpunkt 61 meldet Stufe 3 die Empfangsquittung des Controllers. Dabei bleibt `confirmedMs` bei −1. Die einzelnen Farben lassen sich bei der getesteten Leiste nicht auslesen. `ackMs` ist die Zeit bis zur Quittung des letzten übertragenen Befehls. Die roten Folgeschritte laufen unabhängig von der Empfangsquittung. Der C5 hält den Controllerwert für die Paketgröße getrennt von der sichtbaren Abschnittszahl. Zum Start setzt er per Datenpunkt 24 eine blaue Grundfarbe mit 1 Prozent Helligkeit. Datenpunkt 61 adressiert die aufleuchtenden Abschnitte. Aus schaltet über Datenpunkt 20 die ganze Leiste aus.

`stripInfo` liefert bei einem eingerichteten Profil zusätzlich `plan`. Die Reihenfolge in `map` entspricht den sichtbaren Abschnitten ab `geometry.first`, standardmäßig Nummer 1. Null lässt einen Abschnitt im roten Aufbau aus. Werte von 1 bis 5 gruppieren beliebige Abschnitte. `interval` beträgt 100 bis 400 Millisekunden oder 0 für alle zugleich. `finish` entspricht der Reihenfolge in der [Ablauftabelle](C5-HOME.md#startampel-einrichten), beginnend bei 0. `mappedOnly` begrenzt Gelb und Grün auf belegte Abschnitte. `level` ist die Helligkeit in Prozent und `enabled` aktiviert das Profil für Rennsignale.

`stripTry` verwendet einen Entwurf ohne Speichern, `stripState` zeigt den Fortschritt und `stripStop` beendet die Probe. `stripSave` schreibt den überprüften Plan und erhöht die Revision. `stripInfo`, `stripState` und `stripSave` verwenden `action` 0, `stripTry` verwendet 3 und `stripStop` verwendet 1. Bei Test und Speicherung zusätzlich die Planfelder und `groups` aus der aktuellen Leistenabfrage auf oberster Ebene senden. Alle Aufrufe benötigen die aktuelle `id`, `rev` und `time`.

Über `stripStored` lässt sich ein vorhandener Plan ohne Geräteabfrage lesen. `stripPreview` übernimmt dieselben Eingabedaten wie `stripTry` mit `action` 0. Die Antwort `frames` enthält pro Bild den Zeitpunkt `ms`, die Phase `phase`, den Schritt `step`, die Farbe `h`, die Helligkeit `level` und `zones` als Zeichenfolge aus Nullen und Einsen ab Abschnitt 1. Es wird kein Lichtbefehl versendet. Mit `stored: true` akzeptiert `stripSave` bei ausgeschalteter Leiste nur die bereits bestätigte Controllerkapazität.

### Maße, eigene Schritte und gemeinsame Tests

Die Felder `geometry` und `program` stehen neben `plan` in `stripInfo`. Beim Speichern oder Testen werden sie zusammen mit den bisherigen Planfeldern gesendet. Ohne diese Angaben gilt das Standardprofil. Die Geräteliste liefert die Fähigkeiten `raceCapable`, `zones` und `black`.

```text
geometry = { first: 1, lengthMm: 5000, widths: [], offsetMm: 0, totalMm: 0 }
program  = { yellow: 53, green: 130, sector: 0, steps: [] }
```

`first` ist die erste physische Nummer ab 1. Die Länge von `map` bestimmt die Anzahl. Breiten sind optional und müssen in Millimetern genau die verbaute Länge ergeben. Bei einer Teilstrecke müssen Anfang und Länge in die Gesamtlänge passen. Die Oberfläche berechnet bei **Nach Länge** die Zuordnung anhand der Mittelpunkte. Die gespeicherte Zuordnung ist maßgeblich. Eine Teilstrecke darf mit einem späteren Feld beginnen.

`steps` enthält bis zu zwölf Objekte mit `h` (−1 für Aus, sonst 0–359), `ms` (100–5000), `level` (1–100) und `target` (0 für den gewählten Umfang, 1–5 kumulativ, 6–10 für einzelne Felder). `sector` im Profil ist der Modus 0 für manuell, 1 für allgemeine und gezielte Signale, 2 für gezielte Signale. Die Sektornummer kommt aus der Geräterolle.

Die lokalen Operationen `raceTest`, `raceState`, `raceStop` und `sector` verwenden die aktuelle Listenrevision `rev` und `time`. `sector` verlangt zusätzlich die Nummer `sector` von 1 bis 3 und `color` mit `red`, `yellow`, `green` oder `off`. Die Antwort enthält `lights` mit dem Zustand je angesprochenem Geräteplatz.

## Manuelle HTTP-Steuerung

Die Streckenansicht des C5 verwendet die folgenden HTTP-Aufrufe.

## Ziele ermitteln

Im selben vertrauenswürdigen Heimnetz per HTTP an `http://smart-c5.local/api` oder an die lokale IPv4-Adresse des C5 senden. Methode `POST`, Header `Content-Type: application/json` und `X-C5: 1`. Das Feld `time` ist die aktuelle Unixzeit in ganzen Sekunden. Alle Zahlen in den folgenden Anfragen sind Beispiele. Für einen echten Aufruf Zeit, Revisionsnummer und Kennung zur Laufzeit setzen.

```json
{"op":"overview"}
```

Die Antwort enthält `online`, `listOk`, `rev` und `devices`. Nur bei erfolgreicher WLAN-Verbindung und lesbarer Geräteliste fortfahren. Aus den Profilen genügen `role`, `id` und `kind`. Keine Zugangsdaten übertragen und die Antwort nicht protokollieren.

| role | Funktion |
| --- | --- |
| 0 | Reserve, keine Rennsignale |
| 1 | Startampel |
| 2 | Sektor 1 |
| 3 | Sektor 2 |
| 4 | Sektor 3 |

Die Zuordnung steht am C5. Eine Funktion kann mehrere Leuchten haben. Die Zielkennung `id` darf auch 0 sein. Nach einem Neustart oder einer Änderung der Profile eine neue Übersicht abrufen. Eine veraltete Revision führt zur Ablehnung der Anfrage. Der C5 vergibt Geräteplätze nach dem Löschen erneut.

## Zustand lesen

```json
{"op":"read","id":0,"rev":123,"action":0,"time":1800000000}
```

`on` bedeutet 0 für aus, 1 für an und −1 für ungeprüft. Ein Eintrag in der Übersicht kann noch ungeprüft sein. `read` fragt die Leuchte ab und verändert sie nicht.

## Manuelles Testsignal

Nur ein RGB-Profil mit `kind: 1` unterstützt Farbsignale. Der folgende Aufruf setzt die ausgewählte Leuchte auf Rot mit 50 Prozent Helligkeit.

```json
{"op":"set","id":0,"rev":123,"action":3,"h":0,"s":100,"v":50,"time":1800000000}
```

Die Oberfläche sendet die Farbtöne 0 für Rot, 53 für Gelb, 130 für Grün und 240 für Blau. `s` ist die Sättigung von 0 bis 100 und `v` die Helligkeit von 1 bis 100. Zum Ausschalten `action: 1` verwenden. `action: 2` schaltet ein. Bei Dimmern mit `kind: 2` lässt sich mit `action: 5` die Helligkeit setzen. Schalter mit `kind: 0` unterstützen ausschließlich An und Aus.

Die Antwort enthält den gemeldeten Zustand. HTTP 409 erfordert eine Prüfung der Zuordnung, HTTP 502 bedeutet fehlende Bestätigung und HTTP 503 fehlende Betriebsbereitschaft. Nach einem Timeout kann die Leuchte bereits geschaltet haben. Zuerst den Zustand lesen und überholte Signale verwerfen.

## Schnelle Farbwechsel mit Tapo

Für Tapo-RGB-Leuchten (`type` 3, `kind` 1) verwendet die Weboberfläche `fast: true`. Bei `set` mit Aus, Farbe oder Weiß wartet sie auf die Antwort zu `set_device_info`. Eine akzeptierte Anforderung liefert HTTP 200 mit `ack: true`, `confirmed: false`, `warm`, `connectMs` und `ackMs`. `warm` kennzeichnet die Wiederverwendung einer bestehenden Sitzung. Die Zeiten erfassen den Verbindungsaufbau und die Anfrage bis zur Quittung ab dem C5. Die Antwort enthält keinen ausgelesenen Farbwert. Für eine unabhängige Zustandsprüfung dient `read`. Ohne `fast` liest der C5 den Zustand direkt nach dem Schalten zurück. Nur wenn noch ein anderer Zustand gemeldet wird, fragt er zeitversetzt erneut ab.

Die Webbedienung und der Abschnittstest nutzen eine gemeinsame Sitzung je zuletzt ausgewähltem Ziel. Geräteplatz, IP-Adresse und Listenrevision müssen übereinstimmen. Nach 90 Sekunden Inaktivität endet die Wiederverwendung. Die Rennsteuerung hat eigene Sitzungen und setzt die Übergangszeit jedes statischen Zonenbildes auf 0. Die lokale Adressprüfung baut weiterhin eine eigene Verbindung auf. Bedienung und Zugangsdaten bleiben getrennt.

## Schnelle Farbfolge mit Tuya 3.5

Für eine Farbleuchte mit `type: 1` und `kind: 1` in den Anfragen `read` und `set` das zusätzliche Feld `fast: true` verwenden. Die Streckenansicht nutzt diesen Weg bereits. Der C-Host bleibt ein eigenes Projekt. Bei der Vorbereitung auf den Start kann ein einzelnes `read` die Verbindung vorab öffnen. Der C5 hält sie ab der letzten Bedienung bis zu 90 Sekunden bereit. Bei längeren Pausen oder nach einem Wechsel zu einer anderen Tuya-Leuchte ist ein neuer Verbindungsaufbau erforderlich.

```json
{"op":"set","id":0,"rev":123,"action":3,"h":130,"s":100,"v":50,"time":1800000000,"fast":true}
```

Der C5 antwortet nach Übergabe an die lokale TCP-Verbindung mit HTTP 202. Die Antwort enthält `sent`, `ticket` und `sendMs`. Das ist der Versandzeitpunkt auf dem C5. Der nächste Befehl für die Leuchte kann direkt folgen. Fehlende Antworten niemals durch automatisches Wiederholen eines Schaltbefehls ausgleichen.

```json
{"op":"signalStatus","id":0,"rev":123,"ticket":7}
```

Zur Prüfung das tatsächlich zurückgegebene Ticket verwenden. Der C5 hält das Ergebnis der letzten Auswahl bereit. Solange `confirmed` falsch ist, steht die Zustandsbestätigung aus. Die Weboberfläche prüft sie nach dem letzten Klick im Hintergrund. Bei Erfolg liefert der C5 die gemeldeten Farbwerte. `ackMs` gibt die Zeit vom Versand bis zur Empfangsquittung an und `confirmedMs` die Zeit bis zur passenden Zustandsmeldung. Der Wert −1 bedeutet, dass der jeweilige Nachweis aussteht. Ein überholtes Ticket führt zu HTTP 409, eine fehlende Bestätigung zu HTTP 502.

Ohne `fast` sowie bei den anderen Profilen bleibt die bisherige synchrone Antwort erhalten. Die Rennzeitnahme darf weder vom Eintreffen einer Antwort noch vom sichtbaren Farbwechsel einer WLAN-Leuchte abhängen.

## Messung am separaten ESP32-C5

Getestet wurde mit der LSC-Leiste bei 50 Prozent Helligkeit. Ein Durchlauf mit vier einzelnen Farbwechseln bei bestehender Verbindung ergab folgende Zeiten.

| Messstrecke | Median | Bereich |
| --- | --- | --- |
| HTTP-Aufruf bis zur Versandmeldung des C5 | 22,5 ms | 21–25 ms |
| Bearbeitungszeit im C5 ab Beginn des direkten Versands | 2 ms | 1–2 ms |
| Versand bis zur Empfangsquittung der Leiste | 37 ms | 23–57 ms |
| Versand bis zur passenden Zustandsmeldung | 135 ms | 106–246 ms |

Nach elf Sekunden Pause übergab der C5 vier aufeinanderfolgende Farbaufträge in insgesamt 92 ms an die Verbindung. Die Leiste bestätigte den letzten Zustand 98 ms nach dem letzten Versand. Im Mobilbrowser-Test wurden zwei Aufträge im Abstand von 73 ms gesendet. Diese Zeiten beschreiben die Kommunikation im verwendeten WLAN. Die optische Reaktionszeit und die Sichtbarkeit einzelner Zwischenfarben wurden nicht gemessen.

## Messung mit einem echten C-Host und einer LSC 3200654.1

Zwei ESP32-C5 mit je 8 MB, Leiste bei 50 Prozent Helligkeit. Sechs einzeln am C-Host ausgelöste Farbwechsel und drei vom C-Host selbst getaktete Farben. Die Verbindung zur Leiste war vorbereitet. Alle neun Befehle wurden beim ersten UDP-Versuch bestätigt. Die Messwerte schließen die Rückmeldungen ein und dürfen nicht addiert werden.

| Messstrecke | Median | Bereich |
| --- | --- | --- |
| C-Host bis erste Antwort des C5 | 7,6 ms | 6,4–17,4 ms |
| Bearbeitung auf dem C5 bis zum Lampenversand | 3,7 ms | 3,4–3,8 ms |
| Lampenversand bis Empfangsquittung am C5 | 108 ms | 84–119 ms |
| Lampenversand bis zur passenden Zustandsmeldung am C5 | 300 ms | 131–419 ms |
| C-Host bis zur bestätigten Farbe zurück am C-Host | 310 ms | 194–441 ms |

Nach den Neustarts blieben die Adressen erhalten. Die Testfolge lief mit einem einzigen Startbefehl und ohne nachfolgende Browseranfragen. Rot wurde bei 0 ms gesendet, Gelb bei 1000 ms, Grün bei 2001 ms. Die zugehörigen Zustandsmeldungen lagen 285, 310 und 441 ms nach dem jeweiligen Versand am C-Host vor. Die Leiste wurde abschließend wieder auf Gelb bei 50 Prozent eingestellt und ausgelesen. Die sichtbare Reaktion wurde nicht optisch vermessen.
