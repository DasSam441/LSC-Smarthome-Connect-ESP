# LSC-Smarthome-Connect-ESP

Ein ESP32-C5 soll die LSC Smart Connect Neonleiste **3200654.1 (3 m)** über WLAN steuern. Der Originalcontroller bleibt eingebaut. Am ESP ist kein Tastendruck nötig.

**Stand des Versuchs** · Die Firmware lässt sich für den ESP32-C5 bauen. Für die Bedienung benötigt sie derzeit den lokalen Geräteschlüssel der Leiste. Die Ersteinrichtung ohne zusätzliche App ist offen. Eine erfolgreiche Schaltung der echten Leiste steht noch aus.

> Bitte eine bereits gekoppelte Leiste für diesen Versuch nicht zurücksetzen. Der Sketch kann sie noch nicht wieder anmelden.

## Warum reicht ein Reset nicht?

Die Leiste kann sich beim Einrichten per Bluetooth melden. Für die anschließende Aktivierung sieht Tuya eine Freigabe aus der Cloud vor. Diese Freigabe und der Schlüssel für die spätere Steuerung im WLAN sind zwei verschiedene Dinge. [Kopplung, Quellen und offene Fragen](docs/KOPPLUNG.md)

## Was funktioniert schon?

| Teil | Prüfstand |
| --- | --- |
| Programm für den ESP32-C5 | Mit Arduino-ESP32 3.3.12 und 8 MB Flash kompiliert |
| Keine Schaltversuche ohne Schlüssel | Am ESP32-C5 ohne Schlüssel geprüft |
| Zieladresse frei wählbar | Gültige und ungültige Eingaben am C5 geprüft |
| Status, Ein, Aus, Rot, Grün, Blau | Befehle implementiert. Rückmeldung der Leiste ausstehend |
| Empfang von Einrichtungssignalen | Start, Stopp und erneuten Start auf dem C5 geprüft. Keine Leiste eindeutig erkannt |
| Automatische Ersteinrichtung | Noch nicht implementiert |

## Wo geht es weiter?

- [Einrichtung und Test](docs/TEST.md) für eine bereits gekoppelte Leiste mit bekanntem Schlüssel
- [WLAN-Firmware](firmware/LeisteWLAN/LeisteWLAN.ino) mit manuellen Testbefehlen über USB
- [Untersuchung der Kopplung](docs/KOPPLUNG.md) für das Ziel einer geführten Einrichtung ohne manuelles Kopieren von Schlüsseln

Keine Zugangsdaten, Geräte-IDs oder seriellen Mitschnitte in Issues oder Pull Requests hochladen.

### Verwendete Bibliothek

[LynkTuyaLocal 1.1.0](https://github.com/F1chter/LynkTuyaLocal/tree/43d18dae0499e11a5b4d664ead58f8ffc4187ad7) wird mit ihrer [MIT-Lizenz](firmware/LeisteWLAN/LICENSE-LynkTuyaLocal.txt) mitgeliefert. Im mitgelieferten Header wurde der Empfangspuffer für längere Statusmeldungen auf 2048 Byte vergrößert und ein bedingter Debug-Aufruf eingeklammert. Die Debug-Ausgabe bleibt deaktiviert.
