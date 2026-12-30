#pragma once
// Ein lokaler Versuch pro NETZTEST. Nur einmalig erzeugte WLAN-Daten benutzen.
// Pfad und Feldnamen aus dem AP-Versuch von 11z4t/tuya-cloudless, pairing_ui/app.js.
// Keine Aktivierung, kein Internetzugang, keine Weiterleitungen.
#include <esp_random.h>
#include <lwip/sockets.h>
#include <fcntl.h>
#include "Suche.h"
#include "ApProtokoll.h"

namespace Netztest {
inline bool aktiv, wartet, blinkt, einrichten;
inline std::atomic<bool> angemeldet{false}, adresse{false};
inline uint32_t start;
inline unsigned leer, treffer, runde;
inline uint8_t zuletzt[6];
inline wifi_band_mode_t band;
inline bool heim = false;
inline char wohnung[33], zugang[64];

inline void vergessen() {
  heim = false;
  clearMem(wohnung,sizeof(wohnung));
  clearMem(zugang,sizeof(zugang));
}

inline bool vorpruefung(const char *name, const char *pw) {
  // Vor dem Wechsel zum Einrichtungs-Hotspot am echten 2,4-GHz-WLAN prüfen.
  vergessen();
  if (WiFi.getMode()!=WIFI_OFF || !name[0] || strlen(name)>32 || strlen(pw)<8 || strlen(pw)>63)
    return false;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA))
    return false;
  auto ursprung=WiFi.getBandMode();
  WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
  if (WiFi.setBandMode(WIFI_BAND_MODE_2G_ONLY)) {
    WiFi.begin(name,pw);
    auto seit=millis();
    while (WiFi.status()!=WL_CONNECTED && millis()-seit<16000)
      delay(40);
    heim=WiFi.status()==WL_CONNECTED && WiFi.SSID()==name && WiFi.channel()>=1 &&
         WiFi.channel()<=14 && privatesZiel(WiFi.localIP());
    if (heim) {
      strlcpy(wohnung,name,sizeof(wohnung));
      strlcpy(zugang,pw,sizeof(zugang));
    }
  }
  WiFi.disconnect(false,true);
  WiFi.setBandMode(ursprung);
  WiFi.mode(WIFI_OFF);
  return heim;
}

inline void ereignis(arduino_event_id_t e) {
  if (e == ARDUINO_EVENT_WIFI_AP_STACONNECTED)
    angemeldet = true;
  if (e == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED)
    adresse = true;
}

inline void beenden() {
  if (!aktiv)
    return;
  aktiv = wartet = false;
  vergessen();
  WiFi.scanDelete();
  if (WiFi.getMode() & WIFI_AP)
    WiFi.softAPdisconnect(true);
  WiFi.disconnect(false, false);
  WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
  WiFi.setBandMode(band);
  WiFi.mode(WIFI_OFF);
  memset(zuletzt, 0, sizeof(zuletzt));
  Serial.println("NETZ STOPP");
}

inline void beginnen(bool bestaetigt, bool mitTLS) {
  einrichten = mitTLS;
  if (!Einrichtung::scanner(true)) {
    vergessen();
    Serial.println("NETZ BLEFEHLER");
    return;
  }
  static const auto registriert = WiFi.onEvent(ereignis);
  (void)registriert;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) {
    vergessen();
    Serial.println("NETZ WLANFEHLER");
    return;
  }
  band = WiFi.getBandMode();
  aktiv = true;
  if (!WiFi.setBandMode(WIFI_BAND_MODE_2G_ONLY)) {
    Serial.println("NETZ BANDFEHLER");
    beenden();
    return;
  }
  WiFi.setMinSecurity(WIFI_AUTH_OPEN);
  start = millis();
  blinkt = bestaetigt;
  leer = treffer = runde = 0;
  Serial.println("NETZ START");
}

inline bool passt(String name) {
  name.toLowerCase();
  for (auto prefix : {"smartlife-", "tuya-", "sl-", "az-", "smartlife_", "sl_", "az_", "tuya_", "lsc-", "lsc_"})
    if (name.startsWith(prefix))
      return true;
  return false;
}

inline bool verbunden(const uint8_t *ap) {
  return WiFi.status() == WL_CONNECTED && WiFi.BSSID() && !memcmp(ap, WiFi.BSSID(), 6);
}

inline bool lokal(IPAddress gw) {
  const IPAddress ip = WiFi.localIP(), maske = WiFi.subnetMask();
  if (gw == ip || gw == WiFi.broadcastIP() || gw == WiFi.networkID() || !maske[0])
    return false;
  for (unsigned i = 0; i < 4; ++i)
    if ((gw[i] & maske[i]) != (ip[i] & maske[i]))
      return false;
  return privatesZiel(gw);
}

// Nur den per DHCP mitgeteilten Einrichtungszugang ansprechen.
// Bei einem Fehler vor dem Senden zwischen Ablehnung und Zeitablauf unterscheiden.
inline int verbinden(IPAddress gw, int &fehler, uint16_t port = 80) {
  sockaddr_in ziel{};
  ziel.sin_family = AF_INET;
  ziel.sin_port = htons(port);
  ziel.sin_addr.s_addr = uint32_t(gw);
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    fehler = errno;
    return -1;
  }
  const int flags = fcntl(fd, F_GETFL, 0);
  fehler = 0;
  if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
    fehler = errno;
  } else if (connect(fd, reinterpret_cast<sockaddr *>(&ziel), sizeof(ziel)) < 0) {
    fehler = errno;
    if (fehler == EINPROGRESS) {
      fd_set bereit;
      FD_ZERO(&bereit);
      FD_SET(fd, &bereit);
      timeval zeit{3, 0};
      int rc = select(fd + 1, nullptr, &bereit, nullptr, &zeit);
      if (rc > 0) {
        socklen_t len = sizeof(fehler);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &fehler, &len) < 0)
          fehler = errno;
      } else {
        fehler = rc == 0 ? ETIMEDOUT : errno;
      }
    }
  }
  if (!fehler && fcntl(fd, F_SETFL, flags) < 0)
    fehler = errno;
  timeval frist{2, 0};
  if (!fehler && (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &frist, sizeof(frist)) ||
                  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &frist, sizeof(frist))))
    fehler = errno;
  if (!fehler)
    return fd;
  close(fd);
  return -1;
}

inline bool senden(int fd, IPAddress gw, const char *name, const char *pw) {
  char body[96], paket[320];
  const int n = snprintf(body, sizeof(body), R"({"s":"%s","p":"%s"})", name, pw);
  const int laenge = snprintf(paket, sizeof(paket),
      "POST /gw.json HTTP/1.1\r\nHost: %s\r\nContent-Type: application/json\r\n"
      "Content-Length: %d\r\nConnection: close\r\n\r\n%s", gw.toString().c_str(), n, body);
  clearMem(body, sizeof(body));
  int gesendet = 0;
  if (n > 0 && n < int(sizeof(body)) && laenge > 0 && laenge < int(sizeof(paket))) {
    while (gesendet < laenge) {
      int rc = send(fd, paket + gesendet, laenge - gesendet, 0);
      if (rc <= 0)
        break;
      gesendet += rc;
    }
  }
  clearMem(paket, sizeof(paket));
  if (gesendet != laenge || !gesendet)
    return false;
  char antwort[13]{};
  const auto bis = millis();
  int empfangen = 0;
  while (empfangen < 12 && millis() - bis < 2500) {
    int rc = recv(fd, antwort + empfangen, 12 - empfangen, 0);
    if (rc <= 0)
      break;
    empfangen += rc;
  }
  int code = 0;
  if (empfangen == 12 && !memcmp(antwort, "HTTP/1.", 7) && antwort[8] == ' ' &&
      isdigit(antwort[9]) && isdigit(antwort[10]) && isdigit(antwort[11]))
    code = atoi(antwort + 9);
  Serial.printf("NETZ POST=1 HTTP=%d\n", code);
  return true;
}

inline void apVersuch(IPAddress gw, int kanal, uint8_t *ap) {
  if (!LokalAP::meldung(gw) || !verbunden(ap))
    return;
  int fehler=0;
  int fd=verbinden(gw,fehler,6668);
  Serial.printf("NETZ AP_TCP=%u FEHLER=%d\n",unsigned(fd>=0),fehler);
  if (fd<0)
    return;
  LokalAP::Verbindung v;
  int r=v.starten(fd);
  Serial.printf("NETZ TLS=%u FEHLER=%d\n",unsigned(r==0),r);
  if (r || !verbunden(ap) || WiFi.gatewayIP()!=gw)
    return;
  if (heim) {
    // Die geprüfte Sitzung bleibt während der Übergabe bestehen. Keine Wiederholung.
    LokalAP::uebergeben(v,wohnung,zugang);
    vergessen();
    return;
  }
  char name[24], pw[33];
  snprintf(name,sizeof(name),"C5-Test-%08lx",(unsigned long)esp_random());
  for (unsigned i=0;i<4;i++)
    snprintf(pw+8*i,9,"%08lx",(unsigned long)esp_random());
  const IPAddress ip(gw[0]==192 ? IPAddress(10,77,66,1) : IPAddress(192,168,77,1));
  bool bereit=WiFi.softAP(name,pw,kanal,false,1) &&
              WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0)) &&
              verbunden(ap) && WiFi.gatewayIP()==gw;
  Serial.printf("NETZ TESTNETZ=%u\n", unsigned(bereit));
  angemeldet = adresse = false;
  wartet=bereit && LokalAP::uebergeben(v,name,pw);
  clearMem(pw,sizeof(pw));
  if (wartet) start=millis();
}

inline void versuch(const String &ssid, int kanal, uint8_t *ap) {
  WiFi.begin(ssid.c_str(), nullptr, kanal, ap);
  const auto seit = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - seit < 8500)
    delay(50);
  IPAddress gw = WiFi.gatewayIP();
  bool link = verbunden(ap);
  Serial.printf("NETZ LINK=%u LOKAL=%u\n", unsigned(link), unsigned(link && lokal(gw)));
  if (!link || !lokal(gw))
    return;
  if (einrichten) {
    apVersuch(gw,kanal,ap);
    clearMem(reinterpret_cast<char *>(LokalAP::inhalt),sizeof(LokalAP::inhalt));
    return;
  }
  int fd = -1;
  for (int i = 1; i <= 3 && fd < 0; ++i) {
    delay(800);
    if (!verbunden(ap) || WiFi.gatewayIP() != gw)
      break;
    int fehler = 0;
    fd = verbinden(gw, fehler);
    Serial.printf("NETZ VERSUCH=%d TCP=%u FEHLER=%d GRUND=%s LINK=%u\n", i, unsigned(fd >= 0),
                  fehler, !fehler ? "OK" : fehler == ECONNREFUSED ? "ABGELEHNT" :
                  fehler == ETIMEDOUT ? "ZEIT" : "SONSTIG", unsigned(verbunden(ap)));
  }
  if (fd < 0) {
    Serial.println("NETZ POST=0");
    return;
  }
  char name[24], pw[33];
  snprintf(name, sizeof(name), "C5-Test-%08lx", (unsigned long)esp_random());
  for (unsigned i = 0; i < 4; ++i)
    snprintf(pw + 8*i, 9, "%08lx", (unsigned long)esp_random());
  const IPAddress lokalIP(gw[0] == 192 ? IPAddress(10,77,66,1) : IPAddress(192,168,77,1));
  bool bereit = WiFi.softAP(name, pw, kanal, false, 1) &&
                WiFi.softAPConfig(lokalIP, lokalIP, IPAddress(255,255,255,0)) &&
                verbunden(ap) && WiFi.gatewayIP() == gw;
  angemeldet = adresse = false;
  wartet = bereit && senden(fd, gw, name, pw);
  clearMem(pw, sizeof(pw));
  close(fd);
  if (!wartet)
    Serial.printf("NETZ TESTNETZ=%u POST=0\n", unsigned(bereit));
  else
    start = millis();
}

inline void pruefen() {
  if (!aktiv)
    return;
  if (wartet) {
    if (millis() - start > 45000 || (angemeldet && adresse)) {
      Serial.printf("NETZ ANMELDUNG=%u DHCP=%u\n", unsigned(angemeldet.load()), unsigned(adresse.load()));
      beenden();
    }
    return;
  }
  if (millis() - start > Einrichtung::fenster) {
    Serial.println("NETZ ZEITENDE");
    beenden();
    return;
  }
  String ssid;
  int kanal = 0;
  uint8_t ap[6]{};
  unsigned anzahl = 0;
  int n = WiFi.scanNetworks(false, false, true, 145);
  for (int i = 0; i < n && i < 256; ++i) {
    if (!passt(WiFi.SSID(i)))
      continue;
    ++anzahl;
    if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN && WiFi.BSSID(i)) {
      ssid = WiFi.SSID(i);
      kanal = WiFi.channel(i);
      memcpy(ap, WiFi.BSSID(i), 6);
    }
  }
  WiFi.scanDelete();
  if (!blinkt && leer < 2) {
    leer = n > 0 && !anzahl ? leer + 1 : 0;
    Serial.printf("NETZ BASIS=%u AP=%u\n", leer, anzahl);
    if (leer == 2)
      Serial.println("NETZ BEREIT");
    return;
  }
  bool modell = false;
  if (anzahl == 1 && kanal && !ssid.isEmpty()) {
    Einrichtung::empfang->clearResults();
    Einrichtung::modellMitDienst.store(0);
    modell = Einrichtung::empfang->start(3, false) && Einrichtung::modellMitDienst.load() != 0;
    Einrichtung::empfang->clearResults();
  }
  treffer = !modell ? 0 : memcmp(zuletzt, ap, 6) ? 1 : treffer + 1;
  memcpy(zuletzt, ap, 6);
  if (++runde % 6 == 0 || anzahl)
    Serial.printf("NETZ RUNDE=%u AP=%u MODELL=%u TREFFER=%u\n", runde, anzahl, unsigned(modell), treffer);
  if (treffer >= (blinkt ? 3u : 2u)) {
    versuch(ssid, kanal, ap);
    if (!wartet)
      beenden();
  }
}
} // namespace Netztest
