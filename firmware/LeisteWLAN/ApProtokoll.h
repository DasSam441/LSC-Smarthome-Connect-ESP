#pragma once
// Lokale Einrichtung einer eigenen LSC im aktiven Einrichtungsmodus.
// Entspricht den AP-Nachrichten in TuyaOpen, ap_netcfg.c, und TuyaOpen-Core,
// tuya_protocol.h. Standardprofil ohne Geräte-PIN. WLAN-Daten nur über TLS.
#include <WiFiUdp.h>
#include <mbedtls/gcm.h>
#include <mbedtls/ssl.h>
#include <mbedtls/net_sockets.h>
#include <cJSON.h>
#include "ProvisionSDK.h"

namespace LokalAP {
constexpr size_t maxRahmen = 1536;
constexpr uint32_t anzeige = 0x11, setzen = 0x14, frage = 0x1e;
inline uint8_t rahmen[maxRahmen], inhalt[maxRahmen];
inline char identitaet[66];
inline uint32_t nr(const uint8_t *p) {
  uint32_t v;
  memcpy(&v, p, 4);
  return ntohl(v);
}
inline void setze(uint8_t *p, uint32_t n) {
  n = htonl(n);
  memcpy(p, &n, 4);
}

inline bool lesen(size_t n, uint32_t typ) {
  if (n < 54 || n > sizeof(rahmen) || nr(rahmen) != 0x6699 ||
      nr(rahmen + 10) != typ || nr(rahmen + 14) != n - 22 || nr(rahmen+n-4) != 0x9966)
    return false;
  size_t len = n - 50;
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  bool ok = !mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, ApSDK::protokoll, 128) &&
            !mbedtls_gcm_auth_decrypt(&g, len, rahmen + 18, 12, rahmen + 4, 14,
                                      rahmen + 30 + len, 16, rahmen + 30, inhalt);
  mbedtls_gcm_free(&g);
  inhalt[len] = 0;
  return ok;
}

inline size_t packen(uint32_t typ, const char *json) {
  size_t len = strlen(json);
  if (!len || len + 50 > sizeof(rahmen))
    return 0;
  setze(rahmen, 0x6699);
  rahmen[4] = rahmen[5] = 0;
  setze(rahmen + 6, 1);
  setze(rahmen + 10, typ);
  setze(rahmen + 14, len + 28);
  esp_fill_random(rahmen + 18, 12);
  mbedtls_gcm_context g;
  mbedtls_gcm_init(&g);
  bool ok = !mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, ApSDK::protokoll, 128) &&
            !mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, len, rahmen + 18, 12,
                rahmen + 4, 14, reinterpret_cast<const uint8_t *>(json), rahmen + 30, 16,
                rahmen + 30 + len);
  mbedtls_gcm_free(&g);
  setze(rahmen + 46 + len, 0x9966);
  return ok ? len + 50 : 0;
}

inline const char* textfeld(cJSON *json, const char *k) {
  const char *wert = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json,k));
  return wert ? wert : "";
}

inline bool geraet(IPAddress gw, bool antwort) {
  if (nr(inhalt) != 0)
    return false;
  cJSON *obj = cJSON_Parse(reinterpret_cast<char *>(inhalt + 4));
  if (!obj)
    return false;
  cJSON *d = antwort ? cJSON_GetObjectItemCaseSensitive(obj,"data") : obj;
  auto *aktiv = cJSON_GetObjectItemCaseSensitive(d,"active");
  auto *art = cJSON_GetObjectItemCaseSensitive(d,"apConfigType");
  bool frei = cJSON_IsFalse(aktiv) || (cJSON_IsNumber(aktiv) && aktiv->valuedouble==0);
  bool lokal = gw.toString() == textfeld(d,"ip");
  bool v35 = !strcmp(textfeld(d,"version"),"3.5");
  bool standard = cJSON_IsNumber(art) && art->valuedouble == 1;
  const char *id = textfeld(d,"uuid");
  bool gueltig = strlen(id) >= 8 && strlen(id) < sizeof(identitaet);
  bool gleich = !identitaet[0] || !strcmp(id,identitaet);
  Serial.printf("NETZ FREI=%u LOKAL=%u V35=%u STANDARD=%u ID=%u GLEICH=%u\n",
       unsigned(frei),unsigned(lokal),unsigned(v35),unsigned(standard),unsigned(gueltig),unsigned(gleich));
  bool ok = frei && lokal && v35 && standard && gueltig && gleich &&
            (!antwort || !strcmp(textfeld(obj,"reqType"),"query_dev_rpt"));
  if (ok)
    strlcpy(identitaet,id,sizeof(identitaet));
  cJSON_Delete(obj);
  return ok;
}

inline bool meldung(IPAddress gw) {
  ApSDK::ap_app_key_make(ApSDK::protokoll);
  WiFiUDP udp;
  if (!udp.begin(6667))
    return false;
  uint32_t t = millis();
  int passend=0, empfangen=0;
  while (millis()-t < 8500 && passend < 2) {
    int n = udp.parsePacket();
    if (!n) {
      delay(12);
      continue;
    }
    bool quelle = udp.remoteIP() == gw;
    int gelesen = udp.read(rahmen, sizeof(rahmen));
    udp.clear();
    if (!quelle || gelesen != n || n < 18)
      continue;
    ++empfangen;
    bool format = nr(rahmen)==0x6699;
    bool ap = format && nr(rahmen+10)==anzeige;
    bool korrekt = ap && lesen(n,anzeige);
    if (empfangen <= 2)
      Serial.printf("NETZ MELDUNG=1 LPV35=%u AP=%u GEPRUEFT=%u\n",unsigned(format),unsigned(ap),unsigned(korrekt));
    if (korrekt) {
      if (!geraet(gw,false)) {
        passend=0;
        break;
      }
      ++passend;
    }
  }
  udp.stop();
  Serial.printf("NETZ LOKALE_MELDUNGEN=%d PASSEND=%d\n",empfangen,passend);
  return passend == 2;
}

inline int zufall(void*, unsigned char *p, size_t n) {
  esp_fill_random(p,n);
  return 0;
}

struct Verbindung {
  mbedtls_net_context net;
  mbedtls_ssl_context ssl;
  mbedtls_ssl_config cfg;
  Verbindung() {
    mbedtls_net_init(&net);
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&cfg);
  }
  ~Verbindung() {
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&cfg);
    mbedtls_net_free(&net);
  }
  static bool wieder(int r) {
    if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE)
      return false;
    delay(5);
    return true;
  }
  int starten(int fd) {
    net.fd=fd;
    // TuyaOpen akzeptiert die TCP-Verbindung, startet aber selbst als TLS-Client.
    // Auf dem bestehenden Socket muss deshalb zuerst das ClientHello der Leiste eintreffen.
    uint8_t anfang[6]{};
    int laenge = recv(fd, anfang, sizeof(anfang), MSG_PEEK);
    bool hello = laenge >= 6 && anfang[0] == 22 && anfang[1] == 3 && anfang[5] == 1;
    Serial.printf("NETZ CLIENTHELLO=%u\n",unsigned(hello));
    if (!hello) return MBEDTLS_ERR_SSL_UNEXPECTED_MESSAGE;
    int r=mbedtls_net_set_nonblock(&net);
    if (r) return r;
    r=mbedtls_ssl_config_defaults(&cfg, MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_STREAM,
                                  MBEDTLS_SSL_PRESET_DEFAULT);
    if (r) return r;
    mbedtls_ssl_conf_rng(&cfg,zufall,nullptr);
    static const int suites[]={MBEDTLS_TLS_ECDHE_PSK_WITH_AES_128_CBC_SHA256,0};
    mbedtls_ssl_conf_ciphersuites(&cfg,suites);
    mbedtls_ssl_conf_max_tls_version(&cfg,MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_min_tls_version(&cfg,MBEDTLS_SSL_VERSION_TLS1_2);
    r=mbedtls_ssl_conf_psk(&cfg, ApSDK::standardProfil,sizeof(ApSDK::standardProfil)-1,
                           ApSDK::standardIdentitaet,sizeof(ApSDK::standardIdentitaet)-1);
    if (r) return r;
    if ((r=mbedtls_ssl_setup(&ssl,&cfg))) return r;
    mbedtls_ssl_set_bio(&ssl,&net,mbedtls_net_send,mbedtls_net_recv,nullptr);
    auto t=millis();
    do { r=mbedtls_ssl_handshake(&ssl); } while (wieder(r) && millis()-t < 8500);
    return r;
  }
  bool senden(uint32_t typ,const char *json) {
    size_t n=packen(typ,json);
    if (!n) return false;
    const auto t=millis();
    int r;
    do { r=mbedtls_ssl_write(&ssl,rahmen,n); } while (wieder(r) && millis()-t < 3500);
    return r==int(n);
  }
  bool antwort(uint32_t typ) {
    size_t soll=18, pos=0;
    auto t=millis();
    while (millis()-t < 5000 && pos < soll) {
      int r=mbedtls_ssl_read(&ssl,rahmen+pos,soll-pos);
      if (wieder(r)) continue;
      if (r<=0) return false;
      pos+=r;
      if (pos==18) {
        uint32_t laenge = nr(rahmen+14);
        if (nr(rahmen)!=0x6699 || laenge<32 || laenge>sizeof(rahmen)-22)
          return false;
        soll=laenge+22;
      }
    }
    return pos==soll && lesen(pos,typ);
  }
};

inline bool uebergeben(Verbindung &v,const char *name,const char *kennwort) {
  char json[512]{};
  cJSON *daten=cJSON_CreateObject();
  if (!daten) return false;
  bool fertig=cJSON_AddStringToObject(daten,"ssid",name) &&
              cJSON_AddStringToObject(daten,"passwd",kennwort) &&
              cJSON_PrintPreallocated(daten,json,sizeof(json),false);
  cJSON *pw=cJSON_GetObjectItemCaseSensitive(daten,"passwd");
  if (pw && pw->valuestring)
    clearMem(pw->valuestring,strlen(pw->valuestring));
  cJSON_Delete(daten);
  bool gesendet=fertig && v.senden(setzen,json);
  clearMem(json,sizeof(json));
  Serial.printf("NETZ TLS_GESENDET=%u\n",unsigned(gesendet));
  if (!gesendet) return false;
  bool bestaetigt=v.antwort(setzen);
  Serial.printf("NETZ AP_ANTWORT=%u ANGENOMMEN=%u\n",unsigned(bestaetigt),
                unsigned(bestaetigt && nr(inhalt)==0));
  return true;
}
} // namespace LokalAP
