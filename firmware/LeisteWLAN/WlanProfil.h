#pragma once
#include <nvs.h>

// Nur das Heimnetz des C5 speichern. Die Suche und die Übergabe an die Leiste
// benutzen weiterhin flüchtige Treiberprofile und können den Eintrag nicht ändern.
namespace WlanProfil {
struct Profil {
  uint8_t version;
  char ssid[33];
  char passwort[64];
};
static_assert(sizeof(Profil)==98);
constexpr char bereich[] = "lsc-c5";
constexpr char eintrag[] = "heimnetz";
constexpr uint32_t versuchMs = 35000;
constexpr uint32_t pauseMs = 12000;
enum class Modus { Aus, Test, Start, Online, Pause };
enum class Quelle { Leer, Speicher, Usb };
enum class Ergebnis { Bereit, Pruefung, Gesichert, Verbindung, Speicherfehler, Geloescht };
static Profil kandidat{};
static Modus modus = Modus::Aus;
static Quelle quelle = Quelle::Leer;
static Ergebnis ergebnis = Ergebnis::Bereit;
static bool gespeichert = false;
static bool mitAP = false;
static bool wechselFertig = false;
static uint32_t seit = 0;

inline void verwerfen(Profil& p) {
  clearMem(reinterpret_cast<char*>(&p), sizeof(p));
}

inline bool gueltig(const Profil& p) {
  return p.version == 1 && p.ssid[0] && !p.ssid[32] && !p.passwort[63] &&
         strlen(p.passwort) >= 8 && !strpbrk(p.ssid,"\r\n") && !strpbrk(p.passwort,"\r\n");
}

inline bool lesen(Profil& p) {
  nvs_handle_t nvs;
  if (nvs_open(bereich,NVS_READONLY,&nvs)!=ESP_OK) return false;
  size_t len=sizeof(p);
  esp_err_t rc=nvs_get_blob(nvs,eintrag,&p,&len);
  nvs_close(nvs);
  return rc==ESP_OK && len==sizeof(p) && gueltig(p);
}

// Ein zusammenhängender Eintrag. Gleiche Daten verursachen keinen Flash-Schreibvorgang.
inline bool sichern(const Profil& p) {
  Profil probe{};
  bool gleich=lesen(probe) && memcmp(&probe,&p,sizeof(p))==0;
  verwerfen(probe);
  if (gleich) return true;
  nvs_handle_t nvs;
  if (nvs_open(bereich,NVS_READWRITE,&nvs)!=ESP_OK) return false;
  bool ok=nvs_set_blob(nvs,eintrag,&p,sizeof(p))==ESP_OK && nvs_commit(nvs)==ESP_OK;
  nvs_close(nvs);
  ok=ok && lesen(probe) && memcmp(&probe,&p,sizeof(p))==0;
  verwerfen(probe);
  return ok;
}

inline void funkAus() {
  WiFi.setAutoReconnect(false);
  if (mitAP) {
    if (WiFi.getMode() == WIFI_AP_STA) WiFi.disconnect(false, false);
  } else if (WiFi.getMode()!=WIFI_OFF) WiFi.mode(WIFI_OFF);
}

inline void verbinden(const Profil& p, Modus art) {
  funkAus();
  // Den eigenen NVS-Eintrag benutzen. Keine temporären Leisten-Hotspots speichern.
  WiFi.persistent(false);
  modus=art;
  seit=millis();
  if (WiFi.mode(mitAP ? WIFI_AP_STA : WIFI_STA)) {
    // Am USB-versorgten C5 eingehende Signale ohne WLAN-Schlafpausen annehmen.
    WiFi.setSleep(false);
    WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
    WiFi.setAutoReconnect(true);
    WiFi.begin(p.ssid,p.passwort);
  }
}

inline void laden() {
  Profil alt{};
  gespeichert=lesen(alt);
  quelle=gespeichert ? Quelle::Speicher : Quelle::Leer;
  if (gespeichert) verbinden(alt,Modus::Start);
  else modus=Modus::Aus;
  verwerfen(alt);
}

inline void neu(const char *ssid, const char *pw) {
  verwerfen(kandidat);
  kandidat.version=1;
  strlcpy(kandidat.ssid,ssid,sizeof(kandidat.ssid));
  strlcpy(kandidat.passwort,pw,sizeof(kandidat.passwort));
  ergebnis=Ergebnis::Pruefung;
  quelle=Quelle::Usb;
  verbinden(kandidat,Modus::Test);
}

inline bool online() {
  return WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0;
}

inline void pruefen() {
  if (modus==Modus::Aus) return;
  const uint32_t jetzt=millis();
  if (modus==Modus::Pause) {
    if (jetzt-seit >= pauseMs) laden();
    return;
  }
  if (online() && (modus!=Modus::Test || (WiFi.SSID()==kandidat.ssid && jetzt-seit>900))) {
    if (modus==Modus::Test) {
      if (sichern(kandidat)) {
        gespeichert=true;
        ergebnis=Ergebnis::Gesichert;
      } else {
        ergebnis=Ergebnis::Speicherfehler;
      }
      verwerfen(kandidat);
      wechselFertig = true;
      if (ergebnis == Ergebnis::Speicherfehler) {
        funkAus();
        laden();
        return;
      }
    }
    modus=Modus::Online;
    return;
  }
  if (modus==Modus::Online) {
    // Der Treiber versucht es zuerst, dann laden wir das Profil erneut.
    modus=Modus::Start;
    seit=jetzt;
  }
  if (jetzt-seit < versuchMs) return;
  funkAus();
  if (modus==Modus::Test) {
    ergebnis=Ergebnis::Verbindung;
    wechselFertig = true;
    verwerfen(kandidat);
    laden();  // Alte gültige Daten nach einem Fehlversuch wieder benutzen.
  } else {
    modus=Modus::Pause;
    seit=jetzt;
  }
}

inline void anhalten() {
  funkAus();
  verwerfen(kandidat);
  modus=Modus::Aus;
  quelle=Quelle::Leer;
  ergebnis=Ergebnis::Bereit;
}

inline bool loeschen() {
  anhalten();
  nvs_handle_t nvs;
  if (nvs_open(bereich,NVS_READWRITE,&nvs)!=ESP_OK) return false;
  esp_err_t rc=nvs_erase_key(nvs,eintrag);
  bool ok=(rc==ESP_OK || rc==ESP_ERR_NVS_NOT_FOUND) && nvs_commit(nvs)==ESP_OK;
  nvs_close(nvs);
  if (ok) {
    gespeichert=false;
    ergebnis=Ergebnis::Geloescht;
  }
  return ok;
}

inline void status() {
  static const char *const arten[]={"AUS","TEST","START","ONLINE","PAUSE"};
  static const char *const quellen[]={"LEER","FLASH","USB"};
  static const char *const ergebnisse[]={"BEREIT","PRUEFUNG","GESICHERT","VERBINDUNGSFEHLER","SPEICHERFEHLER","GELOESCHT"};
  Serial.printf("C5WLAN PROFIL=%u MODUS=%s QUELLE=%s ERGEBNIS=%s\n",
                unsigned(gespeichert),arten[unsigned(modus)],quellen[unsigned(quelle)],ergebnisse[unsigned(ergebnis)]);
}
}  // namespace WlanProfil
