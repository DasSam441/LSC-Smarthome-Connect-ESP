"""Prüft die Nachrichten der Firmware ohne Netzwerkzugriff oder echte WLAN-Daten."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SOURCE = Path(__file__).resolve().parents[1] / "firmware" / "LeisteWLAN" / "Netztest.h"

MOCK = r"""
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
struct IPAddress {
  std::string toString() const { return "192.0.2.1"; }
};
struct {
  void printf(const char *, int value) { code = value; }
  int code = -1;
} Serial;
static unsigned millis() { return 1; }
static void clearMem(char *s, size_t n) { memset(s, 0, n); }
static std::string request;
static std::string response;
static bool interruptWrite;
static int send(int, const char *s, size_t n, int) {
  if (interruptWrite && !request.empty()) return -1;
  n = std::min(n, size_t(7));
  request.append(s, n);
  return int(n);
}
static int recv(int, char *s, size_t n, int) {
  n = std::min({n, size_t(3), response.size()});
  memcpy(s, response.data(), n);
  response.erase(0, n);
  return int(n);
}
"""

MAIN = r"""
int main() {
  const char *name = "C5-Test-01234567";
  const char *key = "0123456789abcdef0123456789abcdef";
  response = "HTTP/1.1 200 OK";
  assert(senden(1, {}, name, key));
  assert(Serial.code == 200);
  fwrite(request.data(), 1, request.size(), stdout);
  request.clear();
  response = "HTTP/1.1 302 Found";
  assert(senden(1, {}, name, key));
  assert(Serial.code == 302);
  response.clear();
  assert(senden(1, {}, name, key));
  assert(Serial.code == 0);
  request.clear();
  interruptWrite = true;
  Serial.code = -1;
  assert(!senden(1, {}, name, key));
  assert(Serial.code == -1);
}
"""


class Netztest(unittest.TestCase):
    def test_request(self):
        compiler = shutil.which("c++")
        if not compiler:
            self.skipTest("C++17-Compiler fehlt")
        source = SOURCE.read_text()
        body = source[source.index("inline bool senden("):source.index("inline void apVersuch(")]
        with tempfile.TemporaryDirectory() as work:
            sketch = Path(work) / "probe.cpp"
            exe = Path(work) / "probe"
            sketch.write_text(MOCK + body + MAIN)
            subprocess.run([compiler, "-std=c++17", str(sketch), "-o", str(exe)], check=True)
            data = subprocess.check_output([str(exe)], timeout=5)
        head, payload = data.split(b"\r\n\r\n", 1)
        self.assertEqual(head.split(b"\r\n"), [
            b"POST /gw.json HTTP/1.1", b"Host: 192.0.2.1", b"Content-Type: application/json",
            f"Content-Length: {len(payload)}".encode(), b"Connection: close",
        ])
        self.assertEqual(json.loads(payload), {
            "s": "C5-Test-01234567", "p": "0123456789abcdef0123456789abcdef",
        })
