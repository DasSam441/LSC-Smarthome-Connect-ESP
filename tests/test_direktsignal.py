"""Prüft die echte Empfangsschleife mit gezielt verspäteten Rückmeldungen."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

FW = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN"

TEST = r'''
#include <cassert>
#include <cstdint>
#include <deque>
#include <string>
using String=std::string;
static uint32_t uhr=0;
uint32_t millis(){return uhr;}
struct Aktion {int h;};
struct Zustand {int h=-1;};
enum {LichtRGB=1};
struct Geraet {int art=0;};
static Zustand zuletzt[2];
bool passt(const Zustand &z,const Aktion &a){return z.h==a.h;}
bool tuyaStatus(const String &msg,const Geraet&,Zustand &z){
  z.h=std::stoi(msg);return true;
}
struct Quelle {
  std::deque<int> eingang;
  int anfragen=0,pings=0;
  String wert="130";
  int nextEvent(){
    if(eingang.empty())return 0;
    int n=eingang.front();eingang.pop_front();return n;
  }
  String lastJson(){return wert;}
  bool sendQuery(){++anfragen;return true;}
  bool sendHeartbeat(){++pings;return true;}
} quelle;
struct Kanal{
  bool direkt=false;
  Quelle* client=&quelle;
  uint32_t letzteAntwort=0;
  void trennen(){client=nullptr;direkt=false;}
} kanal35;
''' + (FW / "Direktsignal.h").read_text().split("namespace Zuhause::Direkt {")[1].split("inline int versenden(")[0] + r'''
inline void pruefen(){
''' + (FW / "Direktsignal.h").read_text().split("inline void pruefen(){")[1].split("inline void status(")[0] + r'''
int main(){
  bereit(0);
  phase=Phase::Gesendet;nummer=1;wunsch.h=30;ausstehend=1;
  uhr=10;pruefen();assert(!quelle.anfragen);
  uhr=46;pruefen();assert(quelle.anfragen==1 && abfrage==1);
  // Zweiter Auftrag, während die Antwort auf den ersten noch unterwegs ist.
  nummer=2;gesendet=47;versuche=0;wunsch.h=130;ausstehend++;
  quelle.eingang={13,16};uhr=51;pruefen();
  assert(phase==Phase::Gesendet && zuletzt[0].h==-1 && quittungMs==-1);
  quelle.eingang={13};quelle.wert="30";uhr=58;pruefen();
  assert(quittungMs==11 && phase==Phase::Gesendet);
  quelle.wert="130";quelle.eingang={8};uhr=61;pruefen();
  assert(phase==Phase::Bestaetigt && zuletzt[0].h==130 && bestaetigtMs==14);
  uhr=7063;pruefen();assert(quelle.pings==1);
  quelle.eingang={9};uhr=7080;pruefen();assert(!pingZeit);
  // Einzelne Abschnitte quittiert die Leiste nur auf Transportebene.
  uhr=7200;nummer=3;gesendet=uhr;phase=Phase::Gesendet;abschnitte=true;
  ausstehend=2;quittungMs=bestaetigtMs=-1;
  int alteFragen=quelle.anfragen;
  quelle.eingang={13,8};uhr+=200;pruefen();
  assert(phase==Phase::Gesendet&&quelle.anfragen==alteFragen);
  quelle.eingang={13};uhr+=50;pruefen();
  assert(phase==Phase::Quittiert&&quittungMs==250&&bestaetigtMs==-1);
  uhr=8000;nummer=4;gesendet=uhr;phase=Phase::Gesendet;abschnitte=false;
  uhr+=3300;pruefen();assert(phase==Phase::Fehler && !kanal35.client);
}
'''


class DirektTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "C++ fehlt")
    def test_veraltete_antwort_quittung_und_timeout(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "direkt"
            subprocess.run(["c++", "-std=c++17", "-x", "c++", "-", "-o", str(out)],
                           input=TEST, text=True, timeout=30, check=True)
            subprocess.run([str(out)], check=True, timeout=5)
