"""Prüft die auf dem C5 erzeugten statischen L920-5-Szenen."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

FW = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN"


@unittest.skipUnless(shutil.which("c++"), "C++ fehlt")
class TapoZonen(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        code = r'''
#include "Rennplan.h"
#include "TapoZonenbild.h"
#include <cassert>
#include <iostream>
using namespace TapoBild;
using namespace Startfolge;
int main(){
  Rennplan::Profil profil{};auto &p=profil.plan;
  p.gesamt=p.sichtbar=anzahl;
  for(unsigned i=0;i<anzahl;i++)p.feld[i]=1+i/10;
  assert(p.gueltig()&&p.stufen()==5);
  Rennplan::Ablauf l;
  l.signal(profil,Rennplan::Ereignis::Rot,0,true);
  for(unsigned i=0;i<5;i++){
    l.weiter(profil,400*i);
    assert(l.phase==Bild::Rot&&l.schritt==i+1);
    std::cout<<szene(p.bis(l.schritt),0,100,p.hell,i)<<'\n';
  }
  assert(l.weiter(profil,2000)&&l.phase==Bild::Gelb);
  std::cout<<szene(alle,53,100,p.hell,5)<<'\n';
  assert(l.weiter(profil,3300)&&l.phase==Bild::Gruen);
  std::cout<<szene(alle,130,100,p.hell,6)<<'\n';
  std::cout<<szene(bereich(1,1)|bereich(50,50),359,100,100,7)<<'\n';
  assert(bereich(1,50)==alle&&bereich(50,50)==(uint64_t(1)<<49));
  assert(!bereich(0,1)&&!bereich(1,51)&&!bereich(5,2));
  assert(szene(0,0,100,50,9).empty()&&szene(alle+1,0,100,50,9).empty());
  assert(szene(1,0,100,0,9).empty()&&szene(1,360,0,50,9).empty());
  assert(szene(alle,359,100,100,0xffffffff).size()<1152);
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)/"test"
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Werror", "-I", str(FW),
                            "-x", "c++", "-", "-o", str(out)], input=code, text=True, check=True)
            data = subprocess.check_output([str(out)], text=True, timeout=5)
        cls.frames = [json.loads(line) for line in data.splitlines()]

    def test_sofortiger_wechsel(self):
        for f in self.frames:
            self.assertEqual(f['transition'], 0)

    def test_jede_zone_einmal(self):
        self.assertEqual(len(self.frames), 8)
        self.assertEqual(len({f['id'] for f in self.frames}), 8)
        for f in self.frames:
            self.assertEqual(f['segments'], list(range(50)))
            self.assertEqual(len(f['sequence']), 50)
            self.assertEqual((f['type'], f['enable'], f['custom']), ('static', 1, 1))

    def test_rot_mit_schwarzem_rest(self):
        for step, f in enumerate(self.frames[:5], 1):
            self.assertEqual(f['brightness'], 50)
            self.assertEqual(f['sequence'], [[0, 100, 100]] * (10*step) +
                             [[0, 0, 0]] * (50-10*step))

    def test_gelb_gruen_und_getrennte_randlaempchen(self):
        for f, h in zip(self.frames[5:7], (53, 130)):
            self.assertEqual(f['sequence'], [[h, 100, 100]] * 50)
        self.assertEqual(self.frames[7]['sequence'],
                         [[359, 100, 100]] + [[0, 0, 0]] * 48 + [[359, 100, 100]])
