"""Einbettung der lokalen Web-Oberfläche. Keine Netzwerkzugriffe."""
from pathlib import Path
import gzip

root = Path(__file__).resolve().parents[1]
src = root / 'web'
ziel = root / 'firmware/LeisteWLAN/Index.h'
def paket(name, raw):
    blob = gzip.compress(raw, compresslevel=9, mtime=0)
    print(name, len(raw), 'Byte, komprimiert', len(blob))
    lines = [','.join(map(str, blob[i:i+32])) for i in range(0, len(blob), 32)]
    return 'static const unsigned char ' + name + '[] PROGMEM = {\n' + ',\n'.join(lines) + '\n};\n'

js = b';\n'.join((src / f).read_bytes() for f in ('sjcl.js','sha1.js','app.js'))
out = '// Erzeugt mit tools/web_bauen.py aus web/.\n#pragma once\n'
out += paket('Startseite', (src / 'index.html').read_bytes()) + paket('Skript', js)
if not ziel.exists() or ziel.read_text() != out:
    ziel.write_text(out)

