"""Zeitkritischer Farbwechsel, ohne Netzwerk und ohne echte Zugangsdaten."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / "firmware" / "LeisteWLAN"


class SignalTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "Node fehlt")
    def test_schnelle_klicks(self):
        src = (ROOT / "web/app.js").read_text().split("document.addEventListener('submit'")[0]
        script = r'''
const assert=require("node:assert/strict");
let click;
const stub={setAttribute(){},removeAttribute(){},textContent:''};
const document={querySelector(){return stub},addEventListener(e,fn){if(e==='click')click=fn}};
''' + src + r'''
const light={id:4,role:1,kind:1,on:1,h:240,s:100,v:45};
data={online:true,rev:22,devices:[light]};
paint={h:240,s:100,v:45,white:false};
render=()=>{};
toast=()=>{};
let calls=[], unblock,failures=0;
fail=()=>{failures++};
api=(op,body)=>{
  calls.push({op,...body});
  return new Promise((ok,bad)=>{unblock=success=>success?ok({on:body.action===1?0:1,h:body.h}):bad(Error('fehlende Antwort'))});
};
function press(act){click({target:{closest(){return {dataset:{act}}}}})}
const tick=()=>new Promise(resolve=>setImmediate(resolve));
(async()=>{
 press('preset:0');press('preset:2');press('preset:3');
 assert.equal(calls.length,1);
 unblock(true);await tick();
 assert.deepEqual(calls.map(x=>x.h),[0,130]);
 assert.ok(calls.every(x=>x.op==='set'&&x.rev===22&&x.id===4&&x.v===45));
 unblock(true);await tick();
 assert.equal(light.h,130);assert.equal(busy,false);
 press('read');press('preset:2');press('off');unblock(true);await tick();
 assert.deepEqual(calls.slice(2).map(x=>x.action),[0,1]);
 unblock(true);await tick();assert.equal(light.on,0);
 press('preset:0');press('preset:3');unblock(false);await tick();
 assert.equal(calls.length,5);assert.equal(failures,1);
 assert.equal(light.on,-1);assert.equal(nextSignal,null);assert.equal(busy,false);
 press('preset:5');unblock(true);await tick();
 assert.equal(light.h,240);assert.equal(calls.length,6);
})().catch(err=>{console.error(err);process.exitCode=1});
})();
'''
        subprocess.run(["node", "-"], input=script, text=True, timeout=10, check=True)

    @unittest.skipUnless(shutil.which("c++"), "C++ fehlt")
    def test_tapo_sitzung_nur_fuer_dasselbe_ziel(self):
        src = (FW / "TapoZonen.h").read_text()
        code = r"""
#include <cassert>
#include <cstdint>
#include <memory>
using IPAddress=uint32_t;
struct Transport { Transport(IPAddress,int){} };
struct Geraet {};
uint32_t jetzt=0;
uint32_t millis(){return jetzt;}
namespace TapoNetz {
  struct Client {
    bool aktiv=false;
    void set_transport(Transport*){}
    bool is_ready() const{return aktiv;}
    void reset(){aktiv=false;}
  };
}
unsigned anzahl=0;
bool ok=true;
bool tapoAnmelden(TapoNetz::Client& c,const Geraet&){++anzahl;return c.aktiv=ok;}
""" + src[src.index("struct Verbindung {"):src.index("  bool senden(")] + r"""
};
int main(){
  Verbindung v;
  Geraet d;
  jetzt=0xfffff000u;
  assert(v.verbinden(1,d,10,1)&&anzahl==1);
  jetzt+=80000;
  assert(v.verbinden(1,d,10,1)&&anzahl==1);
  jetzt+=80000;
  assert(v.verbinden(1,d,10,1)&&anzahl==1);
  jetzt+=90000;
  assert(v.verbinden(1,d,10,1)&&anzahl==2);
  assert(v.verbinden(1,d,11,1)&&anzahl==3);
  assert(v.verbinden(2,d,11,1)&&anzahl==4);
  assert(v.verbinden(2,d,11,2)&&anzahl==5);
  v.client.reset();
  assert(v.verbinden(2,d,11,2)&&anzahl==6);
  ok=false;
  assert(!v.verbinden(1,d,10,1)&&anzahl==7);
  assert(!v.netz&&!v.client.is_ready()&&v.platz==-1);
  ok=true;
  assert(v.verbinden(1,d,10,1)&&anzahl==8);
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)/"sitzung"
            subprocess.run(["c++","-std=c++17","-Wall","-Werror","-x","c++","-","-o",str(out)],
                           input=code,text=True,check=True)
            subprocess.run([str(out)],check=True,timeout=5)

    def test_tapo_direktpfad(self):
        src = (FW / "Geraete.h").read_text()
        body = src[src.index("inline bool tapoAuftrag("):src.index("inline bool tapo(const")]
        self.assertIn("setNoDelay(true)", src)
        self.assertEqual(body.count('ruf("set_device_info"'), 1)
        self.assertNotIn("delay(350)", body)
        self.assertIn("if(a.was==Aktion::Lesen)return abfrage();", body)
        self.assertLess(body.index('ruf("set_device_info"'), body.index('if(direkt)return true;'))
        self.assertLess(body.index('if(direkt)return true;'), body.index('if(!abfrage())'))
        self.assertLess(body.index('if(passt(z,a))return true;'), body.index('delay('))

    @unittest.skipUnless(shutil.which("node"), "Node fehlt")
    def test_tapo_quittung_und_zustand(self):
        src = (ROOT / "web/app.js").read_text().split("document.addEventListener('submit'")[0]
        script = r'''
const assert=require("node:assert/strict");
let click;
const stub={setAttribute(){},removeAttribute(){},textContent:''};
const document={querySelector(){return stub},addEventListener(e,fn){if(e==='click')click=fn}};
''' + src + r'''
const light={id:1,role:1,type:3,kind:1,on:1,h:130,s:100,v:50};
data={online:true,rev:11,devices:[light]};
paint={h:130,s:100,v:50,white:false};
let calls=[], delayed, errors=0;
render=()=>{};toast=()=>{};fail=()=>{errors++};
api=(op,body)=>{
  assert.equal(body.id,1);assert.equal(body.fast,true);
  calls.push([op,body.h]);
  if(op==='set')return new Promise(ok=>delayed=()=>ok({ack:true,confirmed:false,ackMs:70,connectMs:8}));
  return Promise.resolve({on:1,h:170,s:100,v:50,white:false});
};
function press(act){click({target:{closest(){return {dataset:{act}}}}})}
const tick=()=>new Promise(resolve=>setImmediate(resolve));
(async()=>{
 press('preset:0');press('preset:2');press('preset:5');
 assert.equal(calls.length,1);
 delayed();await tick();
 assert.deepEqual(calls,[['set',0],['set',240]]);
 delayed();await tick();
 assert.equal(light.h,240);assert.equal(busy,false);
 assert.equal(stub.textContent,'Tapo quittiert · 78 ms');
 assert.equal(calls.length,2);
 press('read');await tick();
 assert.equal(calls.length,3);assert.equal(light.h,170);
 press('off');delayed();await tick();assert.equal(light.on,0);
 assert.equal(errors,0);
})().catch(err=>{console.error(err);process.exitCode=1});
})();
'''
        subprocess.run(["node", "-"], input=script, text=True, timeout=10, check=True)

    def test_keine_pauschale_wartezeit(self):
        src = (FW / "Geraete.h").read_text()
        tuya = src[src.index("template<auto version> bool tuya("):src.index("// Begrenzte lokale Antworten")]
        self.assertEqual(tuya.count("setLightDps("), 1)
        self.assertIn("client->matches(ip,d.geheim)", tuya)
        self.assertNotIn("delay(", tuya[:tuya.index("if(!lesen())return fertig(false);",tuya.index("setLightDps("))])
        self.assertIn("if(passt(z,a))return fertig(true);", tuya[tuya.index("setLightDps("):tuya.index("delay(")])
        self.assertIn("WiFi.setSleep(false)",(FW / "WlanProfil.h").read_text())

    @unittest.skipUnless(shutil.which("node"), "Node fehlt")
    def test_versand_ohne_warten_auf_die_leiste(self):
        src = (ROOT / "web/app.js").read_text().split("document.addEventListener('submit'")[0]
        script = r'''
const assert=require("node:assert/strict");
let click;
const stub={setAttribute(){},removeAttribute(){},textContent:''};
const document={querySelector(){return stub},addEventListener(e,fn){if(e==='click')click=fn}};
const timers=[];
const setTimeout=fn=>{timers.push(fn);return timers.length},clearTimeout=()=>{};
''' + src + r'''
const light={id:0,role:1,type:1,kind:1,on:1,h:130,s:100,v:50};
data={online:true,rev:11,devices:[light]};
paint={h:130,s:100,v:50,white:false};
let sent=[], delayed, errors=0;
versandt=()=>{};render=()=>{};toast=()=>{};fail=()=>{errors++};
api=async(op,body)=>{
  assert.equal(body.id,0);
  assert.equal(body.rev,11);
  if(op==='set'){
    assert.equal(body.fast,true);
    sent.push(body.h);
    return {sent:true,ticket:sent.length};
  }
  assert.equal(op,'signalStatus');
  if(body.ticket===1)return new Promise(r=>delayed=r);
  return {confirmed:true,ticket:body.ticket,on:1,h:240,s:100,v:50,white:false};
};
function press(act){click({target:{closest(){return {dataset:{act}}}}})}
const tick=()=>new Promise(resolve=>setImmediate(resolve));
(async()=>{
 press('preset:0');await tick();
 assert.equal(busy,false);
 assert.equal(light.h,130);
 const oldCheck=timers.shift()();
 press('preset:5');await tick();
 assert.deepEqual(sent,[0,240]);
 assert.equal(busy,false);
 await timers.shift()();
 assert.equal(light.h,240);
 delayed({confirmed:true,ticket:1,on:1,h:0,s:100,v:50,white:false});await oldCheck;
 assert.equal(light.h,240);
 assert.equal(errors,0);
})().catch(err=>{console.error(err);process.exitCode=1});
})();
'''
        subprocess.run(["node", "-"], input=script, text=True, timeout=10, check=True)
