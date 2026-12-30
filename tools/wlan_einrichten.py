"""Lokale WLAN-Übergabe für den LSC-C5 am Mac. Benötigt Python 3.9 und pyserial."""
import os
import re
import subprocess
import sys
import time

import serial
from serial.tools import list_ports


def dialog(frage, verdeckt=False):
    # Der Aufruf enthält nur den festen Fragetext. Keine WLAN-Daten in Argumenten.
    hidden = "with hidden answer" if verdeckt else ""
    skript = f'''set antwort to display dialog "{frage}" with title "LSC 3200654.1 – WLAN über den C5" default answer "" {hidden} buttons {{"Abbrechen", "Weiter"}} default button "Weiter" cancel button "Abbrechen" giving up after 180
if gave up of antwort then return ""
return text returned of antwort'''
    r = subprocess.run(
        ["/usr/bin/osascript", "-e", skript], stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=200,
    )
    if r.returncode != 0:
        return b""
    return r.stdout.removesuffix(b"\n")


def eingabe():
    name = dialog("Wie heißt dein 2,4-GHz-WLAN? Der C5 übergibt die Daten lokal an deine blinkende Leiste.")
    if not 1 <= len(name) <= 32 or any(x in name for x in (0, 10, 13)):
        return None
    pw = dialog("WLAN-Passwort eingeben. Es bleibt außerhalb des Chats und wird nur für die lokale Einrichtung verwendet.", True)
    if not 8 <= len(pw) <= 63 or any(x in pw for x in (0, 10, 13)):
        return None
    return name, pw


def empfangen(port, frist):
    ende = time.monotonic() + frist
    while time.monotonic() < ende:
        # Ausschließlich bekannte Statusmeldungen auswerten. Kein Echo an den Mac.
        zeile = port.readline(220).decode("ascii", "ignore").strip()
        if re.fullmatch(r"LSC-C5 WLAN=FEHLT KEY=FEHLT ZEIT=(OK|FEHLT) ZIEL=FEHLT", zeile):
            return "BEREIT"
        if re.fullmatch(r"NETZ (?:HEIMNAME|HEIMPASSWORT|START|STOPP|ZEITENDE|BELEGT|WLANFEHLER|BANDFEHLER|BLEFEHLER|(?:[A-Z0-9_]+=-?[0-9]+ ?){1,9})", zeile):
            return zeile
    raise TimeoutError


def bereit(port):
    port.write(b"STATUS\n")
    return empfangen(port, 7) == "BEREIT"


def uebergabe(port):
    if not bereit(port):
        sys.exit("Der C5 ist bereits beschäftigt.")
    daten = eingabe()
    if not daten:
        sys.exit("Eingabe abgebrochen oder ungültig. Es wurden keine Zugangsdaten gesendet.")
    port.write(b"APHEIM\n")
    if empfangen(port, 6) != "NETZ HEIMNAME":
        sys.exit("Der C5 ist für die WLAN-Übergabe nicht bereit.")
    port.write(daten[0] + b"\n")
    if empfangen(port, 6) != "NETZ HEIMPASSWORT":
        sys.exit("Der C5 hat den WLAN-Namen nicht angenommen.")
    port.write(daten[1] + b"\n")
    del daten
    print("Der C5 prüft das 2,4-GHz-WLAN.")
    if empfangen(port, 28) != "NETZ HEIMTEST=1":
        sys.exit("Anmeldung des C5 fehlgeschlagen. Prüfe WLAN-Name, Passwort und 2,4-GHz-Empfang.")
    if empfangen(port, 10) != "NETZ START":
        sys.exit("Die Suche konnte nicht gestartet werden.")
    print("WLAN geprüft. Falls die eigene, noch ungekoppelte Leiste nicht blinkt,")
    print("schalte sie jetzt dreimal aus und wieder ein. Am C5 ist nichts zu tun.")
    ok = False
    gesendet = False
    try:
        while True:
            status = empfangen(port, 50)
            if status == "NETZ STOPP":
                break
            if status == "NETZ TLS=1 FEHLER=0":
                print("Die verschlüsselte Verbindung zur Leiste steht.")
            elif status == "NETZ TLS_GESENDET=1":
                gesendet = True
            elif status == "NETZ AP_ANTWORT=1 ANGENOMMEN=1":
                ok = True
    except (KeyboardInterrupt, TimeoutError):
        port.write(b"STOPP\n")
        raise
    if ok:
        print("Die Leiste hat die Daten angenommen. Der Router zeigt, ob sie eine Adresse erhalten hat.")
    elif gesendet:
        sys.exit("Die Übertragung blieb ohne positive Bestätigung. Bitte zuerst die Geräteliste am Router prüfen.")
    else:
        sys.exit("Keine bestätigte Übergabe. Nur eine eigene Leiste gleichzeitig in den Kopplungsmodus bringen.")


def main():
    os.umask(0o077)
    ports = [p.device for p in list_ports.comports()
             if (p.vid, p.pid) == (0x303A, 0x1001) and p.device.startswith("/dev/cu.usbmodem")]
    if len(ports) != 1:
        sys.exit("Bitte genau einen LSC-C5 per USB anschließen.")
    with serial.Serial(port=None, baudrate=115200, timeout=.3, write_timeout=2, exclusive=True) as port:
        port.dtr = False
        port.rts = False
        port.port = ports[0]
        port.open()
        port.dtr = True
        time.sleep(.8)
        port.reset_input_buffer()
        if sys.argv[1:] == ["--pruefen"]:
            if not bereit(port):
                sys.exit("C5 ist nicht bereit.")
            print("Der LSC-C5 ist bereit.")
            return
        if sys.argv[1:]:
            sys.exit("Der Assistent nimmt keine WLAN-Daten als Argumente entgegen.")
        uebergabe(port)


if __name__ == "__main__":
    try:
        main()
    except (OSError, TimeoutError, subprocess.SubprocessError, KeyboardInterrupt):
        sys.exit("Einrichtung unterbrochen. Der C5 beendet eine laufende Suche nach spätestens fünf Minuten.")
