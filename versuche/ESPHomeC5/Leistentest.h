#pragma once

#include <cerrno>
#include <cstring>
#include <esp_netif.h>
#include <fcntl.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>
#include <unistd.h>
#include "esphome/components/logger/logger.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace leistentest {
constexpr const char *TAG = "leistentest";
enum class Phase { AUS, WARTEN, ERKANNT, ANTWORT };
inline Phase phase = Phase::AUS;
inline bool bereit = false;
inline uint32_t beginn = 0;
inline int kanal = -1;
inline in_addr ziel{};
inline char zeile[32]{};
inline size_t laenge = 0;

inline void ende() {
  if (kanal >= 0) ::close(kanal);
  kanal = -1;
  phase = Phase::AUS;
  ziel = {};
}

inline void stop() {
  ende();
  bereit = false;
  laenge = 0;
}

inline void start() {
  stop();
  bereit = true;
  ESP_LOGI(TAG, "LSC_BEREIT");
}

inline bool lokal(in_addr adr) {
  auto *netz = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_ip_info_t info{};
  if (!netz || esp_netif_get_ip_info(netz, &info) != ESP_OK) return false;
  const uint32_t ip = ntohl(adr.s_addr);
  const uint32_t maske = info.netmask.addr;
  const bool privat = (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
  return privat && maske && adr.s_addr != info.ip.addr && adr.s_addr != info.gw.addr &&
         (adr.s_addr & maske) == (info.ip.addr & maske) &&
         (adr.s_addr & ~maske) != 0 && (adr.s_addr & ~maske) != ~maske;
}

inline bool oeffnen(uint16_t port) {
  kanal = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in hier{};
  hier.sin_family = AF_INET;
  hier.sin_port = htons(port);
  if (kanal < 0 || ::fcntl(kanal, F_SETFL, O_NONBLOCK) < 0 ||
      ::bind(kanal, reinterpret_cast<sockaddr *>(&hier), sizeof(hier)) != 0) {
    ESP_LOGW(TAG, "LSC_SOCKET_FEHLER");
    ende();
    return false;
  }
  beginn = esphome::millis();
  return true;
}

inline void warte(const char *text) {
  ende();
  if (inet_pton(AF_INET, text, &ziel) != 1 || !lokal(ziel)) {
    ESP_LOGW(TAG, "LSC_ZIEL_UNGUELTIG");
    return;
  }
  if (!oeffnen(6667)) return;
  phase = Phase::WARTEN;
  ESP_LOGI(TAG, "LSC_WARTE");
}

inline void gruen() {
  if (phase != Phase::ERKANNT || esphome::millis() - beginn > 30000 || !lokal(ziel)) {
    ESP_LOGW(TAG, "LSC_GESPERRT");
    ende();
    return;
  }
  if (!oeffnen(4048)) return;
  sockaddr_in dst{};
  dst.sin_family = AF_INET;
  dst.sin_addr = ziel;
  dst.sin_port = htons(4048);
  // DDP v1, Ausgabe 1, RGB mit 8 Bit je Kanal. Nur ein Bild, kein Blinken.
  uint8_t bild[46] = {0x41, 0, 0x0b, 1, 0, 0, 0, 0, 0, 36};
  for (size_t i = 11; i < sizeof(bild); i += 3) bild[i] = 100;
  const uint8_t status[10] = {0x42, 0, 0, 251, 0, 0, 0, 0, 4, 0};
  if (::connect(kanal, reinterpret_cast<sockaddr *>(&dst), sizeof(dst)) != 0 ||
      ::send(kanal, bild, sizeof(bild), 0) != sizeof(bild)) {
    ESP_LOGW(TAG, "LSC_SENDEFEHLER");
    ende();
    return;
  }
  ESP_LOGI(TAG, "LSC_DDP_GESENDET");
  if (::send(kanal, status, sizeof(status), 0) != sizeof(status)) {
    ESP_LOGW(TAG, "LSC_STATUS_FEHLER %d", errno);
    ende();
    return;
  }
  phase = Phase::ANTWORT;
}

inline void befehl() {
  if (strcmp(zeile, "LSC?") == 0) ESP_LOGI(TAG, "LSC_BEREIT");
  else if (strncmp(zeile, "TEST ", 5) == 0) warte(zeile + 5);
  else if (strcmp(zeile, "GRUEN") == 0) gruen();
  else if (strcmp(zeile, "STOPP") == 0) {
    ende();
    ESP_LOGI(TAG, "LSC_STOPP");
  }
}

inline void tick() {
  if (!bereit) return;
  uint8_t c;
  for (int i = 0; i < 80 && esphome::logger::global_logger->console_read(c); ++i) {
    if (c == '\n') {
      if (laenge && laenge < sizeof(zeile)) {
        zeile[laenge] = 0;
        befehl();
      }
      laenge = 0;
    } else if (c != '\r') {
      if (c < 32 || c > 126) laenge = sizeof(zeile);
      else if (laenge < sizeof(zeile)) zeile[laenge++] = c;
    }
  }
  if (phase == Phase::AUS) return;
  const uint32_t jetzt = esphome::millis();
  if (jetzt - beginn > (phase == Phase::ANTWORT ? 4500 : 30000)) {
    if (phase == Phase::ANTWORT) ESP_LOGI(TAG, "LSC_KEIN_DDP_STATUS");
    else ESP_LOGI(TAG, "LSC_ZEIT_ABGELAUFEN");
    ende();
    return;
  }
  if (kanal < 0) return;
  sockaddr_in quelle{};
  socklen_t len = sizeof(quelle);
  uint8_t daten[1100];
  const int n = ::recvfrom(kanal, daten, sizeof(daten), 0, reinterpret_cast<sockaddr *>(&quelle), &len);
  if (n < 0) {
    if (errno == EWOULDBLOCK || errno == EAGAIN) return;
    if (errno == ECONNREFUSED) ESP_LOGW(TAG, "LSC_ABGELEHNT");
    else ESP_LOGW(TAG, "LSC_EMPFANGSFEHLER %d", errno);
    ende();
    return;
  }
  if (quelle.sin_addr.s_addr != ziel.s_addr) return;
  // Nur Quelladresse und Tuya-Rahmen. Modell und Gerätekennung separat prüfen.
  if (phase == Phase::WARTEN && n > 20 &&
      (!memcmp(daten, "\0\0\x66\x99", 4) || !memcmp(daten, "\0\0\x55\xaa", 4))) {
    ::close(kanal);
    kanal = -1;
    phase = Phase::ERKANNT;
    beginn = jetzt;
    ESP_LOGI(TAG, "LSC_TUYA");
  } else if (phase == Phase::ANTWORT && n > 10 && (daten[0] & 0xc4) == 0x44 &&
             daten[3] == 251 && (daten[8] * 256 + daten[9]) == n - 10) {
    ESP_LOGI(TAG, "LSC_DDP_STATUS");
    ende();
  }
}
}  // namespace leistentest
