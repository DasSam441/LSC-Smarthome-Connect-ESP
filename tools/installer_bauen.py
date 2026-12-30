"""Baut einen einzelnen lokalen Web-Serial-Installer aus dem C5-Arduino-Bau."""
import argparse
import base64
import hashlib
import html
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'installer'
VENDOR = SRC / 'vendor'
FLASH = 0x800000
SLOT = 0x330000
PREFIX = 'LeisteWLAN.ino'
TABELLE = {b'nvs':(0x9000,0x5000), b'otadata':(0xe000,0x2000),
           b'app0':(0x10000,SLOT), b'app1':(0x340000,SLOT)}

def md5(b):
    return hashlib.md5(b, usedforsecurity=False).hexdigest()

def check(condition, message):
    if not condition:
        raise ValueError(message)

def bild(app):
    check(0x10000 < len(app) <= SLOT and app[0] == 0xe9 and app[12:14] == b'\x17\0',
          'Kein passendes ESP32-C5-Programm')
    check(b'C5WEB IP=' in app and b'C5WLAN PROFIL=' in app and b'C5LED QUELLE=' in app,
          'Programm ist keine C5 Ampel')
    check(app[23]==1 and hashlib.sha256(app[:-32]).digest()==app[-32:], 'Programm beschädigt')
    return dict(length=len(app),md5=md5(app))

def erstellen(folder,previous):
    app=(folder/(PREFIX+'.bin')).read_bytes()
    aktuell=bild(app)
    boot=(folder/(PREFIX+'.bootloader.bin')).read_bytes()
    table=(folder/(PREFIX+'.partitions.bin')).read_bytes()
    merged=(folder/(PREFIX+'.merged.bin')).read_bytes()
    check(len(merged)==FLASH and len(table)==3072 and len(boot)<=0x6000 and
          boot[:1]==b'\xe9' and boot[12:14]==b'\x17\0', 'Falsches Hardwareprofil')
    layout={}
    for pos in range(0,len(table),32):
        magic,typ,sub,offset,size,label,flags=struct.unpack_from('<HBBII16sI',table,pos)
        if magic!=0x50aa:
            break
        layout[label.rstrip(b'\0')]=(offset,size)
    check(TABELLE.items()<=layout.items(), 'Unerwartete Aufteilung des Flash-Speichers')
    ota=merged[0xe000:0x10000]
    check(ota[:4]==b'\1\0\0\0' and ota[4096:4100]==bytes(4), 'Startpartition prüfen')
    for pos in (0,4096):
        check(ota[pos+4:pos+28]==b'\xff'*24 and ota[pos+32:pos+4096]==b'\xff'*4064,'Unerwartete Startdaten')
    # Ausschließlich die vier Programmteile einbetten. Kein NVS, keine
    # Konfiguration aus einem Board, kein vollständiges Flash-Abbild.
    parts=[]
    for address,data in [(0x2000,boot),(0x8000,table),(0xe000,ota),(0x10000,app)]:
        check(merged[address:address+len(data)]==data, 'Bauprodukte passen nicht zusammen')
        parts.append(dict(address=address,b64=base64.b64encode(data).decode(),
                          md5=md5(data),sha256=hashlib.sha256(data).hexdigest()))
    versions=[aktuell]
    for alt in previous:
        x=bild(alt.read_bytes())
        if x not in versions:
            versions.append(x)
    package=dict(parts=parts,versions=versions,flash=FLASH,blank=md5(b'\xff'*FLASH),
                 emptyOta=md5(b'\xff'*len(ota)))
    vendor=(VENDOR/'esptool-js-87ae1e5.mjs').read_bytes()
    spark=(VENDOR/'spark-md5-3.0.2.js').read_bytes()
    check(hashlib.sha256(vendor).hexdigest()=='06bcf9018e21dd28b95a8ad927753d6322cee3f58e17eba69e8eb14a3c8cbadb'
          and hashlib.sha256(spark).hexdigest()=='d80e84c820cc5587a0ba3c8a20652099ea3fa7fc43944e812e56d449c1d9f1c9',
          'Lokale Browserbibliotheken stimmen nicht')
    lizenz='\n\n'.join(f.name+'\n'+f.read_text() for f in sorted(VENDOR.glob('*LICENSE*.txt')))
    doc=(SRC/'index.html').read_text()
    for key,value in {'BYTES':f'{len(app):,}'.replace(',','.'),'HASH':hashlib.sha256(app).hexdigest(),
                      'VENDOR':base64.b64encode(vendor).decode(),'MD5':spark.decode(),
                      'PLAN':json.dumps(package,separators=(',',':')),'CODE':(SRC/'install.mjs').read_text(),
                      'LICENSE':html.escape(lizenz)}.items():
        doc=doc.replace('@@'+key+'@@',value)
    return doc

if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument('build',type=Path)
    args.add_argument('--vorher',action='append',type=Path,default=[])
    args.add_argument('--ziel',type=Path,default=ROOT/'.local'/'installer'/'C5-Ampel.html')
    a=args.parse_args()
    check(a.ziel.suffix=='.html','Zieldatei muss auf .html enden')
    result=erstellen(a.build,a.vorher)
    a.ziel.parent.mkdir(parents=True,exist_ok=True)
    a.ziel.write_text(result)
    print('Lokaler Installer erstellt,',a.ziel.stat().st_size,'Byte')
