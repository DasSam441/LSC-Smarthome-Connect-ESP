#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// LSC 3200654.1, Datenpunkte aus lsc_neon_ledstrip.yaml von tuya-local.
// Derselbe Datensatz geht an die Vorschau und an die autorisierte LAN-Sitzung.
namespace Licht {
enum class Art { Lesen, Schalten, Farbe, Weiss };
struct Befehl {
  Art art = Art::Lesen;
  bool an = false;
  unsigned helligkeit = 0;
  char hsv[13]{};
  char dps[80]{};
};

inline int ziffer(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

inline bool rgb(const char *text, Befehl &b) {
  if (*text != '#' || strlen(text) != 7) return false;
  int rgb[3]{};
  for (int i = 0; i < 6; ++i) {
    int v = ziffer(text[i + 1]);
    if (v < 0) return false;
    rgb[i / 2] = rgb[i / 2] * 16 + v;
  }
  int r = rgb[0], g = rgb[1], blau = rgb[2];
  int oben = r > g ? r : g, unten = r < g ? r : g;
  if (blau > oben) oben = blau;
  if (blau < unten) unten = blau;
  if (!oben) {
    b.art = Art::Schalten;
    b.an = false;
    return true;
  }
  int d = oben - unten;
  int winkel = 0;
  if (d) {
    if (r == oben) winkel = g - blau;
    else if (g == oben) winkel = 2 * d + blau - r;
    else winkel = 4 * d + r - g;
    if (winkel < 0) winkel += 6 * d;
    winkel = 60 * winkel / d;
  }
  b.art = Art::Farbe;
  b.an = true;
  snprintf(b.hsv, sizeof(b.hsv), "%04x%04x%04x", unsigned(uint16_t(winkel)),
           unsigned(uint16_t(1000 * d / oben)), unsigned(uint16_t(1000 * oben / 255)));
  return true;
}

inline bool parse(const char *zeile, Befehl &b) {
  b = Befehl{};
  if (!strcmp(zeile, "LESEN")) return true;
  if (!strcmp(zeile, "AN") || !strcmp(zeile, "AUS")) {
    b.art = Art::Schalten;
    b.an = !strcmp(zeile, "AN");
  } else if (!strncmp(zeile, "FARBE ", 6)) {
    if (!rgb(zeile + 6, b)) return false;
  } else if (!strncmp(zeile, "WEISS ", 6)) {
    const char *zahl = zeile + 6;
    if (!*zahl || strlen(zahl) > 3) return false;
    unsigned prozent = 0;
    while (*zahl) {
      if (*zahl < '0' || *zahl > '9') return false;
      prozent = prozent * 10 + unsigned(*zahl++ - '0');
    }
    if (!prozent || prozent > 100) return false;
    b.art = Art::Weiss;
    b.an = true;
    b.helligkeit = prozent * 10;
  } else {
    unsigned grad;
    if (!strcmp(zeile, "ROT")) grad = 0;
    else if (!strcmp(zeile, "GELB")) grad = 60;
    else if (!strcmp(zeile, "GRUEN")) grad = 120;
    else if (!strcmp(zeile, "BLAU")) grad = 240;
    else return false;
    b.art = Art::Farbe;
    b.an = true;
    snprintf(b.hsv, sizeof(b.hsv), "%04x03e801f4", grad);
  }
  int n;
  if (b.art == Art::Farbe)
    n = snprintf(b.dps, sizeof(b.dps), R"({"20":true,"21":"colour","24":"%s"})", b.hsv);
  else if (b.art == Art::Weiss)
    n = snprintf(b.dps, sizeof(b.dps), R"({"20":true,"21":"white","22":%u})", b.helligkeit);
  else
    n = snprintf(b.dps, sizeof(b.dps), R"({"20":%s})", b.an ? "true" : "false");
  return n > 0 && n < int(sizeof(b.dps));
}
} // namespace Licht
