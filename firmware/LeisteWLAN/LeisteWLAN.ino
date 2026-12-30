// Eigenständiger ESP32-C5. Ausschließlich WLAN zur Leiste.
// Keine Taster oder externen Datenpins. Rennsignale nur nach Einrichtung.
// LynkTuyaLocal 1.1.0, Empfangspuffer für längere Statusmeldungen erweitert.
#include <Arduino.h>
#include <WiFi.h>
#include <sys/time.h>
#define LYNKTUYA_DEBUG 0
#include "LynkTuya.h"
#include "Suche.h"
#include "Lichtprofil.h"
#include "Licht.h"
SET_LOOP_TASK_STACK_SIZE(24576);
static IPAddress ziel;
static bool zielGesetzt;

static bool privatesZiel(const IPAddress &ip) {
  return ip[0] == 10 || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) ||
         (ip[0] == 192 && ip[1] == 168);
}
static char zeile[113], netz[33], key[17];
static size_t pos;
static bool zuLang, zurLeiste;
enum class Eingabe : uint8_t { Befehl, Netzname, Passwort, Schluessel };
static Eingabe eingabe = Eingabe::Befehl;
static uint32_t wartetSeit;

static void clearMem(char *s, size_t n) {
  volatile char *p = s;
  while (n--)
    *p++ = 0;
}

#include "Netztest.h"
#include "WlanProfil.h"
#include "LeistenSpeicher.h"
#include "Geraete.h"
#include "WebZentrale.h"

static void status() {
  Serial.printf("LSC-C5 WLAN=%s KEY=%s ZEIT=%s ZIEL=%s\n",
                WiFi.status() == WL_CONNECTED ? "OK" : "FEHLT", key[0] ? "GESETZT" : "FEHLT",
                time(nullptr) > 1700000000 ? "OK" : "FEHLT", zielGesetzt ? "OK" : "FEHLT");
}
static bool bestaetigt(const String &meldung, const Licht::Befehl &b) {
  cJSON *obj = cJSON_Parse(meldung.c_str());
  if (!obj) return false;
  cJSON *dps = cJSON_GetObjectItemCaseSensitive(obj, "dps");
  if (!dps) dps = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(obj, "data"), "dps");
  cJSON *an = cJSON_GetObjectItemCaseSensitive(dps, "20");
  bool ok = cJSON_IsBool(an) && bool(cJSON_IsTrue(an)) == b.an;
  const char *modus = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(dps,"21"));
  if (b.art == Licht::Art::Farbe) {
    const char *hsv = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(dps,"24"));
    ok = ok && modus && !strcmp(modus,"colour") && hsv && !strcasecmp(hsv,b.hsv);
  } else if (b.art == Licht::Art::Weiss) {
    cJSON *wert = cJSON_GetObjectItemCaseSensitive(dps,"22");
    ok = ok && modus && !strcmp(modus,"white") && cJSON_IsNumber(wert) && wert->valuedouble == b.helligkeit;
  }
  cJSON_Delete(obj);
  return ok;
}

static void schalten(const Licht::Befehl &b, bool speichern) {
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
  if (b.art != Licht::Art::Lesen && time(nullptr) < 1700000000) {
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
  Zuhause::trenneLeuchten();
  LynkTuyaDevice<TUYA_V35> leiste(ziel, key);
  leiste.setTimeout(3000);
  bool an = false;
  if (!leiste.getRelayState(an, "20", false)) {
    leiste.closeConnection();
    Serial.println("KEIN GUELTIGER STATUS - KEIN SCHALTBEFEHL");
    return;
  }
  if (b.art == Licht::Art::Lesen) {
    leiste.closeConnection();
    if (speichern)
      Serial.println(LeistenSpeicher::sichern() ? "LEISTE GESICHERT" : "LEISTE SPEICHERFEHLER");
    else
      Serial.println(an ? "LEISTE AN" : "LEISTE AUS");
    return;
  }
  // Funktionswechsel, Farbe und Einschalten zusammen senden. Keine Wiederholung
  // des Schreibbefehls bei einer verzögerten oder fehlenden Bestätigung.
  bool ok = bestaetigt(leiste.lastJson(), b);
  if (!ok && leiste.setLightDps(b.dps)) {
    for (unsigned pause : {0u, 100u, 400u, 1000u}) {
      if (pause) delay(pause);
      if (!leiste.getStatus(false)) break;
      if (bestaetigt(leiste.lastJson(), b)) {
        ok = true;
        break;
      }
    }
  }
  leiste.closeConnection();
  if (!ok) Serial.println("NICHT BESTAETIGT");
  else if (b.art == Licht::Art::Farbe) Serial.println("FARBE GEMELDET");
  else if (b.art == Licht::Art::Weiss) Serial.println("WEISS GEMELDET");
  else Serial.println(b.an ? "LEISTE AN" : "LEISTE AUS");
}

static void verarbeiten() {
  wartetSeit = millis();
  if (zuLang) {
    zurLeiste = false;
    if (eingabe == Eingabe::Schluessel || !strncmp(zeile, "ZIEL", 4)) {
      LeistenSpeicher::trennen();
    }
    eingabe = Eingabe::Befehl;
    clearMem(netz, sizeof(netz));
    Serial.println("ZU LANG");
    return;
  }
  if (eingabe == Eingabe::Netzname) {
    if (!pos || pos > 32) {
      zurLeiste = false;
      eingabe = Eingabe::Befehl;
      Serial.println("NAME UNGUELTIG");
      return;
    }
    memcpy(netz, zeile, pos + 1);
    eingabe = Eingabe::Passwort;
    Serial.println(zurLeiste ? "NETZ HEIMPASSWORT" : "PASSWORT");
    return;
  }
  if (eingabe == Eingabe::Passwort) {
    eingabe = Eingabe::Befehl;
    if (zurLeiste) {
      zurLeiste = false;
      bool ok = Netztest::vorpruefung(netz,zeile);
      clearMem(netz,sizeof(netz));
      clearMem(zeile,sizeof(zeile));
      Serial.printf("NETZ HEIMTEST=%u\n",unsigned(ok));
      if (ok)
        Netztest::beginnen(true,true);
      return;
    }
    if (pos >= 8 && pos <= 63) {
      WlanProfil::neu(netz,zeile);
      Serial.println("WLAN START");
    } else
      Serial.println("PASSWORT UNGUELTIG");
    clearMem(netz, sizeof(netz));
    return;
  }
  if (eingabe == Eingabe::Schluessel) {
    eingabe = Eingabe::Befehl;
    clearMem(key, sizeof(key));
    LeistenSpeicher::quelle = LeistenSpeicher::Quelle::Leer;
    if (pos != 16) {
      Serial.println("KEY UNGUELTIG");
      return;
    }
    memcpy(key, zeile, 16);
    LeistenSpeicher::quelle = LeistenSpeicher::Quelle::Ram;
    Serial.println("KEY IM RAM");
    return;
  }
  if (!pos)
    return;
  if (Zuhause::usb(zeile)) return;
  if (!strcmp(zeile, "STATUS"))
    status();
  else if (!strcmp(zeile, "WLANSTATUS"))
    WlanProfil::status();
  else if (Netztest::aktiv && strcmp(zeile, "STOPP") && strcmp(zeile, "LOESCHEN"))
    Serial.println("NETZ AKTIV");
  else if (WlanProfil::modus != WlanProfil::Modus::Aus &&
           (!strcmp(zeile, "APHEIM") || !strcmp(zeile, "APTEST") || !strcmp(zeile, "FINDEN") ||
            !strcmp(zeile, "LICHTPROFIL") || !strncmp(zeile, "NETZTEST", 8))) {
    Serial.println("WLAN AKTIV");
  } else if (!strcmp(zeile, "LICHTPROFIL")) {
    if (Einrichtung::aktiv || key[0] || zielGesetzt || WiFi.getMode() != WIFI_OFF)
      Serial.println("PROFIL BELEGT");
    else
      Lichtprofil::pruefen();
  } else if (!strcmp(zeile, "APHEIM")) {
    if (Einrichtung::aktiv || key[0] || zielGesetzt || WiFi.getMode() != WIFI_OFF)
      Serial.println("NETZ BELEGT");
    else {
      zurLeiste = true;
      eingabe = Eingabe::Netzname;
      Serial.println("NETZ HEIMNAME");
    }
  } else if (!strcmp(zeile, "NETZTEST") || !strcmp(zeile, "NETZTEST BLINKT") || !strcmp(zeile, "APTEST")) {
    if (Einrichtung::aktiv || key[0] || zielGesetzt || WiFi.getMode() != WIFI_OFF)
      Serial.println("NETZ BELEGT");
    else
      Netztest::beginnen(strcmp(zeile, "NETZTEST") != 0, !strcmp(zeile, "APTEST"));
  } else if (!strncmp(zeile, "VERGLEICH ", 10))
    Einrichtung::alteAdresse(zeile + 10);
  else if (!strcmp(zeile, "FINDEN"))
    Einrichtung::beginnen();
  else if (!strcmp(zeile, "FUNK"))
    Einrichtung::status();
  else if (!strcmp(zeile, "STOPP")) {
    Netztest::beenden();
    Einrichtung::beenden();
    Einrichtung::status();
  } else if (Einrichtung::aktiv && strcmp(zeile, "LOESCHEN")) {
    Serial.println("ERST SUCHE STOPPEN");
  } else if (!strcmp(zeile, "LEISTE STATUS")) {
    LeistenSpeicher::status();
  } else if (!strncmp(zeile, "LEISTE PRUEFEN ", 15)) {
    Serial.println(zielGesetzt && key[0] && ziel.toString() == zeile + 15 ?
                   "LEISTE PASST" : "LEISTE ANDERES ZIEL");
  } else if (!strcmp(zeile, "LEISTE SPEICHERN")) {
    schalten(Licht::Befehl{}, true);
  } else if (!strcmp(zeile, "LEISTE LOESCHEN")) {
    Serial.println(LeistenSpeicher::loeschen() ? "LEISTE GELOESCHT" : "LEISTE SPEICHERFEHLER");
  } else if (!strncmp(zeile, "ZIEL", 4)) {
    // Ein neues Ziel erfordert immer eine neue Eingabe des zugehörigen Schlüssels.
    LeistenSpeicher::trennen();
    IPAddress adresse;
    if (pos > 5 && zeile[4] == ' ' && adresse.fromString(zeile + 5) &&
        adresse.toString() == (zeile + 5) && adresse.type() == IPv4 && privatesZiel(adresse)) {
      ziel = adresse;
      zielGesetzt = true;
      Serial.println("ZIEL OK");
    } else
      Serial.println("ZIEL UNGUELTIG");
  } else if (!strcmp(zeile, "WLAN LOESCHEN")) {
    LeistenSpeicher::trennen();
    Serial.println(WlanProfil::loeschen() ? "WLAN GELOESCHT" : "WLAN SPEICHERFEHLER");
  } else if (!strcmp(zeile, "WLAN")) {
    LeistenSpeicher::trennen();
    Zuhause::wartung=false;
    eingabe = Eingabe::Netzname;
    Serial.println("NETZNAME");
  } else if (!strcmp(zeile, "KEY")) {
    clearMem(key, sizeof(key));
    LeistenSpeicher::quelle = LeistenSpeicher::Quelle::Leer;
    if (!zielGesetzt) {
      Serial.println("KEIN ZIEL");
      return;
    }
    eingabe = Eingabe::Schluessel;
    Serial.println("LOCAL KEY");
  } else if (!strcmp(zeile, "LOESCHEN")) {
    Netztest::beenden();
    Einrichtung::beenden();
    LeistenSpeicher::trennen();
    clearMem(netz, sizeof(netz));
    Zuhause::wartung=true;
    Zuhause::apStopp();
    WlanProfil::anhalten();
    Serial.println("GELOESCHT");
  } else if (!strncmp(zeile, "ZEIT ", 5)) {
    char *ende = nullptr;
    unsigned long t = strtoul(zeile + 5, &ende, 10);
    if (t > 1700000000UL && t < 4102444800UL && !*ende) {
      timeval jetzt = {(time_t)t, 0};
      Serial.println(settimeofday(&jetzt, nullptr) == 0 ? "ZEIT OK" : "ZEIT FEHLER");
    } else
      Serial.println("ZEIT UNGUELTIG");
  } else {
    const bool vorschau = !strncmp(zeile,"VORSCHAU ",9);
    Licht::Befehl licht;
    if (!Licht::parse(zeile + (vorschau ? 9 : 0), licht))
      Serial.println("UNBEKANNT");
    else if (vorschau)
      Serial.printf("VORSCHAU %s\n", licht.art == Licht::Art::Lesen ? "LESEN" : licht.dps);
    else
      schalten(licht, false);
  }
}

void setup() {
  Serial.begin(115200);
  WlanProfil::laden();
  LeistenSpeicher::laden();
  Zuhause::starten();
}

void loop() {
  WlanProfil::pruefen();
  Zuhause::tick();
  Einrichtung::pruefen();
  Netztest::pruefen();
  if ((eingabe != Eingabe::Befehl || pos || zuLang) && millis() - wartetSeit > 60000) {
    eingabe = Eingabe::Befehl;
    pos = 0;
    zurLeiste = false;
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
  delay(1);
}
