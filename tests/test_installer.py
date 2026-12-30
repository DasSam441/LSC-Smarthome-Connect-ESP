"""Prüft die zulässigen Installationsziele und Schreibbereiche ohne USB."""
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class Webinstaller(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'), 'Node fehlt')
    def test_speicherbereiche(self):
        src = (ROOT / 'installer/install.mjs').read_text()
        script = src[:src.index('const verbinden=')] + r'''
const assert=require('node:assert/strict');
globalThis.SparkMD5=require('./installer/vendor/spark-md5-3.0.2.js');
const files=[8192,32768,57344,65536].map((address,i)=>(
   {address,data:Uint8Array.of(12+i,34,56,78)}));
const parts=files.map(f=>({md5:flashHash(f.data)}));
const plan={parts,flash:8388608,blank:'leer',emptyOta:'frei',
            versions:[{length:4,md5:parts[3].md5},{length:8,md5:'alt'}]};
function board(){
  const m=new Map();
  return {
    chip:{CHIP_NAME:'ESP32-C5',IMAGE_CHIP_ID:23},secureDownloadMode:false,IS_STUB:true,
    m, writes:[],info:{flags:0,keyPurposes:[0,0,0,0,0,0],chipId:23,flashCryptCnt:0},
    async getSecurityInfo(){return this.info},
    async detectFlashSize(){return '8MB'},
    async flashMd5sum(a,n){return m.get(a+'-'+n)||'leer'},
    async writeFlash(opts){
      assert.equal(opts.eraseAll,false);
      for(const f of opts.fileArray){
        assert(f.address+f.data.length<=0x9000||f.address>=0xe000);
        this.writes.push(f.address);
        m.set(f.address+'-'+f.data.length,opts.calculateMD5Hash(f.data));
      }
      m.set('0-8388608','belegt');
    }
  };
}
async function test(){
  const l=board();
  const status=()=>profil(l,plan,files);
  let progress;
  const install=mode=>schreiben(l,plan,files,mode,x=>progress=x);
  assert.equal(await status(),'leer');
  await install('leer');
  assert.deepEqual(l.writes,[8192,32768,57344,65536]);
  assert.equal(progress,100);assert.equal(await status(),'aktuell');
  l.writes.length=0;
  await assert.rejects(install('leer'));
  await assert.rejects(install('aktuell'));
  l.m.set('65536-4','fremd');await assert.rejects(status,/Keine bekannte/);
  l.m.set('65536-8','alt');l.m.set('57344-4','frei');
  assert.equal(await status(),'update');
  l.m.set('32768-4','fremd');await assert.rejects(install('update'),/Andere Firmware/);
  l.m.set('32768-4',parts[1].md5);
  l.info.flags=1;await assert.rejects(status,/Geräteschutz/);l.info.flags=0;
  l.info.flashCryptCnt=1;await assert.rejects(status,/Geräteschutz/);l.info.flashCryptCnt=0;
  l.IS_STUB=false;await assert.rejects(status,/Geräteschutz/);l.IS_STUB=true;
  l.chip.IMAGE_CHIP_ID=9;await assert.rejects(status,/ESP32-C5/);l.chip.IMAGE_CHIP_ID=23;
  l.detectFlashSize=async()=>'4MB';await assert.rejects(status,/8 MB/);
  l.detectFlashSize=async()=>'8MB';
  assert.deepEqual(l.writes,[]);
  await install('update');assert.deepEqual(l.writes,[65536]);
  assert.equal(await status(),'aktuell');
  l.m.set('65536-4','defekt');l.writeFlash=async()=>{};
  await assert.rejects(install('update'),/Prüfung der geschriebenen Firmware/);
}
test().catch(error=>{console.error(error);process.exitCode=1});
'''
        subprocess.run(['node', '-'], text=True, input=script, cwd=ROOT, check=True, timeout=10)

