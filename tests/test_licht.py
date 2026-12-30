"""Prüft die auf dem C5 verwendete Farbumrechnung ohne Zugangsdaten."""
import colorsys
import json
from pathlib import Path
import random
import shutil
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN"
PROGRAM = r"""
#include "Licht.h"
int main() {
  Licht::Befehl b;
  char input[112];
  while (fgets(input, sizeof(input), stdin)) {
    input[strcspn(input,"\n")] = 0;
    if (!Licht::parse(input,b)) puts("FEHLER");
    else if (b.art == Licht::Art::Lesen) puts("LESEN");
    else puts(b.dps);
  }
}
"""


class LichtTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("c++")
        if not compiler:
            raise unittest.SkipTest("C++17-Compiler fehlt")
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.exe = Path(tmp.name) / "licht"
        subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-I", str(SOURCE), "-x", "c++", "-", "-o", str(cls.exe)],
                       input=PROGRAM, text=True, check=True)

    def convert(self, commands):
        out = subprocess.check_output([str(self.exe)], input="\n".join(commands)+"\n",
                                      text=True, timeout=5).splitlines()
        self.assertEqual(len(commands), len(out))
        return out

    def test_schalten_und_weiss(self):
        lines = self.convert(["LESEN", "AN", "AUS", "FARBE #000000", "WEISS 1", "WEISS 100"])
        self.assertEqual(lines[0], "LESEN")
        self.assertEqual([json.loads(s) for s in lines[1:]], [
            {"20": True}, {"20": False}, {"20": False},
            {"20": True, "21": "white", "22": 10},
            {"20": True, "21": "white", "22": 1000},
        ])

    def test_farbnamen(self):
        lines = self.convert(["ROT", "GELB", "GRUEN", "BLAU"])
        for line, hue in zip(lines, (0, 60, 120, 240)):
            self.assertEqual(json.loads(line), {"20": True, "21": "colour", "24": f"{hue:04x}03e801f4"})

    def test_rgb(self):
        rng = random.Random(3200654)
        colours = [(255,0,0), (0,255,0), (0,0,255), (1,1,1), (255,255,255)]
        colours += [tuple(rng.randrange(256) for _ in range(3)) for _ in range(256)]
        lines = self.convert(["FARBE #%02x%02x%02x" % c for c in colours])
        for line, rgb in zip(lines, colours):
            h, s, v = colorsys.rgb_to_hsv(*[n/255 for n in rgb])
            ref = "".join(f"{int(x*y+1e-9):04x}" for x,y in zip((h,s,v),(360,1000,1000)))
            self.assertEqual(json.loads(line), {"20": True, "21": "colour", "24": ref}, str(rgb))

    def test_fehler(self):
        fehler = ["", "FARBE", "FARBE #123", "FARBE #ffffff0", "FARBE #qq0000",
                  "WEISS 0", "WEISS -5", "WEISS 101", "WEISS 50.0", "WEISS 3x", "WEISS "]
        self.assertEqual(self.convert(fehler), ["FEHLER"]*len(fehler))
