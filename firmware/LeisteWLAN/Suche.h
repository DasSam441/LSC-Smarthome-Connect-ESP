#pragma once

// Empfang von Einrichtungs-Hinweisen. Kein automatischer Verbindungsaufbau.
// Der C5 meldet nur Merkmale, keine Adressen, Netzwerknamen oder Rohdaten.
#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <atomic>

namespace Einrichtung {
constexpr char produkt[] = "zptxb3enehf8a1uz";
constexpr uint32_t fenster = 5 * 60 * 1000;
constexpr uint32_t aktuell = 16000;
constexpr uint32_t runde = 12000;
inline std::atomic<uint32_t> tuyaZeit{0}, modellZeit{0}, modellMitDienst{0};
inline uint32_t apZeit, start, letzterVersuch, runden, apRunden;
inline uint8_t vergleich[6];
inline bool gesetzt;
inline uint32_t gleich, aehnlich, marke, offenerAP;

inline void alteAdresse(const char *text) {
  gesetzt = false;
  memset(vergleich, 0, sizeof(vergleich));
  gleich = aehnlich = 0;
  if (strlen(text) != 12) {
    Serial.println("VERGLEICH FEHLER");
    return;
  }
  for (int i = 0; i < 6; i++) {
    if (!isxdigit(text[i * 2]) || !isxdigit(text[i * 2 + 1])) {
      memset(vergleich, 0, sizeof(vergleich));
      Serial.println("VERGLEICH FEHLER");
      return;
    }
    const char teil[3] = {text[i * 2], text[i * 2 + 1], 0};
    vergleich[i] = strtoul(teil, nullptr, 16);
  }
  gesetzt = true;
  Serial.println("VERGLEICH IM RAM");
}
// Nur während LICHTPROFIL die gerade sichtbare eigene Leiste zuordnen.
inline bool profilSuche, eindeutig, gefunden;
inline uint8_t adressart;
inline BLEAddress profilZiel;
inline BLEScan *empfang;
inline bool aktiv, wifiSuche, hatWlanGestartet;

inline bool frisch(uint32_t t, uint32_t jetzt) {
  return t && uint32_t(jetzt - t) < aktuell;
}

class Hinweis : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice geraet) override {
    const uint8_t *p = geraet.getPayload();
    size_t n = geraet.getPayloadLength();
    if (!p || !n)
      return;
    bool dienst = false;
    for (size_t i = 0; i < n;) {
      const uint8_t len = p[i++];
      if (!len || len > n - i)
        break;
      const uint8_t typ = p[i];
      if (typ == 0x02 || typ == 0x03 || typ == 0x16) {
        const size_t ende = typ == 0x16 ? min(size_t(len), size_t(3)) : size_t(len);
        for (size_t k = 1; k + 1 < ende; k += 2) {
          if (p[i + k] == 0x50 && p[i + k + 1] == 0xfd)
            dienst = true;
        }
      }
      i += len;
    }
    const auto zeit = millis();
    if (dienst)
      tuyaZeit.store(zeit);
    for (size_t i = 0; i + sizeof(produkt) - 1 <= n; ++i) {
      if (!memcmp(p + i, produkt, sizeof(produkt) - 1)) {
        modellZeit.store(zeit);
        if (dienst) {
          modellMitDienst.store(zeit);
          if (profilSuche) {
            auto adresse = geraet.getAddress();
            if (gefunden && (!(profilZiel == adresse) || adressart != geraet.getAddressType()))
              eindeutig = false;
            profilZiel = adresse;
            adressart = geraet.getAddressType();
            gefunden = true;
          }
        }
        break;
      }
    }
  }
};

inline void status() {
  const uint32_t jetzt = millis();
  Serial.printf("SUCHE %s BLE=%u AP=%u MODELL=%u BLE_RUNDEN=%lu AP_RUNDEN=%lu MATCH=%u HINWEIS=%u "
                "LSC=%u OFFEN=%u\n",
                aktiv ? "AKTIV" : "STOPP", unsigned(frisch(tuyaZeit.load(), jetzt)),
                unsigned(frisch(apZeit, jetzt)), unsigned(frisch(modellZeit.load(), jetzt)),
                (unsigned long)runden, (unsigned long)apRunden, unsigned(frisch(gleich, jetzt)),
                unsigned(frisch(aehnlich, jetzt)), unsigned(frisch(marke, jetzt)),
                unsigned(frisch(offenerAP, jetzt)));
}
inline void beenden() {
  gesetzt = false;
  memset(vergleich, 0, sizeof(vergleich));
  if (!aktiv)
    return;
  aktiv = false;
  if (empfang && empfang->isScanning())
    empfang->stop();
  if (hatWlanGestartet)
    WiFi.mode(WIFI_OFF);
  WiFi.scanDelete();
  wifiSuche = false;
  hatWlanGestartet = false;
}

inline bool scanner(bool aktivSuchen) {
  static Hinweis hinweis;
  if (!empfang) {
    BLEDevice::init("");
    empfang = BLEDevice::getScan();
    if (!empfang)
      return false;
    empfang->setAdvertisedDeviceCallbacks(&hinweis, true, false);
    empfang->setInterval(110);
  }
  empfang->setActiveScan(aktivSuchen);
  empfang->setWindow(aktivSuchen ? 95 : 80);
  return true;
}

inline void beginnen() {
  if (aktiv) {
    status();
    return;
  }
  if (WiFi.getMode() != WIFI_OFF) {
    Serial.println("WLAN BEREITS AKTIV");
    return;
  }
  if (!scanner(false)) {
    Serial.println("BLE FEHLER");
    return;
  }
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) {
    Serial.println("WLAN FEHLER");
    return;
  }
  hatWlanGestartet = true;
  apZeit = gleich = aehnlich = marke = offenerAP = 0;
  tuyaZeit.store(0);
  modellZeit.store(0);
  runden = apRunden = 0;
  start = millis();
  letzterVersuch = start - runde;
  aktiv = true;
  status();
}

inline void pruefen() {
  if (!aktiv)
    return;
  uint32_t jetzt = millis();
  if (jetzt - start >= fenster) {
    beenden();
    return;
  }
  if (wifiSuche) {
    int anzahl = WiFi.scanComplete();
    if (anzahl == WIFI_SCAN_RUNNING)
      return;
    if (anzahl >= 0) {
      ++apRunden;
      for (int i = 0; i < anzahl && i < 256; ++i) {
        String name = WiFi.SSID(i);
        name.toLowerCase();
        if (name.startsWith("smartlife-") || name.startsWith("smartlife_") ||
            name.startsWith("lsc-") || name.startsWith("lsc_") || name.startsWith("tuya-") ||
            name.startsWith("tuya_")) {
          apZeit = jetzt;
          if (name.startsWith("lsc"))
            marke = jetzt;
          if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN)
            offenerAP = jetzt;
          const uint8_t *bssid = WiFi.BSSID(i);
          if (gesetzt && bssid) {
            if (!memcmp(vergleich, bssid, 6))
              gleich = jetzt;
            // Von einigen Modulen wird nur das lokale Adressbit geändert.
            else if ((vergleich[0] ^ bssid[0]) == 2 && !memcmp(vergleich + 1, bssid + 1, 5))
              aehnlich = jetzt;
          }
        }
      }
    }
    WiFi.scanDelete();
    wifiSuche = false;
    if (empfang->start(5, nullptr, false))
      ++runden;
    return;
  }
  if (jetzt - letzterVersuch >= runde && !empfang->isScanning()) {
    letzterVersuch = jetzt;
    empfang->clearResults();
    int rc = WiFi.scanNetworks(true, false, true, 130);
    wifiSuche = rc != WIFI_SCAN_FAILED;
    if (!wifiSuche && empfang->start(5, nullptr, false))
      ++runden;
  }
}
} // namespace Einrichtung
