# ESPHome auf dem ESP32-C5 mit der LSC 3200654.1

Der C5 verwendet ESPHome 2026.12.2 mit ESP-IDF 6.0.1 und 8 MB Flash. Der Controller der Leiste behält seine Originalfirmware. Beide Geräte sind bereits im selben privaten WLAN. Der C5 stellt keinen Zugangspunkt bereit. Er aktiviert die Leiste nicht und sendet weder WLAN-Daten noch Schlüssel an sie.

## Ergebnis am Gerät

- Der C5 meldete über USB die installierte ESPHome-Version, den Gerätetyp ESP32-C5 und den Namen `lsc-c5`. Der WLAN-Beitritt mit Improv Serial und die erneute Verbindung nach einem Neustart gelangen.
- Die Leiste wurde auf dem Mac über Hardwareadresse, aktuelle lokale Adresse und Modell zugeordnet. Ihre WLAN-Meldung enthielt Tuya 3.5 und `active=0`. Der C5 empfing einen Tuya-Rahmen von der gewählten Adresse.
- Ohne vorherigen Empfang sperrte der C5 den Farbbefehl. Die Adresse `0.0.0.0` wurde abgelehnt.
- Der C5 sendete ein grünes Bild an die ersten zwölf RGB-Pixel mit dem offenen [Distributed Display Protocol](https://www.3waylabs.com/ddp/) sowie eine Statusabfrage. Er erhielt keine DDP-Statusantwort. Bei der unabhängigen Abfrage vom Mac meldete der Netzwerkstapel `ECONNREFUSED` für UDP 4048. Die Leiste war anschließend im WLAN weiterhin erreichbar.
- Beim zweiten Durchgang wurde der Versand am Mac ausgelöst. Der C5 empfing die Meldung der Leiste erneut und sendete das grüne Bild. Die Rückmeldung beim Sichttest lautete „Unverändert“. Wieder blieb die DDP-Statusantwort aus.

Die [Tuya-Komponente von ESPHome](https://esphome.io/components/tuya/) kommuniziert seriell mit einem Mikrocontroller. Sie kann eine externe WLAN-Leiste auf diesem Weg nicht ansprechen. Die [Tuya-Referenzimplementierung für die lokale Steuerung](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/lan/tuya_lan.c#L990-L1020) setzt eine Aktivierung und einen lokalen Schlüssel voraus. Für diese Leiste steht kein solcher Schlüssel zur Verfügung. Der separate DDP-Versuch überprüft eine mögliche weitere Schnittstelle. Er sendet keine geschützten Tuya-Steuerbefehle.

## Nachprüfung der Aktivierung

Der C5 bestätigte erneut den Empfang einer Tuya-Meldung von der Leiste. Der Mac prüfte zusätzlich drei weitere Meldungen anhand der bekannten Hardwareadresse, der lokalen Adresse und der Produktkennung. Alle drei meldeten Version 3.5 und `active=0`. Das Feld `token` war jeweils ein Wahrheitswert. Keine Meldung enthielt ein Feld `localKey`. Es wurde keine Aktivierung ausgelöst und kein Schlüssel erzeugt.

[TuyaOpen kennzeichnet ein inaktives Gerät mit 0](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/lan/tuya_lan.c#L578-L587). Der Geräteclient liest den [lokalen Schlüssel aus den Aktivierungsdaten](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/cloud/tuya_iot.c#L104-L131). Die [Bindung im Heimnetz](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_lan?id=Kcogfpv7g7eb9) erwartet einen Aktivierungstoken. TuyaOpen dient hier als Referenz. Der genaue Quellstand der Originalfirmware ist unbekannt.

Die Angabe 3.5 bezieht sich auf das WLAN-Protokoll. Die [Testanleitung von Tuya Cloudless](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/docs/BLE_PROVISIONING_TEST.md#L94-L101) nennt für die Ersteinrichtung über Bluetooth Version 4 des Bluetooth-Einrichtungsprotokolls. Ob die Leiste diese unterstützt, ist offen. Die [früheren Tests am C5](../CloudlessC5/README.md) erhielten keine Kopplungsantwort. Im geprüften Projektstand 55a29f1 fand sich kein Testbericht für die Produktkennung oder Artikelnummer dieser Leiste. Das [Geräteprofil in Tuya Local](https://github.com/make-all/tuya-local/blob/main/custom_components/tuya_local/devices/lsc_neon_ledstrip.yaml) beschreibt die Lichtfunktionen nach erfolgreicher Einrichtung.

## Bedienung für einen lokalen Test

`esphome compile c5.yaml` baut die Firmware. Die WLAN-Einrichtung des C5 erfolgt über [Improv Serial](https://esphome.io/components/improv_serial/) am USB-Anschluss. ESPHome speichert die Zugangsdaten nach erfolgreichem Beitritt auf dem C5. Die YAML-Datei enthält keine Netz- oder Gerätedaten. Nach Verbindungsaufbau und vier Sekunden Wartezeit übernimmt der Test die USB-Konsole mit 115200 Baud und Zeilenende LF. Bei Verbindungsverlust schließt der C5 die Testverbindung und gibt die Konsole an die Einrichtung zurück.

| USB-Befehl | Wirkung |
| --- | --- |
| `LSC?` | Gibt bei bestehender WLAN-Verbindung `LSC_BEREIT` aus. |
| `TEST <IPv4-Adresse>` | Wartet bis zu 30 Sekunden auf einen Tuya-Rahmen von der angegebenen privaten Adresse im eigenen Subnetz. |
| `GRUEN` | Sendet innerhalb von 30 Sekunden nach `LSC_TUYA` einmal Grün und eine Statusabfrage. |
| `STOPP` | Schließt den Test und verwirft die Zieladresse. |

Die Prüfung im C5 erfasst nur Quelladresse und Rahmenanfang. Vor dem Senden die Zuordnung zur eigenen Leiste separat über Modell und Hardwareadresse bestätigen. `LSC_DDP_GESENDET` bestätigt die Übergabe an den Netzwerkstapel. Eine Statusantwort allein belegt ebenfalls keine physische Farbänderung.
