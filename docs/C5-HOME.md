# C5 Ampel für den C-Host

Der separate ESP32-C5 steuert die Startampel und optionale Sektoranzeigen über das lokale WLAN. Der C5 liefert auch die Weboberfläche aus seinem Flash. Er benötigt im laufenden Betrieb nur Strom.

## Neue Tapo L920-5 ins Heimnetz aufnehmen

Der C5 kann eine neue L920-5 im Werkszustand über ihr eigenes Einrichtungs-WLAN übernehmen. Die getestete L920-5(EU) unterstützt KLAP v2. Du benötigst dafür weder die Tapo-App noch ein TP-Link-Konto. Falls die Leiste bereits mit einer App eingerichtet ist, kannst du sie stattdessen mit den vorhandenen Zugangsdaten manuell hinzufügen.

1. Schalte die neue Leiste ein. Lass nur den gewünschten Lichtstreifen im Einrichtungsmodus. Dein Handy bleibt im Heimnetz des C5.
2. Öffne [C5 Ampel](http://smart-c5.local/) und wähle **Import → Neue Tapo L920-5 einrichten → Leiste suchen**. Das geht auch über **Leuchte hinzufügen**. Führe die Einrichtung zwischen zwei Rennen durch. Der C5 wechselt kurz das WLAN und empfängt in dieser Zeit keine Rennsignale.
3. Der C5 prüft das Modell und fragt die Leiste, ob sie dein Heimnetz sieht. Schlägt die Suche fehl, kontrolliere die 2,4-GHz-Abdeckung und wiederhole die Suche. Wähle einen Namen und die Funktion. **Reserve** lässt die bisherige Startampel unverändert.
4. Überprüfe Modell und Heimnetz. Mit **Mit WLAN verbinden und speichern** übergibt der C5 der Leiste die gespeicherten WLAN-Daten über die Einrichtungssitzung. Der C5 erzeugt eine eigene Anmeldung für diese Leiste. Vor der Übergabe sichert er das erforderliche Anmeldematerial im Flash und prüft es durch Rücklesen. Die Einrichtung verwendet derzeit die Zeitzone Europe/Berlin.
5. Die Leiste verlässt ihr Einrichtungsnetz. Der C5 sucht sie anhand von Gerätekennung und Hardwareadresse im Heimnetz. Erst nach erfolgreicher Anmeldung und Zustandsabfrage übernimmt er das Profil in die Geräteliste. Bei einer Unterbrechung wähle **Gespeicherte Einrichtung fortsetzen**. Der C5 nutzt die vorhandene Anmeldung, ohne die WLAN-Daten erneut zu senden.
6. Unter **Strecke** die Leiste auswählen und eine Farbe testen. Die Farbtasten steuern die ganze Tapo. Für die Zonensteuerung siehe [Startampel einrichten](#startampel-einrichten).
7. Unter **Leuchten → Stift** kannst du Namen, Rolle, Standort und Favorit ändern. **Im WLAN neu finden** prüft bei einem Adresswechsel die Identität und den gespeicherten Zugang. Bei einer fehlgeschlagenen Statusabfrage versucht der C5 dies auch selbst.

Der C5 speichert den zum Schalten benötigten lokalen Anmeldeschlüssel. Die exportierte Geräteliste enthält ihn nicht. Beim Löschen des Profils oder des Flash-Speichers geht dieser Zugang verloren. Dann kann eine Rücksetzung der Tapo für eine neue Einrichtung erforderlich sein. Die Ansteuerung erfolgt im Heimnetz. Der C5 blockiert keine eigenen Internetverbindungen der Leiste.

## Eine gespeicherte Leuchte im WLAN wiederfinden

**Leuchten → Jetzt prüfen** sucht alle bekannten LSC-Leuchten und die direkt über den C5 eingerichteten Tapo L920-5 im Heimnetz. Die Leisten bleiben in ihrer aktuellen Farbe. Für eine einzelne Leuchte geht das auch über den Stift und **Im WLAN neu finden**.

Nach dem Verbinden mit dem Heimnetz sucht der C5 automatisch. Im Leerlauf startet er die nächste Suche rund 90 Sekunden nach der letzten. Eine fehlgeschlagene Statusabfrage kann eine frühere Suche auslösen. Während eines Starts oder der Geräteeinrichtung wartet die Suche. Dafür muss kein Browser geöffnet sein.

| Anzeige | Was du tun kannst |
| --- | --- |
| Verbindung bestätigt | Die Leuchte antwortet mit dem gespeicherten Zugang. |
| Neue Adresse gespeichert | Der C5 hat die Adresse geprüft und im Flash übernommen. Du kannst direkt wieder testen. |
| Keine Meldung | Prüfe Strom und gemeinsames Heimnetz. Das Profil bleibt erhalten. Nach dem Einschalten die nächste Suche abwarten oder **Jetzt prüfen** wählen. |
| Zuordnung nicht eindeutig | Mehrere Geräte kommen infrage oder die Adresse gehört bereits zu einem anderen Profil. Prüfe die Zuordnung unter **Leuchten**. |
| Verbindung nicht bestätigt | Der C5 konnte die Übernahme nicht bestätigen. Prüfe die Erreichbarkeit und ob die Leuchte zurückgesetzt wurde. |

Der C5 vergleicht bei LSC die Gerätekennung und Protokollversion, bei der Tapo zusätzlich Modell und Hardwareadresse. Vor dem Speichern einer neuen Adresse liest er mit dem hinterlegten Zugang den Zustand. Ein früheres LSC-Profil ohne Gerätekennung muss dafür einmal unter seiner gespeicherten Adresse erreichbar sein. Hat sich diese schon geändert, hilft der erneute QR-Import. Ein ausgefallenes Startsignal wird nach dem Wiederfinden nicht nachträglich abgespielt.

## Ablauf bei ausgeschalteter Leiste bearbeiten

Öffne **Leuchten → Länge und Startablauf**. Für ein bereits geprüftes Profil lädt der C5 die gespeicherte Abschnittszahl. **Vorschau** spielt den Entwurf auf dem Bildschirm ab. **Auf C5 speichern** übernimmt Maße, Aufteilung und Ablauf auch bei ausgeschalteter Leiste. Die vom Controller gemeldete Höchstzahl der Abschnitte bleibt dabei unverändert. Für die erste Abfrage oder **Leiste testen** muss die Leiste eingeschaltet sein. Die Vorschau zeigt die beabsichtigte Aufteilung. Helligkeit und Reaktionszeit am echten Streifen können abweichen.

## Streckensignale testen

1. Im Heimnetz [C5 Ampel](http://smart-c5.local/) öffnen. Alternativ die lokale IPv4-Adresse des C5 aus dem Router verwenden.
2. Unter **Leuchten** mit dem Stift die **Funktion an der Strecke** festlegen. Zur Auswahl stehen **Startampel**, **Sektor 1**, **Sektor 2**, **Sektor 3** und **Reserve**. Bereits eingerichtete Leuchten behalten beim Update ihre Zugangsdaten. Die ursprüngliche LSC-Leiste wird zunächst der Startampel zugeordnet.
3. Unter **Strecke** den Bereich und die Leuchte auswählen. Bei Leisten mit gespeichertem Profil kannst du den Zustand bei Bedarf abrufen. **Rot**, **Gelb**, **Grün**, **Blau** und **Aus** schalten sofort die ausgewählte Farbleuchte. Eine beliebige Farbe lässt sich unter **Eigene Signalfarbe** einstellen. Änderungen an den Schiebereglern mit **Farbe und Helligkeit übernehmen** senden.

Die normalen Signaltasten schalten die ganze Leiste. Sektoranzeigen kannst du einzeln oder mit den allgemeinen Rennflaggen schalten. Für die automatischen Rennsignale kann der C5 die roten Felder einer geeigneten Leiste nacheinander einschalten.

### Startampel einrichten

1. Wähle im Heimnetz unter **Strecke** deine direkt eingerichtete Tapo L920-5 oder deine Tuya-3.5-Farbleiste mit der Funktion **Startampel**. Steht die Leiste noch auf **Reserve**, ändere zuerst im Geräteprofil die Funktion und speichere. Öffne **Startampel einrichten** oder **Startampel bearbeiten**.
2. Trage unter **Sichtbare Abschnitte** die letzte tatsächlich leuchtende Nummer ein. Du kannst sie mit **Abschnitte testen** ermitteln. Die hier geprüfte LSC 3200654.1 meldet 36, sichtbar waren die Nummern 1 bis 20. Das kann bei anderen Leisten abweichen.
3. **Gleichmäßig** verteilt die Abschnitte auf bis zu fünf Felder. Bei 20 Abschnitten leuchten zuerst 1–4, dann 1–8, 1–12, 1–16 und schließlich 1–20 rot. Bei **Rote Felder** wählst du den Zeitabstand oder **Alle zugleich**.
4. Für eine eigene Aufteilung wähle eine Feldnummer und tippe auf alle zugehörigen Abschnitte. Oben auf jeder Kachel steht die Abschnittsnummer, unten die Feldnummer. Auch getrennte Abschnitte können ein Feld bilden. **Frei** lässt einzelne Stellen beim roten Aufbau in der Hintergrundfarbe. **Spiegeln** dreht die Zuordnung um. **Leeren** hebt sie auf. Nutze die Feldnummern ab 1 ohne Lücken.
5. Lege fest, ob Gelb und Grün die ganze sichtbare Leiste oder nur die belegten Felder umfassen. Wähle Helligkeit und Ablauf. Mit **Leiste testen** kannst du den Entwurf auf der echten Leiste ausprobieren. **Stopp** beendet eine laufende Probe und schaltet aus. Die Probe ändert den gespeicherten Ablauf nicht.
6. Aktiviere **Für Signale vom C-Host verwenden** und wähle **Auf C5 speichern**. Der C5 behält die Zuordnung über einen Neustart hinweg. Entferne das Häkchen und speichere erneut, um die normale einfarbige Steuerung zu verwenden. Jeder Platz hat ein eigenes Profil. Mehrere Leisten derselben Art können gleichzeitig als Startampel dienen. Die Rolle Reserve deaktiviert Rennsignale. Unter **Strecke → Gemeinsam testen** prüfst du alle aktiven Startprofile. Ein erneuter Test ist ohne Speichern möglich.

| Ablauf | Nach den roten Feldern | Bei Freigabe |
| --- | --- | --- |
| Rot → Gelb → Grün | Gelb | Grün |
| Rot → Grün | Rot bleibt an | Grün |
| Rot → Aus | Rot bleibt an | Aus |
| Rot → Gelb → Aus | Gelb | Aus |

**Tapo L920-5 mit 50 Zonen**

Bei voller Länge bleibt die Anzahl auf 50. Wähle **Gleichmäßig**, **Alle 400 ms**, **Ganze Leiste** und **Rot → Gelb → Grün**. Bei 50 Prozent Helligkeit ergibt sich der gleiche Ablauf wie bei der LSC. Mit jedem Schritt leuchtet ein weiterer Meter rot. Die übrigen Zonen erhalten 0 Prozent Helligkeit. Der C5 schickt jedes Mal alle 50 Werte, auch bei einer kürzeren sichtbaren Strecke. Bei **Nur belegte Felder** bleiben die Lücken auch für Gelb und Grün dunkel.

Für eine Sichtprüfung unter **Abschnitte testen** die Nummern 1 bis 10 und Rot wählen. Nur der erste Meter soll leuchten. Der C5 vergleicht die Rückmeldung der Tapo mit den 50 Sollwerten. Der Test ersetzt jeweils das gesamte Bild. **Ganze Leiste aus** schaltet alles ab. Die Rückmeldung beschreibt die Daten im Controller. Ob die Leuchtdioden tatsächlich dunkel sind, siehst du an der Leiste.

**LSC-Hintergrund bei Rot** Die getestete LSC 3200654.1 zeigte bei angeforderten 0 Prozent weiter Licht. Der Radierer und eine schwarze Füllfarbe ergaben Weiß. Deshalb setzt der C5 als Hintergrund schwaches Blau mit 1 Prozent. Das gilt auch für freie Stellen bei der Auswahl **Nur belegte Felder**. Bei der Schlussphase **Aus** schaltet der C5 die gesamte Leiste am Hauptschalter des Controllers aus.

Bei einer Leiste um eine Ecke kannst du zum Beispiel die Abschnitte 1 und 20 in Feld 1, 2 und 19 in Feld 2 und die weiteren Paare entsprechend einsortieren. So wächst das Licht von beiden Enden zur Mitte. Für nur fünf einzelne rote Stellen wähle **Leeren** und ordne jedem Feld genau einen Abschnitt zu. Der Streifen bleibt dabei unversehrt.

Die Standardprobe auf dem C5 wechselt nach zwei Sekunden zur Zwischenphase und nach insgesamt 3,3 Sekunden zur Freigabe. Im Rennen hat der C-Host Vorrang. Er gibt das Ende der roten Phase und die Freigabe vor. Nachträgliche gelbe Flaggen im laufenden Rennen bleiben sichtbar. Die Tasten des C-Hosts für den Kurztest senden die Farben schneller als ein regulärer Start. Ein früheres Gelb oder Grün beendet den roten Aufbau sofort.

### Länge und Zuschnitt

Nach einer Verlängerung oder Änderung am Controller öffne **Leuchten → Länge und Startablauf → Abschnitte neu auslesen**. Die Leiste muss dafür eingeschaltet sein. Der C5 zeigt die gemeldete Kapazität an und passt die Eingabegrenzen an. Die bisherige Aufteilung und ungespeicherte Eingaben bleiben im Entwurf. Trage Länge und tatsächlich nutzbare Anzahl ein. Reicht die neue Kapazität nicht für die bisherige Belegung, passe auch die erste Nummer und gegebenenfalls die Breiten an. Prüfe das Ergebnis über **Vorschau** und wähle **Auf C5 speichern**. Bei einer geänderten Kapazität prüft der C5 die neue Abschnittszahl vor dem Speichern erneut.

Öffne **Leuchten → Länge und Startablauf**. Für ein Gerät in Reserve zuerst **Zuordnung ändern** wählen. Die vom Controller gemeldete Kapazität begrenzt die adressierbaren Nummern. Die tatsächliche Länge trägst du in Zentimetern ein. Nach dem Kürzen oder Verlängern musst du die belegten Nummern mit **Abschnitte testen** kontrollieren. Der C5 kann die Schnittstelle am Streifen nicht erkennen.

- Bei der LSC 3200654.1 sind 20 der gemeldeten 36 Abschnitte sichtbar. Dafür passen **Erste Nr.** 1 und **Anzahl** 20. Bei der Tapo L920-5 sind es ab Nummer 1 alle 50.
- Für ein zwei Meter langes Stück auf den Zonen 11 bis 30 der Tapo wählst du 200 cm, erste Nummer 11 und Anzahl 20. Die übrigen Zonen erhalten bei jedem Bild null Prozent. Nicht verwendete LSC-Abschnitte können blau leuchten.
- Für ungleich lange Abschnitte **Randstücke und Verlängerungen → Breiten eintragen** wählen. Passe die Werte in Millimetern in Kabelrichtung an. Mit **Summe als Länge** kannst du die Gesamtlänge aus den Einzelwerten übernehmen. Ohne Einzelwerte teilt der C5 die Vorschau gleichmäßig auf.
- **Gleichmäßig** verteilt nach Anzahl. **Nach Länge** ordnet die Mitte eines Abschnitts einem von fünf gleich langen Feldern zu. Eine einzelne Zone lässt sich nicht aufteilen. **Spiegeln** dreht die Feldzuordnung um. Die Breiten bleiben bei ihren physischen Nummern.
- Für zwei hintereinander montierte Leisten mit je einem Controller und 300 und 500 cm Länge gibst du bei beiden 800 cm gesamt ein. Der Anfang der ersten liegt bei 0 cm, der Anfang der zweiten bei 300 cm. Stelle bei beiden die gleiche Schrittzeit ein, wähle jeweils **Nach Länge** und speichere beide Profile. Die Felder bauen sich über die ganze Strecke auf. Eine einzelne Leiste kann dabei erst mit Feld 2 oder später beginnen. Nach Maßänderungen erneut **Nach Länge** wählen.
- Für eine Verlängerung am selben Controller muss der Controller die zusätzlichen Abschnitte eigenständig adressieren können. Berücksichtigt werden höchstens 64 Abschnitte pro Profil. Die direkt eingerichtete L920-5 hat 50. Ein Verlängerungsstück, das nur die ersten Farben wiederholt, erhält durch die Längenangabe keine weiteren Adressen.

### Eigene Schritte und Sektoren

Unter **Eigene Farben und Schrittfolge** kannst du die Farben für das Gelb- und Grünsignal ändern. Über **Eigener Farbton** kannst du für jede Farbe den Winkel von 0 bis 359 Grad eintragen. 0 steht für Rot, 120 für Grün und 240 für Blau. Mit **Felder übernehmen** entsteht aus dem roten Aufbau eine bearbeitbare Folge. Für jeden der bis zu zwölf Schritte lassen sich Farbe oder Aus, Helligkeit, Ziel und Dauer von 100 bis 5000 ms wählen. Als Ziel stehen alle verwendeten Abschnitte, alle Felder bis zur gewählten Nummer und ein einzelnes Feld zur Auswahl. Die Pfeile verschieben Schritte. **Standard** entfernt die eigenen Schritte im Entwurf. Erst **Auf C5 speichern** schreibt die Änderung. Im Rennen hat das nächste Signal des C-Hosts immer Vorrang. Der letzte Schritt allein gibt das Rennen nie frei.

Wähle unter **Leuchten → Zuordnung ändern** einen Sektor und danach **Länge und Sektorsignale**. Schalte **Für Signale vom C-Host verwenden** ein und wähle unter **Sektorsignale** den gewünschten Modus.

- **Nur manuell** lässt den Einzeltest zu.
- **Nur Signale für diesen Sektor** nimmt gezielte Signale an. Die Tasten der Gruppe auf **Strecke** lösen diese lokal aus.
- **Sektor und allgemeine Flaggen** reagiert zusätzlich auf allgemeines Gelb und Grün außerhalb des Startvorgangs. Die gelbe Startphase bleibt der Ampel vorbehalten.

Der derzeitige C-Host sendet noch keine einzelnen Sektornummern. Die Empfängerschnittstelle und die Testtasten sind verfügbar. Die Rolle **Reserve** nimmt eine Leuchte aus der Rennsteuerung. Eine aktive Sektorleuchte folgt dem allgemeinen Aus-Befehl.

### Einzelne Abschnitte der LSC-Neonleiste

1. Unter **Strecke** die ursprüngliche LSC-Leiste auswählen. Eine Signalfarbe legt die Grundfarbe fest.
2. **Abschnitte testen** öffnen. Bei der LSC 3200654.1 meldet die Leiste 36 Gruppen auf drei Metern. Die gemeldete Zahl kann höher liegen als die Zahl sichtbarer Abschnitte. Die Länge der Abschnitte kann variieren.
3. **Von** und **Bis** eingeben oder ein Drittel mit der zugehörigen Schaltfläche auswählen. Beide Grenzen zählen mit. Die Auswahl **18 bis 18** trifft genau eine Gruppe. Die Vorschau markiert den gewählten Bereich.
4. Farbe und Helligkeit festlegen und **Abschnitt schalten** wählen. Der **Radierer** ist modellabhängig. An der getesteten Leiste blieben die betroffenen Abschnitte weiß. Weitere Bereiche können nacheinander gesetzt werden. Der Controller quittiert den Befehl, meldet jedoch keinen vollständigen Farbplan zurück.
5. Für eine durchgängige Grundfarbe den Dialog schließen und eine Signalfarbe auswählen.

Der Versuch am Originalgerät bestätigte eine kurze rote Gruppe 18 auf blauer Grundfarbe. Ein zweites Muster aus fünf Wiederholungen von Rot, Blau, Weiß und Blau bestätigte die 20 sichtbaren Abschnitte. Der Controller liefert für diese Farben nur eine Empfangsquittung. Die angezeigte Grundfarbe kann vom sichtbaren Muster abweichen. „Zuletzt gesendet“ zeigt den letzten Auftrag des C5 an. Für die WLAN-Steuerung sind keine Kabel zwischen dem C5 und der Leiste erforderlich.

### C-Host über WLAN verbinden

1. Beide Boards im selben vertrauenswürdigen Heimnetz einschalten. Am C-Host **Zeitnahme → WLAN-Startampel** oder `/track-light` öffnen. Diese Funktion ist im lokalen Teststand enthalten.
2. Unter **WLAN → C-Host · Startampel** auf dem C5 die dort angezeigte C-Host-Adresse speichern. Am C-Host die IPv4-Adresse der Ampel speichern. Beide Geräte behalten die Einstellung nach dem Ausschalten. Bei wechselnden Adressen hilft eine feste Zuordnung im Router. Zum Abschalten das Adressfeld leeren und speichern.
3. Bei leerer Lobby am C-Host **Rot → Gelb → Grün testen** wählen. Der C-Host öffnet zuerst die Verbindung zur Leiste. Er sendet dann selbst die drei Farben im Sekundenabstand. Bei der Variante mit Grün bleibt Grün nach dem Test stehen. Mit **Aus** oder einer Farbtaste einen anderen Zustand wählen.
4. Im Rennen folgen die zugeordneten Startampeln dem Start und der gelben Flagge. Die Helligkeit beträgt ohne eigenes Profil 50 Prozent. Die WLAN-Leiste kann verzögert reagieren. Für den Start zählt der C-Host.

Bei mehreren Leisten erhält der C-Host die Quittung des ersten angenommenen Ziels in Speicherreihenfolge. Die Tapo hat ihren eigenen Test unter **Strecke**. Die C5-Antwort misst Hin- und Rückweg zwischen beiden Boards. Die Farbmeldung umfasst zusätzlich die Verarbeitung und Rückmeldung der Lampe. Damit lässt sich der erste sichtbare Lichtwechsel nicht bestimmen.

### Schnelle Farbwechsel

Bei Tapo zeigt **Tapo quittiert** die Zeit vom C5 bis zur Geräteantwort einschließlich einer eventuell benötigten Anmeldung. Der Wert beschreibt, wann der Controller den Befehl angenommen hat. Den aktuellen Zustand kannst du separat abrufen. Bei mehreren schnellen Eingaben wird jeweils die letzte noch ausstehende Auswahl gesendet. Bei einem Abstand von 100 ms können Zwischenfarben entfallen. Für den geprüften Startablauf beider Leisten wurden 400 ms pro rotem Feld verwendet.

Für RGB-Leuchten mit Tuya 3.5 wie die getestete LSC-Leiste schickt der C5 den nächsten Farbauftrag, sobald der vorherige an die lokale Verbindung übergeben wurde. Die Rückmeldungen der Leuchte verarbeitet er parallel. Bei mehreren Eingaben während des Versands zählt die letzte noch ausstehende Auswahl. Es kann vorkommen, dass einzelne Zwischenfarben optisch nicht zu sehen sind.

**Gesendet** bedeutet, dass der C5 den Auftrag an die Verbindung übergeben hat. Erst **Zustand bestätigt** zeigt eine passende Meldung der Leuchte an. Die Bestätigung einer älteren Farbe überschreibt die neue Auswahl nicht. Bei einer fehlenden Bestätigung zunächst den Zustand aktualisieren. Der C5 wiederholt Schaltbefehle nicht automatisch.

Beim Öffnen der Streckenansicht fragt der C5 den Zustand der ausgewählten Leuchte ab und bereitet dabei die Verbindung vor. Die letzte direkt verwendete Tuya-3.5-Farbleuchte bleibt bis zu 90 Sekunden nach der Bedienung verbunden. Der C5 sendet in dieser Zeit bei Funkstille etwa alle sieben Sekunden ein Lebenszeichen. Nach längerem Leerlauf oder beim Wechsel zu einer anderen Tuya-Leuchte kostet der neue Verbindungsaufbau zusätzliche Zeit. Die anderen Profile verwenden weiterhin die direkte Bestätigung pro Auftrag. Der C5 hält das WLAN im Heimnetz empfangsbereit. Das kann den Stromverbrauch erhöhen.

## LSC-Lampe einrichten und per QR-Code hinzufügen

Die Anleitung steht auf dem C5 unter **Import** und **Hilfe**. Unter **Strecke** führt **LSC einrichten · Schritt für Schritt** direkt dorthin. Im QR-Dialog öffnet **Neu? App laden und Lampe hinzufügen** die ersten Schritte. Wenn du die Lampe in LSC Smart Connect schon schalten kannst, lass sie eingeschaltet und gekoppelt und gehe direkt zur Freigabe.

### Auf dem Handy

1. Installiere **LSC Smart Connect** für [iPhone](https://apps.apple.com/de/app/lsc-smart-connect/id1461044590) oder [Android](https://play.google.com/store/apps/details?id=com.lscsmartconnection.smart). Melde dich in der App an oder erstelle dort ein Konto.
2. Schalte die Lampe ein. Tippe in LSC oben auf **+** und wähle **Gerät hinzufügen**. Folge den Anweisungen für dein 2,4-GHz-WLAN. Der C5 und die Leuchte müssen im selben Heimnetz sein.
3. Schalte die Lampe zur Probe über die App ein. Falls sie noch nicht reagiert, prüfe die [Hinweise von Action zur Einrichtung](https://www.action.com/de-de/kundendienstseite/faq/lsc-smart-connect/). Lass die Lampe gekoppelt.

### Einmalige Freigabe mit einem zweiten Bildschirm

1. Im Heimnetz [C5 Ampel](http://smart-c5.local/) auf einem zweiten Bildschirm öffnen und **LSC mit QR-Code importieren** wählen. Derselbe Knopf steht unter **Import** und beim Hinzufügen einer Leuchte.
2. Steht der Benutzercode bereits im Feld, weiter mit Schritt 3. Sonst in LSC Smart Connect unter **Ich** oder **Profil** über das Zahnrad **Konto und Sicherheit** aufrufen. **Benutzercode** kopieren und im Browser einfügen. Die PIN ist dafür ungeeignet.
3. **QR-Code anzeigen** drücken. Der C5 speichert den Benutzercode vor der Anfrage. Den angezeigten Code mit dem Scanner der LSC-App lesen. Die App kann **Home Assistant** als Integrationsnamen anzeigen und mehrere Geräte freigeben. Den angezeigten Umfang prüfen und bei Zustimmung bestätigen.
4. Bei mehreren Haushalten zuerst das passende Zuhause wählen. Die gewünschte Leuchte auswählen und ihre Funktion an der Strecke festlegen. Der C5 sucht die ausgewählte Leuchte im WLAN und ermittelt ihre Adresse und Protokollversion selbst. Meldet sie sich nicht, lass sie eingeschaltet, prüfe das gemeinsame Heimnetz und wähle **Erneut suchen**. Ein Gastnetz kann die Kommunikation verhindern.
5. **Prüfen und speichern** drücken. Der C5 liest den Zustand über das lokale WLAN. Erst nach gültiger Antwort speichert er das Profil mit dem Schlüssel in seinem Flash. Die Farbe bleibt beim Import unverändert.

### Benutzercode für den nächsten Import

Der C5 trägt die gespeicherte Kennung beim Öffnen des QR-Dialogs im Heimnetz ein. **Nur Code speichern** merkt sie ohne neue App-Freigabe. **Änderung speichern** ersetzt sie, **Code entfernen** löscht die Kennung und lässt alle Leuchten eingerichtet. Auch nach einem Neustart, einem abgebrochenen Import oder einem Wechsel des Browsers bleibt der gespeicherte Code erhalten.

Wer im Heimnetz den Importdialog öffnen kann, kann die Kennung sehen und ändern. Der C5 gibt sie weder über das Einrichtungs-WLAN noch in der Übersicht oder dem Export aus. Für jeden neuen Import bestätigst du den QR-Code in der App. Zum Schalten einer eingerichteten Lampe benötigst du weder den Benutzercode noch diese Freigabe.

Der C5 benötigt für die Freigabe Internet und eine korrekte Browseruhr. Die Freigabe läuft über das [Tuya Device Sharing SDK](https://github.com/tuya/tuya-device-sharing-sdk) und die [Integrationskennung von Home Assistant](https://github.com/home-assistant/core/blob/dev/homeassistant/components/tuya/const.py). Es muss kein Home-Assistant-Server laufen. Die App kann bei der Freigabe Zugriff auf mehrere Geräte geben. Nur das ausgewählte Profil wird gespeichert. Der C5 sendet keine Geräteschlüssel an den Browser. Die Sitzung läuft im Arbeitsspeicher und wird nach dem Import, beim Abbruch oder nach Ablauf beendet. Bei Verbindungsverlust kann die Abmeldung beim Anbieter ausbleiben. In diesem Fall die Freigabe in der App prüfen.

Der QR-Dialog unterstützt direkt erreichbare WLAN-Leuchten mit Tuya 3.4 oder 3.5 und passenden Datenpunkten. Geräte hinter einem Hub und Geräte ohne einen von Tuya bereitgestellten lokalen Schlüssel können über diesen Weg nicht übernommen werden.

## Erstes WLAN einrichten oder WLAN wechseln

Ohne gespeichertes WLAN startet der C5 sein eigenes offenes WLAN **Smart-C5-XXXX**. Die letzten vier Zeichen sind geräteabhängig. Fällt ein bekanntes Heimnetz aus, startet der Zugangspunkt im Automatikmodus nach etwa 42 Sekunden.

1. Das Einrichtungs-WLAN auswählen und die Verbindung auch ohne Internet beibehalten.
2. [192.168.247.1](http://192.168.247.1/) aufrufen und **WLAN** öffnen.
3. **WLANs suchen** wählen oder den Netzwerknamen eingeben. Das Passwort für das Heimnetz ist bei der Eingabe sichtbar und lässt sich einfügen. Gespeicherte Passwörter werden nicht zurückgesendet.
4. **Prüfen und speichern** drücken. Erst bei erfolgreicher Verbindung mit einer lokalen Adresse wird das Profil ersetzt und zurückgelesen. Anschließend wieder mit dem Heimnetz verbinden.
5. Für einen späteren Wechsel direkt in der Weboberfläche **WLAN** aufrufen. Der Zugangspunkt lässt sich auf **Immer aktiv** oder **Automatisch bei WLAN-Ausfall** stellen. Bei bestehender Verbindung zum Heimnetz endet der automatische Zugangspunkt nach mindestens 90 Sekunden, sobald kein Gerät mehr damit verbunden ist.

**Netzwerkzugriff** Die Oberfläche hat keine Anmeldung. Alle Teilnehmer desselben lokalen Netzes können Geräte bedienen und Einstellungen ändern. Das offene Einrichtungs-WLAN ist in Funkreichweite zugänglich. Die lokale HTTP-Verbindung verschlüsselt die Eingaben nicht. Die Einrichtung deshalb nur in einem vertrauten Umfeld durchführen. Keine Portfreigabe zum Internet anlegen.

## Leuchten manuell hinzufügen

Unter **Leuchten → Hinzufügen** einen Namen, die Funktion und optional den Standort, die Anbindung, die Geräteart und die private IPv4-Adresse eintragen. Bei den oben beschriebenen automatisch erkannten Leisten entfällt die manuelle Adresseingabe. Steuerung und Rückmeldungen erfolgen im lokalen Subnetz. Die Geräte müssen bereits für ihr Protokoll eingerichtet sein.

| Profil | Benötigte Angaben | Bedienung |
| --- | --- | --- |
| LSC / Tuya 3.5 oder Tuya 3.4 | 16 Byte lokaler Geräteschlüssel, bei Schaltern passender Datenpunkt | Schalten, RGB-Farbe, Weiß, Helligkeit für die Datenpunkte 20, 21, 22 und 24 oder einzelner Schaltkanal |
| TP-Link Tapo | E-Mail und Passwort des eingerichteten Geräts, KLAP v2 | Steckdose, Dimmer oder RGB-Leuchte je nach Modell. Für Weiß muss das Gerät 4000 K unterstützen. |
| WLED | Lokale JSON-Schnittstelle auf Port 80 | Schalten, Helligkeit und statische Farbe für Segment 0 |
| Shelly ab Generation 2 | Lokale Switch-Schnittstelle auf Port 80, Kanal 0 bis 15 | Relais ein- und ausschalten |

Bei manueller Tapo-Einrichtung mit App-Konto berechnet der Browser lokal das für KLAP v2 erforderliche Anmeldematerial. Der C5 speichert es dauerhaft. Eine erneute Eingabe nach einem Neustart ist nicht erforderlich. WLED und Shelly setzen lokal erreichbare Schnittstellen ohne zusätzliche Anmeldung voraus. Ältere Tapo-Verfahren, Hubs und abweichende Tuya-Datenpunkte sind nicht abgedeckt.

Beim Bearbeiten Zugangsfelder leer lassen, um die gespeicherten Werte zu behalten. Die vorher eingerichtete LSC-Leiste erscheint automatisch und hat einen eigenen Speicherplatz. Bei einem Router- oder Adresswechsel **Leuchten → Bearbeiten → Im WLAN neu finden** wählen. Der C5 prüft die Leuchte mit dem vorhandenen Schlüssel. Das Löschen der ursprünglichen Leiste entfernt auch den bisherigen lokalen USB-Eintrag auf dem C5. Es setzt die Leiste selbst nicht zurück.

## Import und Export

### Gespeicherte Streckenprofile übertragen

1. Im Heimnetz unter **Import → Geräteliste herunterladen** die Datei `C5-Streckensignale.json` sichern. Sie enthält die Geräteliste und die gespeicherten Streckenprofile mit Längen, Breiten, Abschnittsnummern, Feldzuordnung, Farben, Helligkeiten, Zeiten, Ablauf und Sektormodus. WLAN-Daten, Benutzercode und Gerätezugänge bleiben auf dem C5.
2. Unter **Import → Aus Datei importieren** die Datei wählen und **Vorschau öffnen** drücken. Richtig eingerichtete Leuchten benötigen dafür keine neue Kopplung. Auf einem neuen C5 zuerst die Zielgeräte einrichten und ihnen unter **Leuchten** eine Funktion zuweisen.
3. Unter dem gewünschten Profil die Ziel-Leuchte wählen. Die gemeldete Abschnittszahl muss passen. Der C5 verwendet die ausdrücklich gewählte Leuchte, auch wenn ihre Adresse sich geändert hat.
4. Über **Als Entwurf öffnen** den Ablauf prüfen und bei Bedarf anpassen. **Vorschau** schaltet kein Licht. Erst **Auf C5 speichern** übernimmt den Entwurf. Die Zuordnung zu Startampel oder Sektor und der Gerätezugang des Ziels bleiben erhalten. Für weitere Profile dieselbe Datei erneut über **Vorschau öffnen** aufrufen.

Mit **Nur Geräteliste prüfen** gelangst du zur bisherigen Geräteauswahl. Dabei bleiben vorhandene Geräte unverändert.

### Weitere Dateiformate

**Import** akzeptiert eine Datei oder eingefügten Text. Für eine CSV-Datei Komma oder Semikolon als Trennzeichen verwenden. Doppelte Felder in Anführungszeichen werden unterstützt. Ein Beispiel für Geräte ohne Anmeldedaten steht unten.

```csv
name,room,ip,type,kind,channel
Ampel,Start,192.168.1.50,wled,rgb,0
Relais,Boxen,192.168.1.51,shelly,switch,0
```

JSON kann eine Liste oder ein Objekt mit dem Feld `devices` sein. TinyTuya-Einträge benötigen `name`, `ip`, `version` und `key`. Die unterstützten Versionen sind `3.4` und `3.5`. Eigene Listen verwenden als `type` einen der Werte `tuya35`, `tuya34`, `tapo`, `wled` und `shelly`. Für `kind` sind `rgb`, `dimmer` und `switch` möglich. Schalter erhalten ihren Datenpunkt oder Kanal über `channel`. Tapo möglichst mit dem Gerätedialog einrichten.

Das optionale Feld `role` verwendet 0 für Reserve, 1 für die Startampel und 2 bis 4 für die drei Sektoren. Ohne dieses Feld landen importierte Dateien in der Reserve.

Die Vorschau markiert ungültige Zeilen, doppelte Adressen und fehlende Plätze. Erst **Auswahl auf C5 speichern** schreibt die ausgewählten Einträge gemeinsam in den Flash. Der Download der Geräteliste enthält Namen, Funktionen, Standorte, Typen, Adressen, Kanäle und Favoriten. Die Datei enthält keine Schlüssel oder Passwörter. Bei einem Umzug sind die Anmeldedaten separat erforderlich.

## Speicher und Hardwaretest

Der C5 verwendet den nichtflüchtigen Speicher für das Heimnetz, den Zugangspunktmodus, die vorhandene LSC-Leiste und zwölf zusätzliche Geräteprofile. Eine Kopie des vollständigen Flashs kann vertrauliche Daten enthalten. Ein Löschen des gesamten Flashs entfernt alle Einstellungen.

Geprüft wurden der direkte Aufruf ohne Browserfreigabe, die mobile und die Desktop-Ansicht, ein sichtbares WLAN-Textfeld, die WLAN-Suche und das Lesen des realen Leistenstatus. Zwei Testeinträge mit Raum und Favoriten und die Einstellung für den Zugangspunkt blieben nach einem Neustart erhalten. Die Testeinträge wurden anschließend entfernt. Für Shelly und WLED stand keine passende Hardware zum Schalten zur Verfügung. Die Tapo L920-5(EU) wurde bei der späteren Prüfung direkt vom C5 eingerichtet, blau geschaltet und nach dem Neustart erneut ausgelesen.

Im Stand mit Streckensignalen wurden nach dem Neustart das gespeicherte WLAN, die Rolle Startampel und das Lesen der vorhandenen LSC-Leiste bestätigt. Der C5 hat ein QR-Raster aus Testdaten erzeugt, eine Testantwort des Tuya-SDK verarbeitet und den HTTPS-Dienst mit Zertifikatsprüfung erreicht. Die Geräteauswahl, die Sektorzuordnung und das Abbrechen wurden im Browser mit Beispieldaten geprüft. Eine zusätzliche Leuchte wurde im neuen Dialog noch nicht mit einer echten App-Freigabe importiert.

## Lokaler Webinstaller

Öffne die erzeugte Datei `C5-Ampel.html` auf einem Computer in Chrome oder Edge. Verbinde den Ampel-C5 per USB-Datenkabel und wähle **C5 prüfen**. Der Installer prüft Modell, Flashgröße, Schutzstatus und vorhandene Firmware. Die Installation startet erst über die zweite Taste. Bei einer bereits aktuellen Version wähle **Trennen**. Der C5 startet dann neu.

Für einen vollständig leeren ESP32-C5 mit 8 MB enthält die Datei Bootloader, Partitionstabelle, Startauswahl und Anwendung. Ein erkanntes Update ersetzt nur die Anwendung. Unbekannte Firmware und abweichende Speicheraufteilungen sperren das Schreiben. Auf einem neuen Board geht es mit [WLAN einrichten](#erstes-wlan-einrichten-oder-wlan-wechseln) weiter. Im Betrieb zeigt **WLAN → System** die Belegung des aktiven Programmbereichs an. Der übrige Flash gehört unter anderem zum zweiten Programmbereich und zum Datenspeicher.

## Lokaler Bau

Vor dem ersten Bau die [Tapo-Bibliothek vorbereiten](#bau-der-tapo-erweiterung). Mit Arduino-ESP32 3.3.12 und 8 MB Flash im Projektordner ausführen.

```sh
python3 -B tools/web_bauen.py
python3 -B -m unittest discover -s tests -v
arduino-cli compile --fqbn 'esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB,PSRAM=disabled,FlashMode=dio' --warnings all --output-dir build/c5 firmware/LeisteWLAN
python3 -B tools/installer_bauen.py build/c5
```

Der letzte Befehl erzeugt `.local/installer/C5-Ampel.html`. Mit der wiederholbaren Option `--vorher PFAD/LeisteWLAN.ino.bin` nimmst du bekannte Vorgängerversionen in die Updateprüfung auf. Dafür die exakt installierten Programmdateien verwenden. Das Paket enthält nur die aktuelle Firmware sowie Länge und Prüfsumme der Vorgänger. Die eingebetteten Bibliotheken und ihre Lizenzen liegen in `installer/vendor/`.

Die Webdateien aus `web/` werden komprimiert in `Index.h` eingebettet. Eine getrennte Dateisysteminstallation ist unnötig. Beim Aufspielen den vorhandenen Partitionsplan und die Datenpartition erhalten.

Die Tapo-Integration verwendet den angepassten [KLAP-v2-Client von esp-tapo](https://github.com/Alejandro12120/esp-tapo/tree/a59cdbc8331927e52b0de29258ce5dbea1e0507e) mit [MIT-Lizenz](../firmware/LeisteWLAN/LICENSE-esp-tapo.txt). Die Browserberechnung verwendet [SJCL](https://github.com/bitwiseshiftleft/sjcl) 1.0.8 unter der [BSD-Lizenz](../web/LICENSE-sjcl.txt). Die anderen lokalen Schnittstellen sind in der [WLED-Dokumentation](https://kno.wled.ge/interfaces/json-api/) und der [Shelly-Switch-Dokumentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/) beschrieben.

Die QR-Freigabe verwendet eine C++-Umsetzung der [Tuya-Gerätefreigabe](https://github.com/tuya/tuya-device-sharing-sdk) mit [MIT-Lizenz](../firmware/LeisteWLAN/LICENSE-TuyaSharing.txt). Die lokale Adresszuordnung richtet sich nach [TinyTuya](https://github.com/jasonacox/tinytuya) mit [MIT-Lizenz](../firmware/LeisteWLAN/LICENSE-TinyTuya.txt).

## Bau der Tapo-Erweiterung

Vor dem Kompilieren im Arduino-Benutzerverzeichnis einmal die öffentliche Protokollkonstante installieren. Der Befehl benötigt Python 3 mit requests und das als ARDUINO_DIRECTORIES_USER konfigurierte Verzeichnis außerhalb des Projekts.

```sh
python3 tools/tapo_setup.py "$ARDUINO_DIRECTORIES_USER"
```

Der Helfer prüft die heruntergeladene [Referenzimplementierung tapo v0.13.0](https://github.com/mihai-dinculescu/tapo/blob/v0.13.0/tapo/src/api/api_client.rs) und installiert den öffentlichen Einrichtungsparameter in der Bibliothek TapoSetupProtocol. Der Zugriff auf Kontodaten ist dafür unnötig. Für Geräteabfrage und Einrichtung dienen [python-kasa](https://python-kasa.readthedocs.io/en/latest/cli.html#provisioning) und der [Einrichtungsablauf in tapo](https://github.com/mihai-dinculescu/tapo/blob/v0.13.0/tapo/src/requests/set_qs_info.rs) als Referenzen.
