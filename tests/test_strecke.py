"""Prüft die Datenübernahme und den Dialog mit rein synthetischen Testdaten."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / "firmware" / "LeisteWLAN"


class StreckenTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "C++ fehlt")
    def test_rollen_uebernahme_und_neustart(self):
        src = (FW / "Geraete.h").read_text()
        declaration = src[src.index("constexpr int plaetze"):src.index("static Liste liste;")]
        test = r'''
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
using esp_err_t=int;
enum {ESP_OK=0,ESP_ERR_NVS_NOT_FOUND=1};
struct cJSON { int rolle; };
static bool feld(const cJSON *j,const char*){return j!=nullptr;}
static int zahl(const cJSON* j,const char*){return j->rolle;}
static unsigned char flash[3000]{};
bool lesen(const char*,void *p,size_t n){std::memcpy(p,flash,n);return true;}
''' + declaration + r'''
int main(){
 Liste leer{};
 assert(rollenLaden(leer,ESP_ERR_NVS_NOT_FOUND,0));
 assert(leer.rolle[0]==Startampel && leer.rolle[1]==Reserve);
 Liste alt{};
 alt.version=1;
 alt.g[1].typ=Tuya35;
 alt.g[1].favorit=1;
 std::strcpy(alt.g[1].name,"Test");
 std::memset(alt.g[1].geheim,'x',16);
 std::memcpy(flash,&alt,altGroesse);
 Liste l{};
 assert(rollenLaden(l,ESP_OK,altGroesse));
 assert(l.version==2 && l.rolle[0]==Startampel && l.rolle[1]==Reserve);
 assert(!std::memcmp(alt.g,l.g,sizeof(l.g)));
 assert(flash[0]==1);
 cJSON sektor{Sektor2},falsch{5};
 assert(setzeRolle(l,1,&sektor));
 assert(!setzeRolle(l,1,&falsch));
 assert(setzeRolle(l,1,nullptr));
 assert(l.rolle[1]==Sektor2);
 std::memcpy(flash,&l,sizeof(l));
 Liste neu{};
 assert(rollenLaden(neu,ESP_OK,sizeof(l)));
 assert(neu.rolle[1]==Sektor2 && neu.rolle[0]==Startampel);
 assert(!std::memcmp(alt.g,neu.g,sizeof(alt.g)));
 assert(!rollenLaden(neu,ESP_OK,sizeof(l)-1));
 flash[sizeof(l)-1]=255;
 assert(!rollenLaden(neu,ESP_OK,sizeof(l)));
}
'''
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "rollentest"
            subprocess.run(["c++", "-std=c++17", "-x", "c++", "-", "-o", str(path)],
                           input=test, text=True, timeout=30, check=True)
            subprocess.run([str(path)], check=True, timeout=5)

    def test_lsc_adresse_kommt_vom_c5(self):
        src = (FW / "LSCImport.h").read_text()
        net = (FW / "LSCNetz.h").read_text()
        web = (ROOT / "web/app.js").read_text()
        self.assertIn("appPort.begin(7000)", net)
        self.assertIn("geraetePort.begin(6667)", net)
        self.assertIn("empfangePort(appPort)", net)
        self.assertIn("empfangePort(geraetePort)", net)
        self.assertIn("strcmp(d.id,id)", net)
        self.assertIn("d.mehrdeutig=true", net)
        save = src.split("inline void importieren(", 1)[1].split("static int suchSlot", 1)[0]
        self.assertNotIn('text(r,"ip")', save)
        self.assertNotIn('zahl(r,"type")', save)
        self.assertIn("!aus.erkannt||aus.mehrdeutig", save)
        self.assertIn("feldKopie(d.ip,sizeof(d.ip),aus.ip)", save)
        self.assertIn("typ=aus.version", save)
        self.assertLess(save.index("bool bestaetigt=bedienen"), save.index('speichern("liste"'))
        ui = web.split("async function selectLSC(", 1)[1].split("function imports()", 1)[0]
        self.assertNotIn('name="ip"', ui)
        self.assertNotIn("fields.ip", ui)
        self.assertIn("invoke(c,'lscFind'", ui)
        self.assertIn("api('lscLocate'", ui)
        self.assertIn("api('lscLocated'", ui)

    def test_benutzercode_nur_im_importdialog(self):
        src = (FW / "LSCImport.h").read_text()
        api = src.split("inline void api(", 1)[1]
        self.assertLess(api.index("ueberAP()"), api.index('op=="lscCode"'))
        self.assertLess(api.index("web.client().localIP()!=WiFi.localIP()"), api.index("codeDialog(r)"))
        start = src.split("inline void starten(", 1)[1].split("inline void poll()", 1)[0]
        self.assertLess(start.index("merken(benutzer)"), start.index("Freigabe::https"))
        self.assertNotIn("codeKey", src.split("inline bool ende()", 1)[1].split("inline void tick", 1)[0])
        self.assertIn("speichern(codeKey,tmp,sizeof tmp)", src)
        self.assertIn("nvs_erase_key(h,codeKey)", src)
        self.assertNotIn("lscIdent", (FW / "WebZentrale.h").read_text())

    def test_berechtigung_und_keine_schluesselausgabe(self):
        src = (FW / "LSCImport.h").read_text()
        for op in ("lscStart", "lscStop", "lscPoll", "lscHomes", "lscList", "lscSave"):
            self.assertIn('op=="' + op + '"', src)
        self.assertIn("web.client().remoteIP()!=browser", src)
        self.assertIn("auftrag!=flow", src)
        self.assertNotRegex(src, r"Serial\.|cJSON_AddStringToObject\([^;]*(?:geheim|konto|local_key|terminal|refresh|token)")
        self.assertLess(src.index("bool bestaetigt=bedienen"), src.index('speichern("liste"'))
        self.assertIn("esp_crt_bundle_attach", (FW / "TuyaFreigabe.cpp").read_text())

    @unittest.skipUnless(shutil.which("node"), "Node fehlt")
    def test_qr_raster_und_sektor(self):
        src = (ROOT / "web/app.js").read_text().split("document.addEventListener('click'")[0]
        script = r'''
const assert=require("node:assert/strict");
const document={querySelector(){return {elements:{account:{}},showModal(){this.open=true}}}};
''' + src + r'''
data={devices:[{name:'Start',role:1,id:0,kind:1},{name:'Kurve',role:3,id:1,kind:1}],free:11};
filter="3";
assert.equal(akt().name,"Kurve");
assert.ok(roleField({}).includes('value="3" selected'));
assert.equal(parseImport('name,room,ip,type,kind,role\nLicht,Start,10.0.0.8,wled,rgb,1')[0].d.role,1);
assert.ok(parseImport('name,room,ip,type,kind,role\nLicht,Start,10.0.0.8,wled,rgb,5')[0].err);
let points=[];
const canvas={getContext:()=>({fillRect(...a){points.push(a)}})};
drawQR(canvas,{width:21,pixels:'1'+'0'.repeat(439)+'1'});
assert.deepEqual(points,[[0,0,261,261],[36,36,9,9],[216,216,9,9]]);
assert.throws(()=>drawQR(canvas,{width:21,pixels:'0'}));
assert.ok(imports().includes('LSC mit QR-Code importieren'));
assert.ok(home().includes('LSC mit QR-Code importieren'));
assert.ok(home().includes('LSC einrichten · Schritt für Schritt'));
for(const page of [imports(),help()]){
 assert.ok(page.includes('LSC-Lampe einrichten'));
 assert.equal((page.match(/<li>/g)||[]).length,4);
 for(const step of ['LSC Smart Connect','id1461044590','com.lscsmartconnection.smart',
  'Gerät hinzufügen','Benutzercode','Konto und Sicherheit','QR-Code anzeigen',
  'zweiten Bildschirm','Scanner','Prüfen und speichern'])assert.ok(page.includes(step),step);
}
data.devices=[];data.online=true;
beginLSC();
assert.ok(dlg.innerHTML.includes('class="lscSetup" open'));
assert.ok(dlg.innerHTML.includes('Google Play'));
assert.ok(dlg.innerHTML.includes('App Store'));
beginLSC('DEMO1234');
assert.ok(dlg.innerHTML.includes('Änderung speichern'));
assert.ok(dlg.innerHTML.includes('Code entfernen'));
assert.ok(!dlg.innerHTML.includes('DEMO1234'));
data.viaAP=true;
beginLSC();
assert.ok(!dlg.innerHTML.includes('name="account"'));
assert.ok(dlg.innerHTML.includes('Heimnetz'));

})();
'''
        subprocess.run(["node", "-"], input=script, text=True, check=True, timeout=15)


if __name__ == "__main__":
    unittest.main()
