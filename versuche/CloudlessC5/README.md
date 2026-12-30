# Erster Verbindungstest mit dem ESP32-C5

Dieser eigenständige Test übernimmt die WLAN-Erkennung, die Prüfung des Einrichtungszugangs und die erste Bluetooth-Anfrage aus Tuya Cloudless. Er prüft die Erreichbarkeit der LSC 3200654.1. Das Programm überträgt keine Heimnetz-Zugangsdaten, erzeugt keinen Geräteschlüssel und schaltet das Licht nicht.

## Ergebnis am ESP32-C5 mit 8 MB

Vor dem Blinken fand der C5 in 35 vollständigen Messrunden weder ein passendes Einrichtungs-WLAN noch die Produktkennung. Während des schnellen Blinkens erschien die Kennung `zptxb3enehf8a1uz` im Bluetooth-Signal. Gleichzeitig erschien ein offenes WLAN mit passendem Namensanfang.

| Prüfung | Beobachtung |
| --- | --- |
| Zugangspunkt | Zwei WLAN-Verbindungen gelangen. Die Adressen stimmten nicht überein. Das WLAN wurde anhand des Zeitpunkts und des einzigen passenden Kandidaten zugeordnet. |
| Feste Adresse im Projekt | Das Gateway wich von der in der Vorlage erwarteten Adresse ab. Der erste Lauf übersprang die HTTP-Abfrage deshalb. |
| Tatsächlich zugewiesenes Gateway | Beim zweiten Lauf erreichte der C5 das WLAN. Beim HTTP-Test am lokalen Gateway traf keine bestätigte HTTP-Antwort ein. |
| Bluetooth-Dienst der Leiste | Der C5 fand FD50 und die beiden erwarteten Kanäle. |
| Erste Anfrage über Bluetooth | Zwei Sendeversuche mit jeweils zehn Sekunden Wartezeit blieben ohne Benachrichtigung, einer davon nach einem Neustart des C5. Bei einem weiteren Verbindungsversuch dazwischen kam der Bluetooth-Link nicht zustande. |

Die Versuche endeten vor der Übermittlung von Heimnetz-Daten und vor einer Aktivierung. Es wurde kein Schaltbefehl gesendet. Die Messung belegt die Grenze dieser Portierung. Die Ursache der ausbleibenden Antwort ist offen.

### Folgemessungen am Rückkanal

Der C5 hat die Einstellung für Bluetooth-Benachrichtigungen vor und nach dem Abonnieren sowie am Ende des Wartefensters ausgelesen. In allen fünf Folgemessungen wechselte sie von aus auf an und blieb eingeschaltet. Die Verbindung blieb jeweils 15 Sekunden bestehen. Weder der NimBLE-Ereigniszähler noch der registrierte Empfänger meldeten einen Eingang. Die ausgehandelte MTU betrug 247 Byte.

| Aufteilung | Schreiben | Bestätigungen der Leiste | Antwort |
| --- | --- | --- | --- |
| Tuya Cloudless, zwei Teile | Ohne Quittung | Nicht angefordert | Keine |
| Tuya Cloudless, zwei Teile | Mit Quittung | 2 von 2 | Keine |
| SDK-Referenz, zwei Teile | Mit Quittung | 2 von 2 | Keine |
| SDK-Referenz, zwei Teile | Ohne Quittung | Nicht angefordert | Keine |
| SDK-Referenz, ein Teil | Mit Quittung | 1 von 1 | Keine |

Eine Bluetooth-Schreibbestätigung belegt die Annahme durch den Bluetooth-Dienst. Sie sagt nichts darüber aus, ob das Kopplungsprotokoll die Nachricht akzeptiert hat.

### Abgleich der Nachrichten

Der C5-Code erzeugte bei 256 synthetischen Eingaben dieselben 512 Teile wie die [JavaScript-Vorlage](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/custom_components/tuya_cloudless/pairing_ui/app.js). Ein [veröffentlichter Stand des Tuya BLE SDK](https://github.com/hjytry/tuya-ble-sdk/blob/815c07120e96372e8746e9d01a21381a8fdd8655/sdk/src/tuya_ble_mutli_tsf_protocol.c#L377-L488) interpretiert die Teilezahl im ersten Paket als Gesamtlänge. Dieser Empfänger schloss die Nachricht daher nach 2 von 26 Bytes ab. Mit der Aufteilung des SDK kamen beim Offline-Vergleich jeweils 26 von 26 Bytes an. Welche SDK-Version die Leiste tatsächlich verwendet, ist unbekannt. Die Korrektur allein brachte auf der Hardware keine Antwort.

Der [Offline-Test](../../tests/test_cloudless_transport.py) verwendet feste Referenzwerte der beiden oben verlinkten Stände. Die 16 Eingabebytes sind für Testfall i und Byteposition j jeweils (i + 17 × j) modulo 256. Die SDK-Referenzen beginnen pro Testfall mit einer neuen Sitzung. Aus dem Projektstamm mit einem C++17-Compiler ausführen.

```sh
python3 -B -m unittest discover -s tests -p test_cloudless_transport.py -v
```

## Herkunft

Grundlage ist [Tuya Cloudless, Stand 55a29f1](https://github.com/11z4t/tuya-cloudless/tree/55a29f18472010ee171947407d07e97b5e429f5f) unter der beiliegenden [MIT-Lizenz](LICENSE-Tuya-Cloudless.txt). Auf dem C5 laufen die für Arduino-ESP32 angepassten Teile.

- Der [WLAN-Filter](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/custom_components/tuya_cloudless/pairing_server.py#L198-L226) kennt acht Präfixe. Zwei zusätzliche LSC-Präfixe werden getrennt gezählt.
- Der [erste Verbindungstest](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/custom_components/tuya_cloudless/pairing_ui/app.js#L1498-L1526) prüft per HTTP HEAD, ob der erwartete Einrichtungszugang antwortet. Die Vorlage erwartet `192.168.4.1`. Der C5 vergleicht diesen Wert mit der tatsächlich zugewiesenen Adresse und testet nur das zugewiesene private Gateway im selben Subnetz. Er unternimmt höchstens drei kurze Verbindungsversuche über Port 80 und folgt keinen Weiterleitungen.
- Der C5 erfasst den Bluetooth-Dienst FD50. In getrennten Prüfungen kann er die beiden vom [Projekt verwendeten Kanäle](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/custom_components/tuya_cloudless/pairing_ui/app.js#L1676-L1717) abfragen und die reguläre erste Verbindungsanfrage senden.

## Ablauf des Versuchs

Der Versuch verwendet einen eigenen Sketch und ersetzt während des Tests das bisherige Programm auf dem C5. Das Board braucht keinen Tastendruck. Die Firmware startet im Ruhezustand.

1. Über die serielle USB-Verbindung mit 115200 Baud und Zeilenende LF antwortet der Sketch auf `STATUS` und auf den Filtertest `CHECK`.
2. Der lokale Prüfstand sendet `START` mit der bekannten sechs Byte langen WLAN-Adresse des Geräts in zwölf Hexadezimalstellen. Die Adresse bleibt auf dem C5 nur im Arbeitsspeicher. Gerätespezifische Daten gehören nicht in das Repository.
3. Der C5 vergleicht die Zugangspunkte im 2,4-GHz-Band mit dieser Adresse. Zusätzlich berücksichtigt er bei bestätigter Produktkennung die aktuelle Bluetooth-Adresse, eine Änderung des lokalen Adressbits und eng benachbarte Geräteadressen. Der Adressvergleich liefert lediglich einen Hinweis auf die Zuordnung.
4. `STOPP` oder das Ende des fünfminütigen Fensters beendet den Versuch. Während eines Verbindungsversuchs greift der Stopp nach dem laufenden Schritt.

Für den zeitlich abgestimmten Versuch gibt es zusätzlich `FENSTER` mit demselben Adressparameter. Nur verwenden, wenn bei der Vergleichsmessung kein passendes WLAN sichtbar war und anschließend genau eine eigene Leiste in den Kopplungsmodus versetzt wurde. Wenn die Adressen voneinander abweichen, darf der Test in diesem Modus auch das einzige offene passende WLAN prüfen, sofern es wiederholt zusammen mit der Produktkennung erkannt wurde. Diese zeitliche Zuordnung ist kein sicherer Identitätsnachweis. Der Sketch sendet ausschließlich die Erreichbarkeitsanfrage.

Die separaten Bluetooth-Tests verwenden denselben Adressparameter. Das WLAN des C5 bleibt dabei ausgeschaltet. In der Messrunde muss genau ein Gerät mit dem Dienst FD50 und der Produktkennung der Leiste erkannt werden. Der C5 schließt die Verbindung nach dem Versuch. Er gibt keine Nachrichteninhalte oder Adressen aus.

| Betriebsart | Funktion |
| --- | --- |
| `PROFIL` | Prüft Dienst und Kanäle. |
| `HELLO` | Sendet die erste Anfrage wie im Originalprojekt. Die Empfangsbereitschaft wird zusätzlich geprüft. |
| `QUITTUNG` | Sendet dieselbe Anfrage mit Bluetooth-Schreibbestätigung, sofern die Leiste diese unterstützt. |
| `TRANSPORT` | Behält den Nachrichteninhalt bei und verwendet für die Aufteilung das Format der verglichenen SDK-Fassung. Diese Option prüft nur, ob eine Antwort eintrifft. |
| `DIREKT` | Verwendet dieselbe Aufteilung ohne Bluetooth-Schreibbestätigung. |
| `MTU` | Überträgt die Anfrage mit dem SDK-Format in einem einzigen bestätigten Schreibvorgang, wenn die ausgehandelte MTU ausreicht. |

Vor der ersten Anfrage liest der C5 die Benachrichtigungseinstellung des Rückkanals vor und nach dem Abonnieren zurück. Er prüft die Zuordnung zum Rückkanal in der Arduino-Bibliothek und zählt die Bluetooth-Ereignisse zusätzlich direkt in NimBLE. Die Wartezeit für die Folgemessungen beträgt 15 Sekunden. Die Firmware verwendet einen frischen Zufallswert pro Anfrage.

## Ergebnisse richtig einordnen

| Meldung | Bedeutung |
| --- | --- |
| `FUNK=1` | Der C5 empfängt WLANs in der Umgebung. |
| `AP`, `LSC` | Anzahl der WLANs, deren Namen den jeweiligen Filtern entsprechen. |
| `MATCH`, `EXAKT`, `OFFEN` | Anzahl passender, exakt übereinstimmender und offener Kandidaten. |
| `FD50=1` | Ein Gerät wirbt mit dem Bluetooth-Dienst. Das allein identifiziert die Leiste nicht. |
| `WLAN=1` | Der C5 ist mit dem ausgewählten Zugangspunkt verbunden. |
| `GATEWAY=1` | Das Gateway entspricht der in Tuya Cloudless fest eingetragenen Adresse. |
| `LOKAL=1` | Die zugewiesene Gateway-Adresse ist privat und liegt im lokalen Subnetz. |
| `HTTP=1` | Das Gateway antwortet auf HTTP. Auch eine Fehlerantwort kann die Erreichbarkeit bestätigen. |
| `BLELINK=1`, `DIENST=1` | Der C5 konnte die Bluetooth-Verbindung aufbauen und den Dienst finden. |
| `SCHREIBKANAL=1`, `MELDEKANAL=1` | Der Dienst bietet die vom Projekt erwarteten Eigenschaften an. |
| `ANFRAGE=1` | Der Bluetooth-Stack des C5 hat die beiden Teile der ersten Anfrage zum Senden angenommen. |
| `ANTWORT=1`, `FORMAT=1` | Der C5 hat eine Mitteilung erhalten und sie entsprach dem erwarteten Rahmenformat. |

Ohne bestätigten Kopplungsmodus liefert die Messung nur einen Vergleichswert. Ein erfolgreich erreichter Zugang wäre ein Zwischenschritt. Erst eine abgeschlossene Einrichtung und eine bestätigte Schaltung würden die vollständige Steuerung belegen.
