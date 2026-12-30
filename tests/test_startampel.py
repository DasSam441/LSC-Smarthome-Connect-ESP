"""Prüft die auf dem C5 verwendete Auswahl, Rennphasen und Browser-Zuordnung."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
FW=ROOT/'firmware'/'LeisteWLAN'


class Startampel(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ fehlt')
    def test_rote_felder_und_freigabe(self):
        src=r'''
#include "Rennplan.h"
#include <cassert>
#include <cstring>
using namespace Startfolge;
int main(){
  Rennplan::Profil profil{};auto &p=profil.plan;
  p.gesamt=36;p.sichtbar=20;p.aktiv=1;p.id=0;
  assert(!p.gueltig());
  for(unsigned i=0;i<20;i++)p.feld[i]=1+i/4;
  assert(p.gueltig()&&p.stufen()==5);
  for(unsigned i=1;i<=5;i++)assert(p.bis(i)==Abschnitte::alle(4*i));
  uint8_t hintergrund[Abschnitte::puffer]{};
  const auto frei=Abschnitte::alle(p.sichtbar)&~p.bis(1);
  assert(Abschnitte::auswahl(hintergrund,p.gesamt,frei,0,100,0)==28);
  assert(hintergrund[3]==36&&hintergrund[4]==2&&hintergrund[11]==0x90);
  for(unsigned i=0;i<16;++i)assert(hintergrund[12+i]==5+i);
  for(unsigned i=5;i<=10;++i)assert(!hintergrund[i]);
  Rennplan::Ablauf l;
  const uint32_t start=0xffffff00;
  for(unsigned mode=0;mode<=3;mode++){
    p.ende=mode;
    l.signal(profil,Rennplan::Ereignis::Rot,start,false);
    assert(l.schritt==1&&l.wartet);
    for(unsigned i=1;i<=4;i++){
      assert(!l.weiter(profil,start+400*i-1));
      assert(l.weiter(profil,start+400*i)&&l.schritt==i+1);
    }
    assert(!l.weiter(profil,start+35000)&&l.phase==Bild::Rot);
    l.signal(profil,Rennplan::Ereignis::Gelb,0);
    assert(l.phase==((mode==1||mode==2)?Bild::Rot:Bild::Gelb));
    assert(!l.weiter(profil,start+65000));
    l.signal(profil,Rennplan::Ereignis::Gruen,0);
    assert(!l.wartet&&l.phase==(mode>=2?Bild::Aus:Bild::Gruen));
    assert(!l.weiter(profil,start+76000));
    l.signal(profil,Rennplan::Ereignis::Gelb,0);assert(l.phase==Bild::Gelb);
    l.signal(profil,Rennplan::Ereignis::Gruen,0);assert(l.phase==Bild::Gruen);
    l.signal(profil,Rennplan::Ereignis::Rot,0,true);
    assert(l.weiter(profil,1600)&&l.schritt==5);
    l.weiter(profil,2000);
    assert(l.phase==((mode==1||mode==2)?Bild::Rot:Bild::Gelb));
    assert(l.weiter(profil,3300)&&!l.wartet);
    assert(l.phase==(mode>=2?Bild::Aus:Bild::Gruen));
    l.signal(profil,Rennplan::Ereignis::Rot,0,false);l.signal(profil,Rennplan::Ereignis::Gruen,0);
    assert(!l.weiter(profil,1000)&&!l.wartet);
  }
  p.takt=0;assert(p.gueltig());l.signal(profil,Rennplan::Ereignis::Rot,0,false);assert(l.schritt==5);
  p.takt=99;assert(!p.gueltig());p.takt=401;assert(!p.gueltig());
  p.takt=200;p.feld[20]=1;assert(!p.gueltig());
  memset(p.feld,0,sizeof p.feld);
  p.feld[0]=p.feld[19]=1;p.feld[8]=3;
  assert(!p.gueltig());p.feld[8]=2;
  assert(p.gueltig());
  uint8_t bytes[Abschnitte::puffer]{};
  assert(Abschnitte::auswahl(bytes,36,p.bis(1),0,100,50)==14);
  assert(bytes[11]==0x82&&bytes[12]==1&&bytes[13]==20);
  assert(Abschnitte::auswahl(bytes,36,p.bis(2),0,100,50)==15);
  assert(bytes[12]==1&&bytes[13]==9&&bytes[14]==20);
  p.gesamt=p.sichtbar=64;p.feld[63]=2;
  assert(p.gueltig()&&Abschnitte::auswahl(bytes,64,p.bis(2),0,100,50)==16&&bytes[15]==64);
  assert(!Abschnitte::auswahl(bytes,36,p.bis(2),0,100,50));
  p.ende=4;assert(!p.gueltig());
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)/'ampel'
            subprocess.run(['c++','-std=c++17','-Wall','-Werror','-I',str(FW),
                            '-x','c++','-','-o',str(out)],input=src,text=True,check=True)
            subprocess.run([str(out)],check=True,timeout=5)

    @unittest.skipUnless(shutil.which('node'), 'Node fehlt')
    def test_felder_verteilen(self):
        src=(ROOT/'web/app.js').read_text()
        script='const assert=require("node:assert/strict");\n'+src[src.index('function verteilen('):src.index('async function startDialog(')]+r'''
assert.deepEqual(verteilen(20),[1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5]);
assert.equal(teileText(verteilen(20),3),'9–12');
assert.equal(teileText([1,0,3,1,1],1),'1, 4–5');
for(let n=1;n<=64;n++){
  const m=verteilen(n);
  assert.equal(m.length,n);
  assert.equal(new Set(m).size,Math.min(n,5));
  assert.equal(m[0],1);
  assert.equal(m[n-1],Math.min(n,5));
}
'''
        subprocess.run(['node','-'],input=script,text=True,check=True,timeout=10)
