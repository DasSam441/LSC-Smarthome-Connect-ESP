# Wie kommt die Leiste ins WLAN?

**Aktueller Stand der Steuerung** — Die folgenden Messungen beschreiben die Einrichtungsversuche vor der Aktivierung. [Mit einmaliger Freigabe in LSC Smart Connect hat der C5 die Leiste anschließend lokal geschaltet.](C5-HOME.md#lsc-lampe-einrichten-und-per-qr-code-hinzufügen) Eine bereits gekoppelte Leiste bitte nicht zurücksetzen.

Der ESP32-C5 hat bei einer **LSC 3200654.1** den WLAN-Namen und das Passwort über den Einrichtungs-Hotspot übergeben. Die Leiste blieb im Originalzustand. Die Einrichtung erforderte keine App, kein Konto und kein Aktivierungstoken. Bluetooth diente der Erkennung. Die eigentliche Übergabe lief per WLAN.

## Einrichtung mit dem Mac

Für das [dauerhafte WLAN-Profil des C5](C5-HOME.md#erstes-wlan-einrichten-oder-wlan-wechseln) gibt es die Weboberfläche. Die folgende Übergabe an eine ungekoppelte Leiste erfordert einen C5 mit inaktiver WLAN-Verbindung. Sie verwendet temporäre Anmeldedaten und ändert das gespeicherte Profil des C5 nicht.

Für eine bereits verbundene Leiste ist dieser Schritt erledigt. Das Werkzeug dient zur Ersteinrichtung oder nach einem gewollten WLAN-Wechsel. Eine bestehende Kontobindung und Szenen lassen sich damit nicht wiederherstellen.

Der [Mac-Assistent](../LSC-WLAN-einrichten.command) braucht Python 3.9 oder neuer mit pyserial und den C5 mit der [geprüften Firmware](../firmware/LeisteWLAN/LeisteWLAN.ino). Bei fehlendem Python-Paket einmal im Projektordner eine lokale Umgebung einrichten.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install pyserial
./LSC-WLAN-einrichten.command --pruefen
```

Der letzte Befehl fragt nur den Status ab. Für die Einrichtung den Assistenten ohne Argumente starten. Nur einen ESP per USB anschließen.

1. Im Dialog den exakten WLAN-Namen eingeben, im zweiten Feld das Passwort. Der Name darf 1 bis 32 Byte lang sein, das Passwort 8 bis 63 Byte. Die Eingabe wird nicht auf der Befehlszeile übergeben.
2. Die eigene Anmeldung des C5 am geschützten 2,4-GHz-WLAN abwarten. Bei einem Fehler endet der Vorgang, bevor Daten an die Leiste gehen.
3. Bei laufender Suche nur die eigene, noch ungekoppelte Leiste zum Blinken bringen. Laut [Action-Anleitung, Seite 10](https://asset.action.com/image/upload/v1754316650/Final/Documents/Quality%20Product%20Documents/3219269_UserManual_LSC_Smart_RGBIC_Neon_Strip_6m.pdf#page=10) dazu die Leiste dreimal aus- und wieder einschalten. Das Gehäuse des C5 bleibt geschlossen.
4. Die Bestätigung abwarten und dann am Router nachsehen, ob die Leiste aktuell angemeldet ist. Ein gespeicherter älterer Geräteeintrag allein genügt nicht. Bei einer Bestätigung ohne sichtbare Verbindung zuerst den Router prüfen, bevor man die Leiste erneut zurücksetzt.

Der C5 verwendet die persönlichen Daten nur im Arbeitsspeicher. Er beendet die Suche nach rund fünf Minuten. Das Gerät behält die WLAN-Konfiguration für den Betrieb. Bei offenem Internetzugang kann die Originalfirmware der Leiste nach der Einrichtung selbst Kontakt zu externen Diensten suchen. Der Test ändert keine Regeln am Router.

## Was an der Leiste gemessen wurde

| Schritt | Messergebnis |
| --- | --- |
| Vor der Übergabe | Die bisherige Adresse lieferte keine Antwort. |
| Einrichtungsmodus | Derselbe einzelne offene Zugangspunkt und die Produktkennung `zptxb3enehf8a1uz` mit Bluetooth-Dienst FD50 erschienen gemeinsam in drei aufeinanderfolgenden Messungen. |
| Gerätedaten | Zwei geprüfte lokale Meldungen stimmten bei Kennung und Gateway überein. Das Gerät meldete den Einrichtungsmodus, Protokollversion 3.5 und eine ausstehende Aktivierung. |
| Verbindung | Der C5 verband sich mit dem Zugangspunkt. Die Leiste eröffnete die TLS-Sitzung, die beide Seiten erfolgreich aushandelten. |
| Abgetrenntes Testnetz | Die Leiste bestätigte die Übergabe, meldete sich am kurzlebigen WLAN des C5 an und erhielt per DHCP eine IP-Adresse. Es gab keinen Internetzugang. |
| Heim-WLAN | Der C5 prüfte das WLAN selbst. Die Leiste bestätigte den Empfang der verschlüsselten Übergabe. Danach trennte sich der C5. Die bekannte Leiste antwortete im Heimnetz mehrfach mit passender Hardwareadresse. Bei elf weiteren Prüfungen im Abstand von 30 Sekunden war sie durchgehend erreichbar. |

Die Zuordnung beruht auf dem zeitlichen Zusammenhang, der Produktkennung, dem einzigen passenden Einrichtungs-WLAN sowie den wiederholten Geräteangaben. Diese Merkmale sind kein individuelles Gerätezertifikat. Die spätere Erreichbarkeit wurde separat anhand der schon vor dem Versuch bekannten Hardwareadresse geprüft.

## Warum der erste Versuch zurückgesetzt wurde

Der [ursprüngliche Versuch nach Tuya Cloudless](https://github.com/11z4t/tuya-cloudless/blob/55a29f18472010ee171947407d07e97b5e429f5f/custom_components/tuya_cloudless/pairing_ui/app.js#L1537-L1550) erwartete HTTP auf Port 80. Das Gateway setzte die TCP-Verbindung dreimal vor der ersten HTTP-Anfrage zurück. Damit war eine Ablehnung des Passworts ausgeschlossen. Welche interne Regel den Reset auslöste, wurde nicht gemessen.

Die erfolgreiche Übergabe folgte stattdessen der veröffentlichten Implementierung für den Einrichtungs-Hotspot. Die folgenden Punkte waren entscheidend.

- [TuyaOpen](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/ap_netcfg.c#L875-L901) sendet im verwendeten Modus Einrichtungsmeldungen über UDP 6667. Der C5 überprüft deren Integrität und verarbeitet ausschließlich Meldungen des zugewiesenen lokalen Gateways.
- Der C5 öffnet die TCP-Verbindung zum [Einrichtungsdienst](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/ap_netcfg.c#L308-L347) auf Port 6668. Auf demselben Socket sendet die Leiste das erste TLS-Paket. Die [Rollenverteilung im Tuya-Code](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/tuya_transport/src/tls/tuya_tls.c#L580-L609) wurde durch den Empfang des ClientHello auf dem C5 bestätigt.
- Die Leiste erhielt nur die Felder `ssid` und `passwd`. In [Tuyas Empfänger](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/ap_netcfg.c#L221-L306) ist das Tokenfeld optional. Der [Verbindungsaufbau zum Router](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/netconn_wifi.c#L369-L408) ist ein eigener Schritt. Die konkrete Leiste nahm beide WLAN-Angaben ohne Token an.

## Diagnose

| Meldung | Bedeutung |
| --- | --- |
| `HEIMTEST=1` | Der C5 selbst hat das gewünschte WLAN erreicht. |
| `PASSEND=2` | Die beiden geprüften Einrichtungsmeldungen passen zusammen. |
| `CLIENTHELLO=1`, `TLS=1` | Die Leiste hat die verschlüsselte Sitzung eröffnet und der Verbindungsaufbau war erfolgreich. |
| `TLS_GESENDET=1` | Der C5 hat die Konfigurationsnachricht gesendet. |
| `AP_ANTWORT=1 ANGENOMMEN=1` | Die Leiste hat den Empfang positiv bestätigt. Der Beitritt ist separat zu prüfen. |
| `ANMELDUNG=1 DHCP=1` | Im abgetrennten Testnetz hat sich ein Gerät angemeldet und eine Adresse erhalten. |
| `NETZ STOPP` | Der C5 hat seinen Versuch beendet und sein WLAN abgeschaltet. |

Der Assistent nutzt `APHEIM`. Der Diagnosebefehl `APTEST` übergibt einmalige Daten eines temporären Testnetzes und ist nur für eine ungekoppelte Leiste bestimmt. `FINDEN` dient der passiven Suche. Die früheren Befehle `NETZTEST` und `NETZTEST BLINKT` prüfen ausschließlich den HTTP-Versuch mit Zufallsdaten. `STOPP` beendet eine aktive Suche nach dem laufenden Schritt.

## Grenzen

Die [Tuya-Dokumentation für die Kontoeinrichtung](https://developer.tuya.com/en/docs/iot-device-dev/tuyaos-package-networking-wifible?id=Kbfxri1h48k7f) beschreibt zusätzlich einen Aktivierungstoken. Im Versuch gab es keine Kontoeinrichtung, keine Aktivierung und keinen neuen lokalen Geräteschlüssel. Eine lokale Gerätemeldung nach dem Beitritt bestätigte die erwartete Produktkennung, Version 3.5 und `active=0`. Die [Steuerung](TEST.md) erfordert eine eigene Sitzung. Das Verhalten nach erneutem Stromausfall und die Übertragbarkeit auf andere Modelle oder Firmwarestände wurden nicht geprüft.

## Kann der C5 den Geräteschlüssel selbst vergeben?

Für die geprüfte LSC 3200654.1 mit Originalcontroller ist keine Schnittstelle zur freien Schlüsselvergabe belegt. Bei der Nachprüfung blieb die Leiste im WLAN. Es wurde weder ein neuer Schlüssel geschrieben noch eine Aktivierung ausgelöst.

**Messung an der Leiste.** Die Meldung von der bekannten Hardwareadresse enthielt die passende Produktkennung, Version 3.5 und weiterhin `active=0`. Das Feld `token` war ein boolescher Wert. Daraus lässt sich kein Schlüssel für die Lichtsteuerung entnehmen. Auch `clientLink=3` belegt für sich keine lokale Aktivierungsmöglichkeit. Direkte Anfragen nach den lokalen Kopplungsdiensten von Matter und HomeKit erhielten im aktuellen Zustand keine Antwort. Das schließt eine Unterstützung in anderen Betriebszuständen nicht aus.

**Veröffentlichter Code.** Die [WLAN-Konfiguration](https://github.com/tuya/TuyaOpen/blob/94f3831913337c7bf19234bb6e8f9bcda5a46521/src/system/netmgr/src/ap_netcfg.c#L221-L306) enthält keine freie Vergabe von `localKey`. TuyaOpen-Core verarbeitet die [Aktivierungsantwort](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/cloud/tuya_iot.c#L287-L393) und übernimmt den [lokalen Schlüssel aus den Aktivierungsdaten](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/cloud/tuya_iot.c#L104-L131). Der [Lesezugriff im SDK](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/cloud/tuya_iot.h#L365-L373) bezieht sich auf den eigenen Geräteclient. Er richtet keinen Schlüssel auf einer anderen Leiste ein. Der Quellstand ist eine Referenz. Die genaue Firmwareversion der Leiste ist unbekannt.

| Geprüfter Weg | Voraussetzung laut Hersteller |
| --- | --- |
| [Bindung im Heimnetz](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_lan?id=Kcogfpv7g7eb9) | Für die Bindung übergibt die App einen Aktivierungstoken. |
| [Automatische Aktivierung](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_auto?id=Kcrba9brlf0an) | Die Cloud stellt dem Gerät den Token bereit. |
| Aktivierung ohne Internetzugang der Leiste über [WLAN](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_AP?id=Kc67tav8dr57j) oder [Bluetooth](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_device_active_plug_play?id=Kc67t84um835t) | Die App wickelt die Aktivierung stellvertretend über die Cloud ab. |

Der USB-Befehl `KEY` lädt einen bereits gültigen Schlüssel in den Arbeitsspeicher des C5. Er schreibt nichts in den Controller der Leiste. Ein erneuter WLAN-Test ist für diese Frage nicht erforderlich.

## Direkte WLAN-Fernbedienung

Die Leiste beantwortete die letzte Prüfung im Heimnetz mit passender Modellkennung, `active=0` und Protokollversion 3.5. Im [Referenzcode von Tuya](https://github.com/tuya/TuyaOpen-Core/blob/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/iot-core/lan/tuya_lan.c#L1512-L1517) setzt der normale lokale Steuerdienst eine Aktivierung voraus. Der erfolgreiche WLAN-Beitritt allein reicht dafür nicht.

Daneben beschreibt Tuya eine [direkte WLAN-Fernbedienung mit FFC](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_remote_wifi_ffc?id=Kd5s860mw66uf). Die lokale Variante braucht auf der Senderseite keine Cloud-Aktivierung. Auf der Empfängerseite muss die Firmware FFC unterstützen und ein Zeitfenster zur Bindung öffnen. Für die LSC 3200654.1 ist diese Unterstützung bislang unbelegt. Das Blinken bei der WLAN-Einrichtung weist kein FFC-Zeitfenster nach.

### Unterstützt die LSC 3200654.1 den Empfang?

**Offen.** Vier aufeinanderfolgende WLAN-Meldungen stimmten bei Quelladresse, Hardwareadresse und Produktkennung überein. Die frühere Gerätekennung ließ sich beim Abgleich nicht bestätigen. Keine der vier Meldungen wies eine Funktion für WLAN-Fernbedienungen ausdrücklich aus. Eine weitere Meldung enthielt `ablilty=0` (Schreibweise des Geräts), `sl=0`, `wf_cfg=true` und `clientLink=3`. Für keines dieser Felder liegt eine dokumentierte Zuordnung zu FFC vor.

- Das [Handbuch von Action](https://asset.action.com/image/upload/v1754316650/Final/Documents/Quality%20Product%20Documents/3219269_UserManual_LSC_Smart_RGBIC_Neon_Strip_6m.pdf#page=1) führt die 3-Meter-Version unter 3200654.1 und 5425001501. Die [Hinweise zur Smart Remote](https://www.action.com/de-de/kundendienstseite/faq/lsc-smart-connect/) nennen Leuchtmittel und Steckdosen. Sie bestätigen FFC für diese Leiste nicht.
- Das [veröffentlichte Geräteprofil](https://github.com/make-all/tuya-local/issues/3046) für dieselbe Produktkennung beschreibt die Datenpunkte für den Schaltzustand, die Helligkeit und die Farbe. Diese Liste enthält keine Aussage zur Funkanbindung einer Fernbedienung.
- Laut [Ablaufdiagramm von Tuya](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_remote_wifi_ffc?id=Kd5s860mw66uf) kündigt zuerst der Sender seine Bereitschaft an. Erst dann schickt der Empfänger im Bindungsfenster eine Anfrage. Die Geräte handeln bei der Kopplung einen Schlüssel aus. Das Ausbleiben einer spontanen Meldung im Heimnetz ist daher kein Ausschlusskriterium. Ein positiver Test wäre eine bestätigte FFC-Bindung mit der Leiste und ein quittierter, am Gerät überprüfter Lichtbefehl.

### Prüfung des Senders für den ESP32-C5

- Das [Sendebeispiel für Tuya T2](https://github.com/tuya/tuyaos-development-board-t2/blob/4ff5233f142f2ae3aa6e0bf0933331b290eb3651/software/TuyaOS/apps/tuyaos_demo_examples/src/examples/service_ffc_master/example_ffc_master.c#L76-L111) ruft `tuya_iot_wifi_ffc_send` auf. Die [Anleitung](https://github.com/tuya/tuyaos-development-board-t2/blob/4ff5233f142f2ae3aa6e0bf0933331b290eb3651/software/TuyaOS/apps/tuyaos_demo_examples/src/examples/service_ffc_master/README.md#L50) verlangt für die Kopplung eine eigene Entwicklungsumgebung für WLAN-Fernbedienungen. Die mitgelieferte [Konfiguration](https://github.com/tuya/tuyaos-development-board-t2/blob/4ff5233f142f2ae3aa6e0bf0933331b290eb3651/software/TuyaOS/include/base/include/tuya_iot_config.h#L268-L273) aktiviert die Empfängerrolle.
- Alle 354 mit `readelf` geprüften Objektdateien in `libtuyaos.a` sind für ARM gebaut. Der C5 verwendet RISC-V. Der Linker des C5 wies die Bibliothek mit `file in wrong format` zurück.
- In den geprüften Quellen des T2-Beispielpakets, von [TuyaOpen](https://github.com/tuya/TuyaOpen/tree/94f3831913337c7bf19234bb6e8f9bcda5a46521), [TuyaOpen-Core](https://github.com/tuya/TuyaOpen-Core/tree/3e034c28e69e89b98ea3e0a4debb783ab0af01b7) und [TuyaOpen-esp32](https://github.com/tuya/TuyaOpen-esp32/tree/2f959eac78a90472ce84c22cccc9acd04831fe53) fand sich keine portierbare Implementierung dieser Sendefunktion.

Der eigene [Kopplungsversuch für den lokalen Modus](../versuche/FfcC5/LokalerSender.cpp) ließ sich mit den [öffentlichen Deklarationen](https://github.com/tuya/tuyaos-development-board-t2/blob/4ff5233f142f2ae3aa6e0bf0933331b290eb3651/software/TuyaOS/include/components/svc_wifi_ffc/include/ffc_app.h) für den C5 übersetzen. Die Objektdatei benötigt die Funktionen `tuya_iot_wifi_ffc_init`, `tuya_iot_wifi_ffc_control` und `tuya_iot_wifi_ffc_bind`. Keine der 159 überprüften Bibliotheken des installierten ESP32-C5-Pakets 3.3.12 stellt diese Funktionen bereit. Die [Beschreibung von Tuya](https://github.com/tuya/tuyaos-development-board-t2/blob/4ff5233f142f2ae3aa6e0bf0933331b290eb3651/software/TuyaOS/apps/tuyaos_demo_examples/src/examples/service_ffc_master/README.md#L22) überlässt das Verpacken der Nachrichten TuyaOS. Sie spezifiziert weder den Aufbau der Funknachrichten noch die Lichtbefehle der LSC-Leiste.

Der Test endete vor dem Senden. Für einen Funkversuch fehlt eine zum C5 passende Senderbibliothek, portierbarer Quellcode oder eine vollständige Protokollspezifikation. Die C5-Firmware wurde für diesen Versuch weder ersetzt noch ergänzt. Das Verhalten der Leiste gegenüber einem FFC-Sender ist daher offen. Die bestehende WLAN-Einrichtung bleibt erhalten.

### Gibt es einen unabhängigen FFC-Sender?

Die Suche nach einem Sender für die Originalfirmware ergab bisher keinen ausführbaren Kandidaten für den C5.

| Projekt | Was sich damit prüfen ließ |
| --- | --- |
| [LSC SmartDimmer](https://github.com/fust/LSC_SmartDimmer) | Das Projekt dokumentiert einen LSC-Dimmer. Es liefert keinen portierbaren WLAN-Sender. Aus der Unterstützung des Dimmers folgt keine Kompatibilität der Neonleiste. |
| [OpenBeken](https://github.com/openshwprojects/OpenBK7231T_App/tree/e7b73ac431b2c6714f16e31032f09c45ed997d56), [ESPHome](https://github.com/esphome/esphome/tree/956fcf511008790b27108cdfec418604aebe63c9), [Tasmota](https://github.com/arendst/Tasmota/tree/d7a45238789b5ddd0636dc96c91578e57ef62a36) und [Tuya Cloudless](https://github.com/11z4t/tuya-cloudless/tree/55a29f18472010ee171947407d07e97b5e429f5f) | Die geprüften Quelltexte und Anleitungen enthielten keinen erkennbaren FFC-Sender. Die gleiche Suche fand im [Tuya-T2-Paket](https://github.com/tuya/tuyaos-development-board-t2/tree/4ff5233f142f2ae3aa6e0bf0933331b290eb3651) unter anderem das Sender- und das Empfängerbeispiel. Eine anders benannte Implementierung kann der Textsuche entgehen. |
| [LynkTuyaLocal](https://github.com/F1chter/LynkTuyaLocal) | Die Bibliothek für ESP32 setzt beim LAN-Protokoll 3.5 den bereits gültigen lokalen Geräteschlüssel voraus. |
| [Action HDMI Sync Box](https://github.com/matiserv/action-hdmi-sync-box) | Die Software ersetzt die Firmware einer anderen Steuereinheit. Der [LSC-Support zu Wireless Sync](https://help.calex.eu/hc/nl/community/posts/40738975112221-Wireless-Sync-compatibiliteit-met-andere-LSC-Smart-Connect-lampen) nennt nur die Typen 3225770 und 3225769 als Empfänger. Die 3200654.1 steht außerhalb dieser Liste. |

Auch die Fernbedienungen müssen getrennt betrachtet werden. Die [LSC-Fernbedienung](https://asset.action.com/image/upload/v1730447781/Final/Documents/Quality%20Product%20Documents/2579616v_970768.1_doc_ce.pdf) trägt die Modellkennung TLS626. Beim [Calex-Modell](https://docs.calex.eu/doc/4292041.pdf) lautet sie TLS632. [Calex schließt die eigenen LED-Streifen ausdrücklich aus](https://help.calex.eu/hc/en-gb/articles/8634443876125-Which-smart-bulbs-and-devices-does-my-Smart-Remote-work-on). Das lässt sich nicht auf die LSC-Leiste übertragen.

Für einen Test mit dem C5 muss ein Kandidat die **lokale** FFC-Bindung als Sender und die anschließende Steuerung unterstützen. Das vorhandene C++-Beispiel kann als Einstieg für eine kompatible TuyaOS-Bibliothek dienen. Ein unabhängiger Sender darf eine andere Schnittstelle haben. Erst eine bestätigte Bindung und ein am richtigen Gerät beobachteter Lichtwechsel belegen die Funktion.

### Direkte Farbdaten im Heimnetz

Für diesen Versuch sendete der Mac ausschließlich an die bekannte WLAN-Adresse der Leiste. Vor dem Test stimmten Produktkennung, Quelladresse und Hardwareadresse mit den vorherigen Beobachtungen überein. Das Gerät meldete weiterhin Protokoll 3.5 und `active=0`. Der C5 blieb unverändert.

- Zwei gezielte Anfragen nach dem [WLED-Dienst](https://github.com/wled/WLED/blob/main/wled00/wled.cpp) über DNS-SD ergaben keine Antwort. Das allein schließt Unterstützung nicht aus.
- Bei zwei [DDP-Statusabfragen](https://www.3waylabs.com/ddp/) blieb die Antwort ebenfalls aus. Ein einzelnes grünes DDP-Lichtbild für die ersten zwölf RGB-Pixel ging direkt an die Leiste. Für diese Übertragung meldete der Netzwerkstapel `ECONNREFUSED`. Damit war der DDP-Empfang am Standardanschluss UDP 4048 in diesem Zustand nicht erreichbar. Eine Lichtänderung ist nicht bestätigt.
- Das [Profil zur Produktkennung](https://github.com/make-all/tuya-local/issues/3046) enthält Datenpunkt 28 (`control_data`). Tuya führt ihn als [Echtzeiteinstellung](https://developer.tuya.com/en/docs/iot/product-function-definition?id=K9s9rhj576ypf) innerhalb der Gerätesteuerung. Daraus ergibt sich kein separater WLAN-Zugang. [Tuya beschreibt den regulären LAN-Betrieb](https://developer.tuya.com/en/docs/iot-device-dev/TuyaOS-iot_abi_lan_dev_ctrl?id=Kcogloltxvej1) für aktivierte Geräte.

Dieser Versuch betraf die Lichtsteuerung im Heimnetz. Die Unterstützung der separaten FFC-Fernbedienung bleibt offen.
