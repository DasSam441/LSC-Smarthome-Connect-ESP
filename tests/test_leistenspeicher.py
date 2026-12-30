"""Testet das echte Profilformat mit synthetischen Daten und einem flüchtigen NVS."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN"
PROGRAM = r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
using nvs_handle_t = int;
using esp_err_t = int;
constexpr int ESP_OK=0, NVS_READONLY=1, NVS_READWRITE=2, ESP_ERR_NVS_NOT_FOUND=3;
static std::vector<char> blob;
static int writes;
static bool fail;
int nvs_open(const char* area, int, int* handle) {
  assert(!strcmp(area,"lsc-c5")); *handle=1; return 0;
}
void nvs_close(int) {}
int nvs_get_blob(int,const char* name,void* out,size_t* n) {
  assert(!strcmp(name,"leiste"));
  if(blob.empty() || *n<blob.size()) return ESP_ERR_NVS_NOT_FOUND;
  *n=blob.size(); memcpy(out,blob.data(),*n); return 0;
}
int nvs_set_blob(int,const char* name,const void* in,size_t n) {
  assert(!strcmp(name,"leiste"));
  if(fail)return 1;
  auto p=static_cast<const char*>(in); blob.assign(p,p+n); ++writes; return 0;
}
int nvs_commit(int) {return 0;}
int nvs_erase_key(int,const char* name) {assert(!strcmp(name,"leiste")); blob.clear(); return 0;}
struct IPAddress {
  uint8_t bytes[4];
  IPAddress(uint8_t a=0,uint8_t b=0,uint8_t c=0,uint8_t d=0):bytes{a,b,c,d}{}
  uint8_t operator[](int i) const {return bytes[i];}
} ziel;
bool privatesZiel(const IPAddress& ip) {return ip[0]==10;}
bool zielGesetzt;
char key[17];
void clearMem(char* p,size_t n) {memset(p,0,n);}
struct { std::string SSID(){return "Test";} } WiFi;
struct { void printf(const char*,const char*){} } Serial;
namespace WlanProfil {
struct Profil {char ssid[33];};
enum class Modus{Online,Aus};
Modus modus=Modus::Online;
bool online(){return modus==Modus::Online;}
Profil netz{"Test"};
bool lesen(Profil& p){p=netz;return true;}
void verwerfen(Profil& p){p={};}
}
#include "LeistenSpeicher.h"
int main() {
  using namespace LeistenSpeicher;
  laden(); assert(quelle==Quelle::Leer && !zielGesetzt && !key[0]);
  assert(!sichern() && writes==0);
  ziel=IPAddress(10,0,0,42); zielGesetzt=true; strcpy(key,"0123456789abcdef");
  assert(sichern() && quelle==Quelle::Gesichert && writes==1);
  assert(sichern() && writes==1);
  fail=true; key[0]='X'; assert(!sichern()); fail=false;
  for (int i=0;i<2;++i) {
    trennen(); ziel={}; assert(!zielGesetzt && !key[0]);
    laden(); assert(quelle==Quelle::Flash && zielGesetzt && ziel[3]==42);
    assert(!strcmp(key,"0123456789abcdef") && writes==1);
  }
  WlanProfil::netz={"Fremd"}; laden(); assert(!key[0] && !zielGesetzt);
  WlanProfil::netz={"Test"}; laden(); assert(zielGesetzt);
  blob[0]=0; laden(); assert(!key[0] && !zielGesetzt);
  blob.resize(3); laden(); assert(!key[0] && !zielGesetzt);
  assert(loeschen() && blob.empty()); laden(); assert(quelle==Quelle::Leer);
}
"""


class SpeicherTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "C++17-Compiler fehlt")
    def test_speichern_laden_wechsel_und_loeschen(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "nvs.h").touch()
            exe = Path(tmp) / "pruefung"
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", tmp, "-I", str(SOURCE), "-x", "c++", "-", "-o", str(exe)],
                           input=PROGRAM, text=True, check=True)
            subprocess.run([str(exe)], check=True, timeout=5)
