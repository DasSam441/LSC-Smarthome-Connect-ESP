"""Prüft die auf dem C5 erzeugten Tuya-Daten für eine Bereichsauswahl."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

FW = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN"


class Abschnitte(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "C++ fehlt")
    def test_nummern_farbwerte_und_grenzen(self):
        src = r'''
#include "Abschnitte.h"
#include <cassert>
#include <cstring>
int main(){
    using namespace Abschnitte;
    uint8_t bytes[puffer]{};
    // Vollfläche gemäß Tuya Dreamcolor DP 61, dann 12 ausgewählte Gruppen.
    assert(paket(bytes,20,1,20,1,100,100)==11);
    const uint8_t whole[]={0,1,0,20,0,0,1,3,232,3,232};
    assert(!memcmp(bytes,whole,sizeof whole));
    assert(paket(bytes,36,13,24,53,100,50)==24);
    const uint8_t tail[]={0,1,0,36,1,0,53,3,232,1,244,0x8c};
    assert(!memcmp(bytes,tail,sizeof tail));
    for(unsigned i=0;i<12;i++)assert(bytes[12+i]==13+i);
    assert(paket(bytes,36,36,36,240,100,50)==13);
    assert(bytes[11]==0x81&&bytes[12]==36);
    assert(paket(bytes,36,1,1,240,100,0)==13);
    assert(bytes[4]==2&&bytes[12]==1);
    for(int i=5;i<=10;i++)assert(bytes[i]==0);
    assert(paket(bytes,64,1,64,0,0,0)==puffer);
    assert(!paket(bytes,36,0,1,0,100,50));
    assert(!paket(bytes,36,10,9,0,100,50));
    assert(!paket(bytes,36,1,37,0,100,50));
    assert(!paket(bytes,36,1,2,360,100,50));
    assert(!paket(bytes,65,1,2,0,100,50));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/"abschnitte"
            subprocess.run(["c++","-std=c++17","-Wall","-Werror","-I",str(FW),
                            "-x","c++","-","-o",str(exe)],input=src,text=True,check=True)
            subprocess.run([str(exe)],check=True,timeout=5)


if __name__=="__main__":
    unittest.main()
