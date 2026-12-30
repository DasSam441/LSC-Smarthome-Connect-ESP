"""Prüft die Feldauswahl der WLAN-Übergabe, ohne TLS oder eine Leiste zu benötigen."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SOURCE = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN" / "ApProtokoll.h"

STUBS = r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct cJSON { char *valuestring; };
static char pw[65];
static cJSON obj{pw};
static std::vector<std::string> felder;
static bool formatieren = true;
static cJSON *cJSON_CreateObject() { felder.clear(); return &obj; }
static cJSON *cJSON_AddStringToObject(cJSON *, const char *name, const char *wert) {
    felder.push_back(name);
    if (!strcmp(name, "passwd")) {
        assert(!strcmp(wert, "beispiel passwort"));
        strcpy(pw, wert);
    } else {
        assert(!strcmp(name, "ssid") && !strcmp(wert, "Beispiel WLAN"));
    }
    return &obj;
}
static cJSON *cJSON_GetObjectItemCaseSensitive(cJSON *, const char *name) {
    return !strcmp(name, "passwd") ? &obj : nullptr;
}
static bool cJSON_PrintPreallocated(cJSON*, char *ziel, size_t, bool) {
    assert(felder == std::vector<std::string>({"ssid","passwd"}));
    strcpy(ziel, "fertig");
    return formatieren;
}
static void cJSON_Delete(cJSON *) {
    for (char c : pw) assert(c == 0);
}
static void clearMem(char *s, size_t len) { memset(s, 0, len); }
static uint32_t inhalt[] = {0};
static uint32_t nr(uint32_t *p) {return *p;}
constexpr uint32_t setzen = 0x14;
struct Verbindung {
    int anzahl = 0, gelesen = 0;
    bool gesendet = true;
    bool senden(uint32_t typ, const char *json) {
        assert(typ == setzen && !strcmp(json, "fertig"));
        ++anzahl;
        return gesendet;
    }
    bool antwort(uint32_t typ) {assert(typ == setzen); ++gelesen; return true;}
};
static struct {
    void printf(const char *, unsigned, unsigned=0) {}
} Serial;
"""

MAIN = r"""
int main() {
    Verbindung v;
    assert(uebergeben(v, "Beispiel WLAN", "beispiel passwort"));
    assert(v.anzahl == 1 && v.gelesen == 1);
    v.gesendet = false;
    assert(!uebergeben(v, "Beispiel WLAN", "beispiel passwort"));
    assert(v.anzahl == 2 && v.gelesen == 1);
    formatieren = false;
    assert(!uebergeben(v, "Beispiel WLAN", "beispiel passwort"));
    assert(v.anzahl == 2 && v.gelesen == 1);
}
"""


class UebergabeTest(unittest.TestCase):
    def test_nur_wlan_name_und_passwort(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17-Compiler fehlt")
        source = SOURCE.read_text()
        body = source[source.index("inline bool uebergeben("):source.index("} // namespace LokalAP")]
        with tempfile.TemporaryDirectory() as work:
            sketch = Path(work) / "probe.cpp"
            exe = Path(work) / "probe"
            sketch.write_text(STUBS + body + MAIN)
            subprocess.run([compiler, "-std=c++17", str(sketch), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True, timeout=5)
