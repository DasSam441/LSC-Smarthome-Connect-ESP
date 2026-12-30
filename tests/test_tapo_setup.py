"""Einrichtung einer Tapo L920-5. Tests mit fiktiven Daten."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
FW=ROOT/'firmware'/'LeisteWLAN'
SRC=(FW/'TapoNetz.h').read_text()

class TapoEinrichtung(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ fehlt')
    def test_identitaet_und_werkszustand(self):
        cpp=r'''
#include <cassert>
#include <cstring>
#include <strings.h>
#include <string>
#include <cstdint>
struct String : std::string {
  using std::string::string;
  bool startsWith(const char* x)const{return rfind(x,0)==0;}
};
'''+SRC[SRC.index('struct Leiste {'):SRC.index('inline bool erkennen(')]+SRC[SRC.index('inline bool identisch('):SRC.index('inline bool vorpruefen(')]+r'''
int main(){
 assert(passend("Tapo_Light Strip_Ab12"));
 assert(!passend("Tapo_Light Strip_123"));
 assert(!passend("Tapo_Light Strip_FFXX"));
 assert(!passend("Tapo_Bulb_1234"));
 Leiste a{};
 strcpy(a.modell,"L920-5(EU)");strcpy(a.kennung,"demo");strcpy(a.mac,"MAC1");
 strcpy(a.verfahren,"KLAP");a.version=2;a.werk=1;a.port=80;
 assert(werk(a));Leiste b=a;assert(identisch(a,b));
 b.werk=0;assert(!werk(b));
 b=a;b.version=1;assert(!werk(b));
 b=a;b.port=443;assert(!werk(b));
 b=a;strcpy(b.modell,"L920-50");assert(!werk(b)&&!identisch(a,b));
 b=a;b.kennung[0]=0;assert(!werk(b)&&!identisch(a,b));
 b=a;strcpy(b.mac,"MAC2");assert(!identisch(a,b));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)/'test'
            subprocess.run(['c++','-std=c++17','-Wall','-Werror','-x','c++','-','-o',str(out)],
                           input=cpp,text=True,timeout=25,check=True)
            subprocess.run([str(out)],check=True,timeout=5)

    def test_erhalt_der_anmeldung(self):
        send=SRC[SRC.index('inline void uebergabe('):SRC.index('inline void abschliessen(')]
        self.assertLess(send.index('speichern(eintrag'),send.index('ruf(c,"set_qs_info"'))
        self.assertEqual(send.count('ruf(c,"set_qs_info"'),1)
        close=SRC[SRC.index('inline void abschliessen('):SRC.index('inline void pruefen(')]
        self.assertLess(close.index('offen.kennung,offen.mac'),close.index('bedienen(d,Aktion{}'))
        self.assertLess(close.index('bedienen(d,Aktion{}'),close.index('speichern("liste"'))
        self.assertLess(close.index('speichern("liste"'),close.index('entfernen()'))
        self.assertNotIn('uebergabe(',close)
        self.assertNotIn('Serial.',SRC)
        self.assertNotIn('WlanProfil::neu(',SRC)

    def test_nur_heimnetz_mit_bestaetigung(self):
        api=SRC[SRC.index('inline void api('):]
        for x in ('ueberAP()', 'web.client().localIP()!=WiFi.localIP()', 'zahl(r,"rev")!=int(revision)',
                  'cJSON_IsTrue(feld(r,"confirmed"))','!werk(modell)','!auth','!sichtbar'):
            self.assertIn(x,api)
        self.assertNotRegex(api,r'cJSON_AddStringToObject\([^;]*(?:geheim|authHex|kennung|passwort|\.mac)')
        self.assertNotIn('text(r,"ip")',api)
        self.assertNotIn('text(r,"password")',api)
        flow=SRC[SRC.index('inline void pruefen('):SRC.index('inline void tick(')]
        self.assertLess(flow.index('identisch(erwartet,modell)'),flow.index('uebergabe(client,heim)'))
        self.assertIn('WiFi.begin(heim.ssid,heim.passwort)',flow)
        self.assertNotIn('WIFI_OFF',flow)

    @unittest.skipUnless(shutil.which('node'), 'Node fehlt')
    def test_gebundenes_profil_ohne_neue_eingaben(self):
        js=(ROOT/'web/app.js').read_text().split("document.addEventListener('click'")[0]
        script='''const assert=require("node:assert/strict");
const document={querySelector(){return {}}};
'''+js+r'''
data={devices:[{type:3,id:1,kind:1,ip:'192.168.10.1',name:'Leiste',role:0,tapoBound:true}]};
let saved;
save=async rows=>{saved=rows[0]};
const f={dataset:{id:'1'},elements:{type:{value:'3'},kind:{value:'1'},
 name:{value:'Kurve'},role:{value:'2'},room:{value:'Test'},favorite:{checked:false}}};
saveEditor(f).then(()=>{
 assert.equal(saved.ip,'192.168.10.1');
 assert.equal(saved.role,2);assert.equal(saved.secret,'');
 assert.equal(saved.name,'Kurve');
}).catch(e=>{console.error(e);process.exitCode=1});
})();'''
        subprocess.run(['node','-'],input=script,text=True,timeout=15,check=True)

