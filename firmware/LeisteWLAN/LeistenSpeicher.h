#pragma once
#include <nvs.h>

// Nur nach einer bestätigten lokalen Abfrage speichern. Ziel, Netzname und Schlüssel
// sind ein gemeinsamer Eintrag. Keine USB-Ausgabe der gespeicherten Werte.
namespace LeistenSpeicher {
constexpr char bereich[] = "lsc-c5";
constexpr char eintrag[] = "leiste";
struct Profil {
  uint8_t version;
  uint8_t ip[4];
  char netzname[33];
  char schluessel[16];
};
static_assert(sizeof(Profil)==54);
enum class Quelle { Leer, Ram, Gesichert, Flash };
static Quelle quelle = Quelle::Leer;

inline void verwerfen(Profil& p) {
  clearMem(reinterpret_cast<char*>(&p), sizeof(p));
}

inline void trennen() {
  clearMem(key, sizeof(key));
  zielGesetzt = false;
  quelle = Quelle::Leer;
}

inline bool lesen(Profil& p) {
  nvs_handle_t h;
  if (nvs_open(bereich, NVS_READONLY, &h) != ESP_OK) return false;
  size_t len = sizeof(p);
  esp_err_t rc = nvs_get_blob(h, eintrag, &p, &len);
  nvs_close(h);
  return rc == ESP_OK && len == sizeof(p) && p.version == 1 &&
         p.netzname[0] && !p.netzname[32] && !memchr(p.schluessel, 0, 16) &&
         !memchr(p.schluessel, '\r', 16) && !memchr(p.schluessel, '\n', 16);
}

inline void laden() {
  trennen();
  Profil p{};
  WlanProfil::Profil wlan{};
  if (lesen(p) && WlanProfil::lesen(wlan) && !strcmp(p.netzname, wlan.ssid)) {
    IPAddress ip(p.ip[0], p.ip[1], p.ip[2], p.ip[3]);
    if (privatesZiel(ip)) {
      ziel = ip;
      memcpy(key, p.schluessel, 16);
      zielGesetzt = true;
      quelle = Quelle::Flash;
    }
  }
  WlanProfil::verwerfen(wlan);
  verwerfen(p);
}

inline bool stimmt(const Profil& p) {
  Profil probe{};
  bool ok = lesen(probe) && !memcmp(&p, &probe, sizeof(p));
  verwerfen(probe);
  return ok;
}

inline bool sichern() {
  if (!zielGesetzt || !privatesZiel(ziel) || strlen(key) != 16 ||
      WlanProfil::modus != WlanProfil::Modus::Online || !WlanProfil::online()) return false;
  WlanProfil::Profil wlan{};
  Profil p{};
  bool bereit = WlanProfil::lesen(wlan) && WiFi.SSID() == wlan.ssid;
  if (bereit) memcpy(p.netzname, wlan.ssid, sizeof(p.netzname));
  WlanProfil::verwerfen(wlan);
  if (!bereit) return false;
  p.version = 1;
  for (int i = 0; i < 4; ++i) p.ip[i] = ziel[i];
  memcpy(p.schluessel, key, sizeof(p.schluessel));
  bool ok = stimmt(p);
  if (!ok) {
    nvs_handle_t h;
    if (nvs_open(bereich, NVS_READWRITE, &h) == ESP_OK) {
      ok = nvs_set_blob(h, eintrag, &p, sizeof(p)) == ESP_OK && nvs_commit(h) == ESP_OK;
      nvs_close(h);
      ok = ok && stimmt(p);
    }
  }
  verwerfen(p);
  if (ok) quelle = Quelle::Gesichert;
  return ok;
}

inline bool loeschen() {
  trennen();
  nvs_handle_t h;
  if (nvs_open(bereich, NVS_READWRITE, &h) != ESP_OK) return false;
  esp_err_t rc = nvs_erase_key(h, eintrag);
  bool ok = (rc == ESP_OK || rc == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  return ok;
}

inline void status() {
  static const char *const namen[] = {"LEER", "RAM", "GESICHERT", "FLASH"};
  Serial.printf("C5LED QUELLE=%s\n", namen[unsigned(quelle)]);
}
}  // namespace LeistenSpeicher
