# LSC 3200654.1 am ESP32-C5 über den Webinstaller einrichten

> Frühere Untersuchung zur Aktivierung der Leiste. Der [aktuelle Webinstaller](C5-HOME.md#lokaler-webinstaller) schreibt ausschließlich die C5-Firmware. Für LSC nutzt die Ampel den [QR-Import](C5-HOME.md#lsc-lampe-einrichten-und-per-qr-code-hinzufügen).

## Ergebnis der Prüfung

**Ein Tuya-Cloudprojekt für mehrere Leisten ist ein möglicher Weg.** Die dokumentierten Aufrufe für die Gerätezuordnung verlangen keine Benutzer-ID pro ESP. Der Projektbetreiber braucht einen Entwicklerzugang mit den passenden Dienstberechtigungen. Der C5 dient als WLAN-Einrichtungsgerät für die Leiste. Er wird in diesem Entwurf selbst nicht bei Tuya registriert.

Das ist eine Prüfung anhand der Schnittstellen. Derzeit liegt kein hierfür autorisiertes Cloudprojekt zum Testen vor. Ob die LSC-Originalfirmware die Bindung an ein solches Projekt annimmt und ob Tuya den verwendbaren lokalen Schlüssel ausliefert, ist offen.

## Vor dem Bau des Installers klären

1. Im Projekt die Berechtigungen für [Industry Basic Service](https://developer.tuya.com/en/docs/cloud/industry-basic-service?id=Kconm0jc7i4wt) prüfen. Die [alte Verwaltungsansicht](https://developer.tuya.com/en/docs/iot/manage-asset?id=Kag232e7uwoy6) wurde laut Tuya 2023 aus dem regulären Angebot genommen. Die [API zum Anlegen von Gerätegruppen](https://developer.tuya.com/en/docs/cloud/5ed35de173?id=Kag2yq4x8xtlj) ist weiter dokumentiert. Ihre Verfügbarkeit für ein neues Projekt muss zuerst mit einem echten Aufruf bestätigt werden.
2. Die [IoT-Core-Testversion](https://developer.tuya.com/en/docs/iot/membership-service?id=K9m8k45jwvg9j) hat eigene Grenzen von 50 hinzugefügten und 10 per Cloud-API steuerbaren Geräten. Tuya schließt kommerzielle Nutzung der Testversion aus. Ob bei rein lokaler Steuerung schon die Registrierung oder die Geräteabfrage das kleinere Kontingent belastet, ist zu prüfen. Aus den Kontingenten folgt keine Freigabe zur öffentlichen Verteilung.
3. Vor der ersten Aktivierung auf die zentrale Zuordnung hinweisen. Der Projektbetreiber kann je nach Berechtigung auf Geräteinformationen und Steuerfunktionen zugreifen. Vor einer Freigabe müssen Einwilligung, Trennung der Installationen und ein Weg zur Aufhebung der Zuordnung feststehen.

## Vorgeschlagener Ablauf

1. Der [Webinstaller](https://esphome.github.io/esp-web-tools/) flasht die gleiche Firmware auf alle C5. Eine anschließende Einrichtung über Web Serial übergibt die WLAN-Daten lokal über USB. Das WLAN-Passwort bleibt vom Vermittlungsdienst getrennt.
2. Ein eigener Dienst nutzt die [Projektanmeldung](https://developer.tuya.com/en/docs/iot/authentication-method?id=Ka49gbaxjygox). Nur dieser Dienst besitzt das Projektgeheimnis. Jede Installation bekommt eine getrennte Gerätegruppe (bei Tuya „Asset“) und eine kurzlebige, an ihren C5 gebundene Sitzung. Der Dienst begrenzt die Anzahl von Versuchen.
3. Der Dienst fordert einen [Kopplungstoken](https://developer.tuya.com/en/docs/cloud/5a3e590722?id=Kb03nje9njyhb) mit `pairing_type=AP`, `time_zone_id` und `asset_id` an. Der C5 übergibt die Einrichtungsdaten mit dem Token an den WLAN-Hotspot der Leiste. Laut [TuyaOS](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_network_config_AP?id=Kc67sz8ud0obw) verbindet sich die Leiste anschließend zur Aktivierung mit der Cloud.
4. Der Dienst prüft das [Ergebnis der Kopplung](https://developer.tuya.com/en/docs/cloud/139b8d3045?id=Kb03njk6ydwl4). Er akzeptiert nur die eindeutig zur laufenden Sitzung gehörende Leiste. Eine vom Browser frei gewählte Geräte-ID genügt niemals als Berechtigung. Der Dienst prüft die Gerätezuordnung und gibt den [lokalen Geräteschlüssel](https://developer.tuya.com/en/docs/cloud/7d3f13ae55?id=Kb2rzcwpmvaci) ausschließlich geschützt an den zugehörigen C5 weiter. Das Feld `secret` der Tokenantwort ist kein Nachweis für einen gültigen `local_key`.
5. Der C5 speichert den individuellen Zugang geschützt und steuert die Leiste im Heimnetz. Nach einem Neustart ohne Internet müssen Lesen, Schalten und Farbwechsel am Gerät funktionieren. Die Originalfirmware kann bei verfügbarem Internet weiterhin Tuya kontaktieren.

## Prüfstand und Freigabe

Der C5 war über USB erreichbar. Die [WLAN-Übergabe](../firmware/LeisteWLAN/ApProtokoll.h) sendet im aktuellen Stand nur `ssid` und `passwd`. Der [Test der Feldnamen](../tests/test_ap_uebergabe.py) bestätigt das. Der [Sketch](../firmware/LeisteWLAN/LeisteWLAN.ino) hält einen über USB eingegebenen Geräteschlüssel im Arbeitsspeicher. Die beschriebene Cloud-Aktivierung und dauerhafte Einrichtung sind noch nicht implementiert.

Für den ersten Versuch genügt eine eigene Leiste. Vor der öffentlichen Nutzung zusätzlich zwei getrennte Installationen testen. Bei vertauschten Sitzungen, abgelaufenen Tokens, mehreren möglichen Leisten oder fehlenden Berechtigungen darf kein Geräteschlüssel ausgegeben werden. Auch Widerruf, erneute Kopplung und Verlust der USB-Verbindung müssen geprüft werden.
