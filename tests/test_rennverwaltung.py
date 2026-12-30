"""Herstellerunabhängiger Ablauf, Zuschnitt, Mehrfachsteuerung und Sektoren."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / 'firmware' / 'LeisteWLAN'


class Rennverwaltung(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ fehlt')
    def test_profile_und_ausgabe(self):
        src = r'''
#include "Rennplan.h"
#include <cassert>
using namespace Rennplan;
int main(){
  Profil a{},b{};
  for(auto p:{&a,&b}){
    auto &v=p->plan;
    v.gesamt=p==&a?36:50;v.sichtbar=p==&a?20:50;v.aktiv=1;
    for(int i=0;i<v.sichtbar;i++)v.feld[i]=1+i*5/v.sichtbar;
    assert(p->gueltig());
  }
  Ablauf x,y;
  const uint32_t t=0xffffff00;
  x.signal(a,Ereignis::Rot,t,true);
  y.signal(b,Ereignis::Rot,t,true);
  for(unsigned i=1;i<=5;i++){
    x.weiter(a,t+400*(i-1));y.weiter(b,t+400*(i-1));
    assert(x.bild(a).maske==Abschnitte::alle(4*i));
    assert(y.bild(b).maske==Abschnitte::alle(10*i));
  }
  for(unsigned i=0;i<4;i++){
    a.plan.ende=i;x.signal(a,Ereignis::Rot,t,true);
    x.weiter(a,t+2000);
    assert(x.phase==((i==1||i==2)?Bild::Rot:Bild::Gelb));
    x.weiter(a,t+3300);
    assert(x.phase==(i>=2?Bild::Aus:Bild::Gruen));
  }
  for(auto p:{&a,&b}){
    p->plan.ende=GelbGruen;
    unsigned nr=0;
    vorschau(*p,[&](uint32_t zeit,Ablauf l,Bilddaten bild){
      assert(zeit==(nr<6?400*nr:3300));
      assert(l.phase==(nr<5?Bild::Rot:nr==5?Bild::Gelb:Bild::Gruen));
      assert(bild.maske==Abschnitte::alle((nr<5?nr+1:5)*p->plan.sichtbar/5));
      ++nr;
    });
    assert(nr==7);
  }
  b.anfang=1;assert(!b.gueltig());
  b.anfang=0;b.laenge=5000;b.einzeln=1;
  for(unsigned i=0;i<50;i++)b.breite[i]=100;
  assert(b.gueltig());b.breite[0]=50;assert(!b.gueltig());
  b.breite[1]=150;assert(b.gueltig());
  b.versatz=3000;assert(!b.gueltig());b.strecke=7999;assert(!b.gueltig());
  b.strecke=8000;assert(b.gueltig());
  for(int i=0;i<50;++i)b.plan.feld[i]=3;
  assert(!b.bereich(1)&&b.bereich(3)==Abschnitte::alle(50)&&b.gueltig());
  x.signal(b,Ereignis::Rot,t);assert(x.bild(b).art==Ausgabe::Aus);
  x.weiter(b,t+800);assert(x.bild(b).art==Ausgabe::Farbe);
  assert(!x.probe&&x.wartet);
  x.weiter(b,t+20000);assert(x.phase==Bild::Rot);
  a.anfang=16;a.anzahl=3;a.plan.ende=GelbGruen;
  a.schritt[0]={220,250,6,70};a.schritt[1]={-1,200,0,50};a.schritt[2]={100,300,5,20};
  assert(a.gueltig()&&a.rotDauer()==750);
  x.signal(a,Ereignis::Rot,t,true);
  assert(x.bild(a).maske==(uint64_t(15)<<16)&&x.bild(a).farbe==220&&x.bild(a).hell==70);
  assert(!x.weiter(a,t+249)&&x.weiter(a,t+250)&&x.bild(a).art==Ausgabe::Aus);
  assert(x.weiter(a,t+450)&&x.bild(a).hell==20);
  assert(x.weiter(a,t+750)&&x.phase==Bild::Gelb);
  assert(x.weiter(a,t+2050)&&x.phase==Bild::Gruen);
  const unsigned zeiten[]={0,250,450,750,2050};
  unsigned index=0;
  vorschau(a,[&](uint32_t ms,Ablauf,Bilddaten bild){
    assert(index<5&&ms==zeiten[index]);
    if(index==0)assert(bild.maske==(uint64_t(15)<<16));
    assert((bild.art==Ausgabe::Aus)==(index==1));
    ++index;
  });
  assert(index==5);
  a.schritt[2].dauer=99;assert(!a.gueltig());a.schritt[2].dauer=100;
  a.anzahl=13;assert(!a.gueltig());
  a.anzahl=0;a.anfang=17;assert(!a.gueltig());
  assert(trifft(1,0,0,false,Ereignis::Rot));
  assert(!trifft(0,0,1,false,Ereignis::Rot));
  assert(!trifft(2,0,1,true,Ereignis::Gelb));
  assert(trifft(2,0,1,false,Ereignis::Gelb));
  assert(!trifft(2,0,2,false,Ereignis::Gelb));
  assert(trifft(2,1,2,false,Ereignis::Gelb));
  assert(!trifft(3,1,2,false,Ereignis::Gelb));
  assert(!trifft(2,1,0,false,Ereignis::Gelb));
  assert(!trifft(1,1,1,false,Ereignis::Gruen));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)/'ablauf'
            subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', '-I', str(FW),
                            '-x', 'c++', '-', '-o', str(out)], text=True,
                           input='#include <initializer_list>\n'+src, check=True)
            subprocess.run([str(out)], check=True, timeout=5)

    @unittest.skipUnless(shutil.which('node'), 'Node fehlt')
    def test_ausdehnung(self):
        js = (ROOT / 'web/app.js').read_text()
        script = js[js.index('function verteilen('):js.index('function farbenWahl(')] + r'''
const assert=require('node:assert/strict');
assert.deepEqual(nachLaenge(breiten(5000,50)),verteilen(50));
assert.deepEqual(nachLaenge(breiten(3000,20)),verteilen(20));
assert.deepEqual(nachLaenge([50,150,200,200,200,150,50]),[1,1,2,3,4,5,5]);
assert.deepEqual(nachLaenge(breiten(3000,30),0,8000).concat(nachLaenge(breiten(5000,50),3000,8000)),verteilen(80));
assert.equal(teileText([1,1,3,1],1,21),'21–22, 24');
assert.equal(breiten(3011,20).reduce((a,b)=>a+b),3011);
'''
        subprocess.run(['node', '-'], text=True, input=script, check=True, timeout=10)

    def test_unabhaengig_vom_hersteller(self):
        for name in ('Rennplan.h', 'Startampel.h', 'Streckensignal.h'):
            self.assertNotRegex((FW / name).read_text(), 'Tuya|Wled|Tapo|Shelly|Lynk')

