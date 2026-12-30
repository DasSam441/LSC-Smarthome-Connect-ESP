"""Prüft die eingebettete Oberfläche und den Import ohne echte Zugangsdaten."""
from pathlib import Path
import gzip
import re
import shutil
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
FW = ROOT / "firmware" / "LeisteWLAN"


class WebTest(unittest.TestCase):
    def test_flash_inhalt_entspricht_quellen(self):
        src = (FW / "Index.h").read_text()
        for elem, files in [("Startseite", ["index.html"]), ("Skript", ["sjcl.js", "sha1.js", "app.js"])]:
            data = re.search(elem + r"\[\] PROGMEM = \{([^}]*)\}", src)[1]
            blob = bytes(int(x) for x in data.split(","))
            self.assertEqual(gzip.decompress(blob), b";\n".join((WEB / f).read_bytes() for f in files))

    def test_direktzugang(self):
        web = (FW / "WebZentrale.h").read_text()
        js = (WEB / "app.js").read_text()
        self.assertRegex(web, r"WiFi\.softAP\(apName\.c_str\(\),\s*nullptr,")
        self.assertNotRegex(web, r'Set-Cookie|WEB CODE|WEB LOKAL|op=="login"|op=="code"')
        self.assertNotRegex(js, r"""(?i)type=["']password|freigabecode|einmalcode|\.command\b|document\.cookie""")
        self.assertRegex(js, r'<input name="wlanText" type="text"')
        self.assertIn('speichern("apmodus"', web)
        self.assertIn('speichern("liste"', web)

    def test_keine_geheimnisse_im_export(self):
        web = (FW / "WebZentrale.h").read_text()
        ger = (FW / "Geraete.h").read_text()
        for src in (web, ger):
            self.assertNotRegex(src, r'cJSON_AddStringToObject\([^;]*(?:geheim|[Pp]asswor|\.schluessel|[Ss]ecret)')
        self.assertNotIn('op=="backup"', web)

    @unittest.skipUnless(shutil.which("node"), "Node.js fehlt")
    def test_import_und_profile(self):
        script = r"""
const fs=require('fs'),assert=require('node:assert/strict'),vm=require('node:vm');
const env={TextEncoder,Uint32Array,Int32Array,document:{querySelector(){return {}},addEventListener(){}},assert};
vm.createContext(env);
for (const s of ['sjcl','sha1']) vm.runInContext(fs.readFileSync(s+'.js','utf8'),env);
const src=fs.readFileSync('app.js','utf8').split("document.addEventListener('click'")[0];
vm.runInContext(src+String.raw`
data={devices:[],free:12};
const csvIn='name,room,ip,type,kind,channel\n"Licht, hier",Büro,192.168.3.8,wled,rgb,0\nDoppelt,Büro,192.168.3.8,wled,rgb,0';
const a=parseImport(csvIn);
assert.equal(a[0].d.name,'Licht, hier');assert.equal(a[1].err,'Schon vorhanden');
for(const v of ['3.4','3.5']){
 const b=parseImport(JSON.stringify([{name:'Test',ip:'10.0.0.5',version:v,key:'x'.repeat(16)}]));
 assert.equal(b[0].d.type,v==='3.4'?2:1);
}
assert.ok(parseImport('[{"name":"Test","ip":"10.0.0.5","version":"3.5"}]')[0].err);
assert.ok(parseImport('[{"name":"Test","ip":"192.0.2.5","type":"wled"}]')[0].err);
assert.equal(parseImport('name;ip;type;kind;channel\nA;10.0.0.6;shelly;switch;0\nB;10.0.0.6;shelly;switch;1').filter(x=>x.d).length,2);
assert.equal(tapo('test@example.invalid','synthetic').length,64);
assert.equal(rgbHex(240,100),'#0000ff');
assert.equal(rgbHex(0,100),'#ff0000');
const synthetic={
 groups:36,secret:'synthetic',
 plan:{enabled:true,finish:2,interval:250,level:25,mappedOnly:true,map:[1,2,3],key:'synthetic'},
 geometry:{first:3,lengthMm:400,offsetMm:300,totalMm:800,widths:[100,200,100],password:'synthetic'},
 program:{yellow:43,green:128,sector:2,steps:[{h:173,level:42,target:2,ms:201,token:'synthetic'}]}
};
const safe=streckenprofil(synthetic);
assert.ok(!JSON.stringify(safe).includes('synthetic'));
assert.equal(safe.program.steps[0].h,173);
assert.equal(safe.geometry.widths[1],200);
assert.equal(JSON.stringify(streckenprofil(safe)),JSON.stringify(safe));
assert.throws(()=>streckenprofil({...synthetic,groups:'50'}));
assert.throws(()=>streckenprofil({...synthetic,program:{...safe.program,steps:Array(13).fill(safe.program.steps[0])}}));
assert.throws(()=>streckenprofil({...synthetic,plan:{...safe.plan,map:['1',2,3]}}));
assert.throws(()=>streckenprofil({...synthetic,geometry:{...safe.geometry,widths:Array(65).fill(1)}}));
assert.match(farbenWahl(173),/data-hue value="173" selected/);
assert.match(farbenWahl(-1,true),/value="-1" selected/);
assert.match(farbenWahl(130),/value="130" selected/);

})();`,env);
"""
        subprocess.run(["node", "-"], cwd=WEB, input=script, text=True, timeout=15, check=True)
