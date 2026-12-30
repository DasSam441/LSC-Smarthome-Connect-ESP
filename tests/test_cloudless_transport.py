"""Vergleicht die tatsächlichen C5-Sendeteile mit drei offline erzeugten Referenzen.

Kein Funk und kein Netzwerk. 256 synthetische Eingaben, je eine neue Sitzung.
Herkunft und Vorgehen stehen in versuche/CloudlessC5/README.md.
"""

import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SKETCH = Path(__file__).resolve().parents[1] / "versuche" / "CloudlessC5" / "CloudlessC5.ino"
REFERENCE = (
    ("Cloudless", 2, "25ed517d2f72df65a5bbc70f527d74b6130f9e436d17899fdd7dcd2560738255"),
    ("SDK 20", 2, "30b5ca7b7a31befb395de29d6ff04fb9ca331e2adb77228542c5d771e4860b9a"),
    ("SDK 244", 1, "4d3fdf345c595d2631806b6509033a3ae5d9c771b33ae076a19a63b089ef41d2"),
)

HARNESS = r"""
#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

static unsigned indexValue;
static void esp_fill_random(uint8_t* b, size_t n) {
  for (size_t j=0; j<n; ++j) b[j] = uint8_t(17*j + indexValue);
}
static void delay(int) {}
struct Config {
  unsigned getMTU() const { return 247; }
};
struct Sink {
  bool expectAck;
  unsigned mode, count;
  bool writeValue(uint8_t* data, size_t size, bool response) {
    assert(response == expectAck);
    assert(size == (mode==2 ? 29 : (count==0 ? 20 : 10)));
    ++count;
    fwrite(data, 1, size, stdout);
    return true;
  }
};
struct Log {
  void println(const char*) { assert(false); }
} Serial;
"""

DRIVER = r"""
void sendSample(unsigned mode, bool confirmWrite) {
  bool sdkTransport = mode != 0, useMTU = mode == 2;
  Config conf;
  Config* c = &conf;
  Sink sink{confirmWrite, mode, 0};
  Sink* w = &sink;
  // SEND
  assert(sent && sink.count==(useMTU?1:2));
  assert(ack == (confirmWrite?sink.count:0));
}
int main(int argc, char** argv) {
  assert(argc==3);
  for(indexValue=0;indexValue<256;++indexValue) sendSample(argv[1][0]-'0',argv[2][0]=='1');
}
"""


class TransportTest(unittest.TestCase):
    def test_reference(self):
        src = SKETCH.read_text(encoding="utf-8")

        def section(first, last):
            start = src.index(first)
            return src[start:src.index(last, start)]

        program = HARNESS
        program += section("static size_t transportPart(", "static ble_gap_event_listener")
        program += section("static uint16_t crcModbus(", "static uint8_t incoming")
        send = section("uint8_t frame[26]", 'Serial.printf("TEST ANFRAGE=')
        program += DRIVER.replace("// SEND", send)
        compiler = shutil.which("c++")
        self.assertIsNotNone(compiler, "C++17-Compiler für den Offline-Test erforderlich")
        with tempfile.TemporaryDirectory() as tmp:
            executable = str(Path(tmp) / "check")
            subprocess.run(
                [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-x", "c++", "-", "-o", executable],
                input=program.encode(), check=True,
            )
            for mode, (name, count, digest) in enumerate(REFERENCE):
                for ack in (0, 1):
                    with self.subTest(reference=name, ack=ack):
                        data = subprocess.check_output([executable, str(mode), str(ack)])
                        self.assertEqual(len(data), 256 * (30 if count==2 else 29))
                        self.assertEqual(hashlib.sha256(data).hexdigest(), digest)


if __name__ == "__main__":
    unittest.main()
