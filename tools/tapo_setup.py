"""Installiert nur die öffentliche Protokollkonstante aus tapo v0.13.0 ins Arduino-Benutzerverzeichnis.

Das Eingabematerial stammt unverändert aus der quelloffenen Bibliothek.
Kein Zugriff auf die Daten eines Tapo-Kontos oder eines konkreten Geräts.
"""
from pathlib import Path
import argparse
import hashlib
import re
import requests

URL = "https://raw.githubusercontent.com/mihai-dinculescu/tapo/v0.13.0/tapo/src/api/api_client.rs"
DIGEST = "4ac248d17f88b1c9c04e2d90142392b247fbf8c1c28c92ef8584846f05550518"

def install(folder):
    lib = folder.resolve() / "libraries" / "TapoSetupProtocol"
    if lib.is_relative_to(Path(__file__).resolve().parents[1]):
        raise SystemExit("Arduino-Benutzerverzeichnis außerhalb des Projekts wählen.")
    with requests.Session() as s:
        s.trust_env = False
        r = s.get(URL, timeout=20, allow_redirects=False)
        r.raise_for_status()
        raw = r.content
    if hashlib.sha256(raw).hexdigest() != DIGEST:
        raise SystemExit("Referenzstand weicht ab.")
    def public_parameter(name):
        m = re.search(rb'const SETUP_'+name+rb': &str = "([^"]+)";',raw)
        if not m:
            raise SystemExit("Protokollkonstante fehlt.")
        return hashlib.sha1(m[1]).digest()
    val = hashlib.sha256(public_parameter(b'USERNAME')+public_parameter(b'PASSWORD')).digest()
    lib.mkdir(parents=True,exist_ok=True)
    (lib/'TapoSetupProtocol.h').write_text('#pragma once\n#include <stdint.h>\n'
        '// Public factory provisioning parameter, tapo v0.13.0 (MIT)\n'
        'constexpr uint8_t tapoEinrichtung[32]={'+','.join(map(str,val))+'};\n')
    print("TapoSetupProtocol für die Werkseinrichtung installiert.")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('arduino',type=Path)
    install(parser.parse_args().arduino)
