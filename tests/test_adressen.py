"""Prüft die echte Übernahmefunktion mit isoliertem Speicher und Testadressen."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

FW = Path(__file__).resolve().parents[1] / 'firmware' / 'LeisteWLAN'


def teil(name, anfang, ende):
    s = (FW / name).read_text()
    i = s.index(anfang)
    return s[i:s.index(ende, i)]


class Adresswechsel(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ fehlt')
    def test_uebernahme(self):
        src = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
struct Text:std::string {
  Text(std::string s):std::string(s){}
  void toCharArray(char *p, size_t n)const{assert(size()<n);strcpy(p,c_str());}
};
struct IPAddress {
  uint32_t n=0;
  IPAddress(uint32_t x=0):n(x){}
  bool operator!=(IPAddress b)const{return n!=b.n;}
  Text toString()const{return std::string("192.0.2.")+std::to_string(n);}
};
constexpr int plaetze=3, Tuya35=1, Tuya34=2, Tapo=3, Shelly=5, Schalter=0;
struct Geraet {char ip[16]{},geheim[65]{};int typ=0,art=1,kanal=0;};
struct Liste {Geraet g[plaetze];} liste,flash;
struct Zustand {bool bestaetigt=false;} zuletzt[plaetze];
struct Aktion {};
struct Bindung {char kennung[2]{};} tapo;
bool doppelt=false,manuell=false,zielGesetzt=false,zugriff=true,schreiben=true;
int slot=0,aufgerufen=0,gesichert=0,ids=0;
uint32_t treffer=0,revision=1,standRev=1;
char key[17]{};
IPAddress ziel;
bool lokal(IPAddress ip){return ip.n>0&&ip.n<255;}
bool hole(int i,Geraet& d){d=liste.g[i];return d.typ!=0;}
void clearMem(char *s,size_t n){memset(s,0,n);}
bool bedienen(Geraet d,Aktion,Zustand &z){
  assert(IPAddress(treffer).toString()==d.ip);
  ++aufgerufen;return z.bestaetigt=zugriff;
}
bool speichern(const char*,const Liste* neu,size_t){
  if(!schreiben)return false;
  flash=*neu;++gesichert;return true;
}
namespace LeistenSpeicher {
  bool sichern(){
    if(!schreiben)return false;
    ziel.toString().toCharArray(flash.g[0].ip,16);++gesichert;return true;
  }
  void laden(){liste.g[0]=flash.g[0];}
}
namespace LSC {
  struct Lampe {int version=Tuya35;char id[2]{};};
  std::vector<Lampe> lampen(1);
  std::string lernAdresse;
  bool idSichern(int id,const char *ip,const char*){
    assert(id==0&&strcmp(ip,flash.g[id].ip)==0);++ids;return true;
  }
}
''' + teil('WebZentrale.h', 'static bool blockiert(', 'static void aendern(') + \
            teil('Adresspflege.h', 'enum Ergebnis', 'static Ergebnis') + \
            teil('Adresspflege.h', 'inline Ergebnis pruefen(', 'inline bool frei(') + r'''
int main(){
  liste.g[0].typ=Tuya35;liste.g[1].typ=Tapo;
  strcpy(liste.g[0].ip,"192.0.2.10");strcpy(liste.g[1].ip,"192.0.2.11");
  flash=liste;
  assert(pruefen()==Fehlt);
  doppelt=true;treffer=12;assert(pruefen()==Konflikt);
  doppelt=false;treffer=11;assert(pruefen()==Konflikt);
  treffer=256;assert(pruefen()==Fehler);
  treffer=12;standRev=0;assert(pruefen()==Fehler);standRev=1;
  LSC::lampen[0].version=Tuya34;assert(pruefen()==Konflikt);
  LSC::lampen[0].version=Tuya35;
  assert(!gesichert&&!aufgerufen&&!ids);
  for(slot=0;slot<2;slot++){
    tapo.kennung[0]=slot?'T':0;
    const auto alt=flash;const auto rev=revision;int n=aufgerufen,vorher=ids;
    treffer=10+slot;
    assert(pruefen()==Gemeldet&&aufgerufen==n);
    treffer=80+slot;zugriff=false;
    assert(pruefen()==Fehler&&aufgerufen==n+1);
    zugriff=true;schreiben=false;assert(pruefen()==Fehler);
    assert(revision==rev&&gesichert==slot);
    assert(!strcmp(alt.g[slot].ip,flash.g[slot].ip));
    assert(!strcmp(alt.g[slot].ip,liste.g[slot].ip));
    schreiben=true;assert(pruefen()==Geaendert);
    assert(gesichert==slot+1&&ids==vorher+(slot==0)&&revision==rev+1);
    assert(IPAddress(treffer).toString()==flash.g[slot].ip);
    assert(IPAddress(treffer).toString()==liste.g[slot].ip);
    assert(!strcmp(alt.g[1-slot].ip,flash.g[1-slot].ip));
    assert(zuletzt[slot].bestaetigt);
    n=aufgerufen;assert(pruefen()==Gemeldet&&aufgerufen==n);
    manuell=true;assert(pruefen()==Geprueft&&aufgerufen==n+1);
    assert(revision==rev+1&&gesichert==slot+1);
    manuell=false;
  }
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / 'adressen'
            subprocess.run(['c++', '-std=c++17', '-Wall', '-Werror', '-x', 'c++', '-',
                            '-o', str(out)], input=src, text=True, check=True)
            subprocess.run([str(out)], timeout=5, check=True)

