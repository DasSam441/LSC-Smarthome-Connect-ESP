# Wie kommt die Leiste ins WLAN?

**Die entscheidende Frage ist, ob der C5 die Leiste selbst anmelden darf.** Die passende Funkhardware ist vorhanden. Ob Tuya für diese LSC-Leiste eine eigene Ersteinrichtung durch den C5 zulässt, ist noch ungeklärt.

## Was die Anleitung für genau dieses Modell sagt

Die [Anleitung von Action für 3200654.1 und 3219269, Seiten 6–7](https://asset.action.com/image/upload/v1754316650/Final/Documents/Quality%20Product%20Documents/3219269_UserManual_LSC_Smart_RGBIC_Neon_Strip_6m.pdf#page=6) nennt ein 2,4-GHz-WLAN, automatische Erkennung mit eingeschaltetem Bluetooth und das manuelle Hinzufügen über die App. Nach einem Reset blinkt die Leiste.

Die genaue Umsetzung der LSC-App ist nicht öffentlich dokumentiert. Die folgenden Schritte beschreiben den von Tuya veröffentlichten Ablauf für Geräte mit WLAN und Bluetooth. Sie stammen aus Herstellerunterlagen. Eine Kopplung dieser konkreten Leiste mit dem C5 wurde noch nicht durchgeführt.

## Der dokumentierte Ablauf

1. **Finden.** Im Kopplungsmodus sendet das Gerät Bluetooth-Meldungen. Eine App in der Nähe kann die Verbindung herstellen. [Tuya über die Bluetooth-Kopplung](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_network_config_Bluetooth?id=Kc67t32r3pdmf)
2. **Freigabe anfordern.** Die App bezieht von Tuya eine zeitlich begrenzte Freigabe, den sogenannten Pairing-Token. Sie ordnet die bevorstehende Aktivierung einem berechtigten Konto oder Projekt zu. [Tuya über die Ausgabe des Tokens](https://developer.tuya.com/en/docs/cloud/d66d3e437a?id=Kag2wv35epd23)
3. **Zugang einrichten.** Die App übermittelt WLAN-Name, WLAN-Kennwort und Freigabe an das Gerät. Das Gerät verbindet sich mit dem Router und aktiviert sich über die Cloud. Auch beim Einrichten über einen WLAN-Hotspot sieht Tuya eine Freigabe vor. [Kombigeräte im Tuya-SDK](https://developer.tuya.com/en/docs/app-development/android-bluetooth-ble?id=Karv7r2ju4c21) · [Kopplung per WLAN-Hotspot](https://developer.tuya.com/en/docs/app-development/PairHotspot?id=Kam86ucnat7ai)
4. **Im WLAN steuern.** Für die spätere lokale Verbindung benötigt der C5 den Geräteschlüssel. Eine berechtigte Anwendung kann in der Tuya-Geräteabfrage das Feld `local_key` erhalten. Der Schlüssel ist weder das WLAN-Kennwort noch der Pairing-Token. [Tuya-Geräteinformationen](https://developer.tuya.com/en/docs/cloud/7d3f13ae55?id=Kb2rzcwpmvaci)

## Was ein C5 davon übernehmen könnte

Der [ESP32-C5](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c5/product-overview.html) unterstützt WLAN auf 2,4 GHz und Bluetooth Low Energy. Damit ist die Funkverbindung grundsätzlich möglich. Das übliche Funkprotokoll allein erteilt keine Berechtigung für das LSC-Konto.

Tuya dokumentiert für eigene Projekte eine [Schnittstelle zum Erstellen eines Pairing-Tokens](https://developer.tuya.com/en/docs/cloud/d66d3e437a?id=Kag2wv35epd23) und eine [Abfrage des Aktivierungsergebnisses](https://developer.tuya.com/en/docs/cloud/bc5ec0c375?id=Kakxfdymkz85l). Die Token-Anfrage benötigt unter anderem eine dem Projekt zugeordnete Ressource (`asset_id`). Die Dokumentation belegt keinen freien Zugang für beliebige LSC-Produkte.

## Nächster sinnvoller Test

Vor einem Reset muss geklärt sein, ob ein eigenes autorisiertes Projekt die Produktkennung `zptxb3enehf8a1uz` aufnehmen darf und ob der benötigte Kopplungsweg für den C5 verfügbar ist. Erst wenn beides feststeht, lässt sich an einem Testgerät prüfen, ob die Aktivierung gelingt und ob der berechtigte Abruf anschließend den lokalen Schlüssel liefert.

Das Ziel ist ein einziger geführter Vorgang. Die Person vor der Leiste wählt sie aus, bestätigt die Zuordnung und gibt das WLAN frei. Die Software übernimmt die Schlüsselübergabe. Ein gemeinsames Projektgeheimnis gehört weder in die Firmware noch ins öffentliche Repository.

## Was der C5 aktuell erkennen kann

Der Sketch hat einen zeitlich begrenzten Empfangstest und eine getrennte Steuerung für eine bereits gekoppelte Leiste. Der Empfangstest ist **keine Kopplung**. Wenn das Kopplungsfenster der Leiste abgelaufen ist, ist der Test für eine Zuordnung nicht aussagekräftig. Der C5 kann das Fenster nicht selbst wieder öffnen.

Eine entkoppelte Leiste ist über die vorherige IP-Adresse nicht verlässlich erreichbar. Beim Einrichten kann ein Gerät ein **eigenes** WLAN aussenden. Weder der Name des WLANs noch eine Bluetooth-Herstellerkennung beweisen die Identität der Leiste. Der Test verbindet sich deshalb mit keinem gefundenen WLAN und übermittelt keine Zugangsdaten.

Für Tuya-Geräte, die eine Aktivierung ohne eigenen Internetzugang unterstützen, beschreibt Tuya eine App als Vermittler. Auch dieser Weg verwendet die Cloud. Ob das konkrete Modell diese Option unterstützt, ist unbekannt. [Tuya über Bluetooth-Aktivierung](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_plug_play?id=Kc67t84um835t) · [Tuya über Aktivierung per Einrichtungs-WLAN](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_AP?id=Kc67tav8dr57j)
