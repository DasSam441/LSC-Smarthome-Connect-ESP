"""Simuliert die serielle Verbindung. Keine Funkübertragung, kein Passwortdialog."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import sys
import types
from unittest import TestCase
from unittest.mock import patch

# Für die Offline-Tests ist kein USB-Treiber nötig.
with patch.dict(sys.modules, {"serial": types.ModuleType("serial"),
                              "serial.tools": types.SimpleNamespace(list_ports=None)}):
    from tools import wlan_einrichten as wlan


class Port:
    def __init__(self, *antworten):
        self.antworten = iter(antworten)
        self.gesendet = []

    def write(self, data):
        self.gesendet.append(data)

    def readline(self, limit):
        return next(self.antworten)[:limit]


BEREIT = b"LSC-C5 WLAN=FEHLT KEY=FEHLT ZEIT=OK ZIEL=FEHLT"
NAME = b"NETZ HEIMNAME"
PW = b"NETZ HEIMPASSWORT"
DATEN = (b"Beispiel", b'Nur-im-Test 42!"')
ERWARTET = [b"STATUS\n", b"APHEIM\n", DATEN[0]+b"\n", DATEN[1]+b"\n"]


class WlanTest(TestCase):
    def test_erfolg_und_kein_echo(self):
        p = Port(BEREIT, NAME, PW, *DATEN, b"NETZ HEIMTEST=1", b"NETZ START",
                 b"NETZ TLS=1 FEHLER=0", b"NETZ TLS_GESENDET=1",
                 b"NETZ AP_ANTWORT=1 ANGENOMMEN=1", b"NETZ STOPP")
        with patch.object(wlan, "eingabe", return_value=DATEN), redirect_stdout(io.StringIO()) as out:
            wlan.uebergabe(p)
        self.assertEqual(p.gesendet, ERWARTET)
        self.assertIn("angenommen", out.getvalue())
        for wert in DATEN:
            self.assertNotIn(wert.decode(), out.getvalue())

    def test_abbruch(self):
        p = Port(BEREIT)
        with patch.object(wlan, "eingabe", return_value=None), self.assertRaises(SystemExit):
            wlan.uebergabe(p)
        self.assertEqual(p.gesendet, [b"STATUS\n"])

    def test_falsche_firmware(self):
        p = Port(BEREIT, b"NETZ BELEGT")
        with patch.object(wlan, "eingabe", return_value=DATEN), self.assertRaises(SystemExit):
            wlan.uebergabe(p)
        self.assertEqual(p.gesendet, ERWARTET[:2])

    def test_kein_kennwort_ohne_rueckfrage(self):
        p = Port(BEREIT, NAME, b"NETZ STOPP")
        with patch.object(wlan, "eingabe", return_value=DATEN), self.assertRaises(SystemExit):
            wlan.uebergabe(p)
        self.assertEqual(p.gesendet, ERWARTET[:3])

    def test_kein_erfolg_ohne_quittung(self):
        p = Port(BEREIT, NAME, PW, b"NETZ HEIMTEST=1", b"NETZ START",
                 b"NETZ TLS_GESENDET=1", b"NETZ STOPP")
        with patch.object(wlan, "eingabe", return_value=DATEN), redirect_stdout(io.StringIO()), \
                self.assertRaisesRegex(SystemExit, "ohne positive Bestätigung"):
            wlan.uebergabe(p)

    def test_grenzen_in_bytes(self):
        for eingaben in ((b"x"*33,), (b"",), (b"x\r",), (b"x", b"p"*7),
                          (b"x", b"p"*64), (b"x", b"pass\nwort")):
            with patch.object(wlan, "dialog", side_effect=eingaben):
                self.assertIsNone(wlan.eingabe())
        with patch.object(wlan, "dialog", side_effect=(b"x"*32,b"p"*63)):
            self.assertEqual(wlan.eingabe(),(b"x"*32,b"p"*63))
