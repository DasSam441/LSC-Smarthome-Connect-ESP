// Eigenständiger ESP32-C5. Ausschließlich WLAN zur Leiste.
// Keine Taster, externen Datenpins oder automatischen Schaltbefehle.
// LynkTuyaLocal 1.1.0, Empfangspuffer für längere Statusmeldungen erweitert.
#include <Arduino.h>
#include <WiFi.h>
#include <sys/time.h>
#define LYNKTUYA_DEBUG 0
#include "LynkTuya.h"
#include "Suche.h"
SET_LOOP_TASK_STACK_SIZE(16384);
static IPAddress ziel;
static bool zielGesetzt;

static bool privatesZiel(const IPAddress &ip) {
  return ip[0] == 10 || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) ||
         (ip[0] == 192 && ip[1] == 168);
}
static char zeile[113], netz[33], key[17];
static size_t pos;
static bool zuLang;
enum class Eingabe : uint8_t { Befehl, Netzname, Passwort, Schluessel };
static Eingabe eingabe = Eingabe::Befehl;
static uint32_t wartetSeit;

static void clearMem(char *s, size_t n) {
  volatile char *p = s;
  while (n--)
    *p++ = 0;
}

static void status() {
  Serial.printf("LSC-C5 WLAN=%s KEY=%s ZEIT=%s ZIEL=%s\n",
                WiFi.status() == WL_CONNECTED ? "OK" : "FEHLT", key[0] ? "GESETZT" : "FEHLT",
                time(nullptr) > 1700000000 ? "OK" : "FEHLT", zielGesetzt ? "OK" : "FEHLT");
}
// -1 liest nur den Schaltzustand. 0 und 1 erfordern eine aktuelle Uhrzeit.
// Ein erfolgreicher Schreibaufruf reicht nicht aus. Den Zustand erneut abfragen.
static void schalten(int wert, const char *farbe) {
  if (!zielGesetzt) {
    Serial.println("KEIN ZIEL");
    return;
  }
  if (!key[0]) {
    Serial.println("KEIN SCHLUESSEL");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("KEIN WLAN");
    return;
  }
  if (wert >= 0 && time(nullptr) < 1700000000) {
    Serial.println("KEINE ZEIT");
    return;
  }
  IPAddress ip = WiFi.localIP(), maske = WiFi.subnetMask();
  if (ziel == ip || ziel == WiFi.gatewayIP() || ziel == WiFi.broadcastIP() ||
      ziel == WiFi.networkID()) {
    Serial.println("ZIEL UNGUELTIG");
    return;
  }
  for (int i = 0; i < 4; i++)
    if ((ip[i] & maske[i]) != (ziel[i] & maske[i])) {
      Serial.println("ZIEL NICHT IM LOKALEN NETZ");
      return;
    }
  LynkTuyaDevice<TUYA_V35> leiste(ziel, key);
  leiste.setTimeout(3000);
  bool an = false;
  if (!leiste.getRelayState(an, "20", false)) {
    leiste.closeConnection();
    Serial.println("KEIN GUELTIGER STATUS - KEIN SCHALTBEFEHL");
    return;
  }
  if (wert >= 0) {
    bool ok = an == bool(wert) || leiste.setDps("20", bool(wert), false);
    if (ok && farbe) {
      ok = leiste.setDps("21", "colour", false) && leiste.setDps("24", farbe, false);
    }
    delay(350);
    bool gelesen = leiste.getRelayState(an, "20", false);
    leiste.closeConnection();
    if (!ok || !gelesen || bool(wert) != an) {
      Serial.println("NICHT BESTAETIGT");
      return;
    }
    if (farbe) {
      String meldung = leiste.lastJson();
      meldung.toLowerCase();
      meldung.replace(" ", "");
      if (meldung.indexOf(String("\"24\":\"") + farbe + "\"") < 0 ||
          meldung.indexOf("\"21\":\"colour\"") < 0) {
        Serial.println("FARBE NICHT BESTAETIGT");
        return;
      }
    }
  } else
    leiste.closeConnection();
  Serial.println(farbe ? "FARBE GEMELDET" : (an ? "LEISTE AN" : "LEISTE AUS"));
}

static void verarbeiten() {
  wartetSeit = millis();
  if (zuLang) {
    if (eingabe == Eingabe::Schluessel || !strncmp(zeile, "ZIEL", 4)) {
      clearMem(key, sizeof(key));
      zielGesetzt = false;
    }
    eingabe = Eingabe::Befehl;
    clearMem(netz, sizeof(netz));
    Serial.println("ZU LANG");
    return;
  }
  if (eingabe == Eingabe::Netzname) {
    if (!pos || pos > 32) {
      eingabe = Eingabe::Befehl;
      Serial.println("NAME UNGUELTIG");
      return;
    }
    memcpy(netz, zeile, pos + 1);
    eingabe = Eingabe::Passwort;
    Serial.println("PASSWORT");
    return;
  }
  if (eingabe == Eingabe::Passwort) {
    eingabe = Eingabe::Befehl;
    if (pos >= 8 && pos <= 63) {
      WiFi.persistent(false);
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      WiFi.begin(netz, zeile);
      Serial.println("WLAN START");
    } else
      Serial.println("PASSWORT UNGUELTIG");
    clearMem(netz, sizeof(netz));
    return;
  }
  if (eingabe == Eingabe::Schluessel) {
    eingabe = Eingabe::Befehl;
    clearMem(key, sizeof(key));
    if (pos != 16) {
      Serial.println("KEY UNGUELTIG");
      return;
    }
    memcpy(key, zeile, 16);
    Serial.println("KEY IM RAM");
    return;
  }
  if (!pos)
    return;
  if (!strcmp(zeile, "STATUS"))
    status();
  else if (!strncmp(zeile, "VERGLEICH ", 10))
    Einrichtung::alteAdresse(zeile + 10);
  else if (!strcmp(zeile, "FINDEN"))
    Einrichtung::beginnen();
  else if (!strcmp(zeile, "FUNK"))
    Einrichtung::status();
  else if (!strcmp(zeile, "STOPP")) {
    Einrichtung::beenden();
    Einrichtung::status();
  } else if (Einrichtung::aktiv && strcmp(zeile, "LOESCHEN")) {
    Serial.println("ERST SUCHE STOPPEN");
  } else if (!strncmp(zeile, "ZIEL", 4)) {
    // Ein neues Ziel erfordert immer eine neue Eingabe des zugehörigen Schlüssels.
    clearMem(key, sizeof(key));
    zielGesetzt = false;
    IPAddress adresse;
    if (pos > 5 && zeile[4] == ' ' && adresse.fromString(zeile + 5) &&
        adresse.toString() == (zeile + 5) && adresse.type() == IPv4 && privatesZiel(adresse)) {
      ziel = adresse;
      zielGesetzt = true;
      Serial.println("ZIEL OK");
    } else
      Serial.println("ZIEL UNGUELTIG");
  } else if (!strcmp(zeile, "WLAN")) {
    clearMem(key, sizeof(key));
    zielGesetzt = false;
    if (WiFi.getMode() != WIFI_OFF)
      WiFi.mode(WIFI_OFF);
    eingabe = Eingabe::Netzname;
    Serial.println("NETZNAME");
  } else if (!strcmp(zeile, "KEY")) {
    clearMem(key, sizeof(key));
    if (!zielGesetzt) {
      Serial.println("KEIN ZIEL");
      return;
    }
    eingabe = Eingabe::Schluessel;
    Serial.println("LOCAL KEY");
  } else if (!strcmp(zeile, "LOESCHEN")) {
    Einrichtung::beenden();
    clearMem(key, sizeof(key));
    clearMem(netz, sizeof(netz));
    zielGesetzt = false;
    if (WiFi.getMode() != WIFI_OFF)
      WiFi.mode(WIFI_OFF);
    Serial.println("GELOESCHT");
  } else if (!strncmp(zeile, "ZEIT ", 5)) {
    char *ende = nullptr;
    unsigned long t = strtoul(zeile + 5, &ende, 10);
    if (t > 1700000000UL && t < 4102444800UL && !*ende) {
      timeval jetzt = {(time_t)t, 0};
      Serial.println(settimeofday(&jetzt, nullptr) == 0 ? "ZEIT OK" : "ZEIT FEHLER");
    } else
      Serial.println("ZEIT UNGUELTIG");
  } else if (!strcmp(zeile, "LESEN"))
    schalten(-1, nullptr);
  else if (!strcmp(zeile, "AN"))
    schalten(1, nullptr);
  else if (!strcmp(zeile, "AUS"))
    schalten(0, nullptr);
  else if (!strcmp(zeile, "ROT"))
    schalten(1, "000003e801f4");
  else if (!strcmp(zeile, "GRUEN"))
    schalten(1, "007803e801f4");
  else if (!strcmp(zeile, "BLAU"))
    schalten(1, "00f003e801f4");
  else
    Serial.println("UNBEKANNT");
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  Einrichtung::pruefen();
  if ((eingabe != Eingabe::Befehl || pos || zuLang) && millis() - wartetSeit > 60000) {
    eingabe = Eingabe::Befehl;
    pos = 0;
    zuLang = false;
    clearMem(netz, sizeof(netz));
    clearMem(zeile, sizeof(zeile));
  }
  while (Serial.available()) {
    int c = Serial.read();
    wartetSeit = millis();
    if (c == '\r')
      continue;
    if (c == '\n') {
      zeile[pos] = 0;
      verarbeiten();
      clearMem(zeile, sizeof(zeile));
      pos = 0;
      zuLang = false;
    } else if (c > 0 && pos + 1 < sizeof(zeile))
      zeile[pos++] = char(c);
    else
      zuLang = true;
  }
  delay(3);
}
