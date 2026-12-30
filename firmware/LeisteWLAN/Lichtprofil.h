#pragma once
#include "Suche.h"
#include <BLEClient.h>
#include <BLERemoteService.h>

// Nur die veröffentlichten Bluetooth-Dienste der LSC 3200654.1 abfragen.
// Kein Bonding, keine Datenpunktzugriffe, keine Änderungen an der Leiste.
namespace Lichtprofil {
inline bool stimmt(BLEUUID &uuid, uint16_t nummer) {
  return uuid.equals(BLEUUID(nummer));
}

inline void pruefen() {
  using namespace Einrichtung;
  if (!scanner(false)) {
    Serial.println("PROFIL FEHLER");
    return;
  }
  Serial.println("PROFIL START");
  eindeutig = true;
  gefunden = false;
  profilSuche = true;
  empfang->clearResults();
  bool da = empfang->start(7, false) != nullptr;
  profilSuche = false;
  empfang->clearResults();
  BLEAddress ziel = profilZiel;
  profilZiel = BLEAddress();
  if (!da || !gefunden || !eindeutig) {
    Serial.println("PROFIL NICHT EINDEUTIG");
    return;
  }
  static BLEClient *client = BLEDevice::createClient();
  if (!client || !client->connect(ziel, adressart, 5000)) {
    Serial.println("PROFIL KEINE VERBINDUNG");
    return;
  }
  auto *dienste = client->getServices();
  if (!dienste || dienste->empty() || !client->isConnected()) {
    Serial.println("PROFIL KEINE DIENSTE BESTAETIGT");
  } else {
    unsigned basis=0, tuya=0, matter=0, mesh=0, automation=0, weitere=0;
    for (auto &eintrag : *dienste) {
      auto id = eintrag.second->getUUID();
      if (stimmt(id,0x1800) || stimmt(id,0x1801) || stimmt(id,0x180a)) ++basis;
      else if (stimmt(id,0xfd50)) ++tuya;
      else if (stimmt(id,0xfff6)) ++matter;
      else if (stimmt(id,0x1827) || stimmt(id,0x1828)) ++mesh;
      else if (stimmt(id,0x1815)) ++automation;
      else ++weitere;
    }
    Serial.printf("PROFIL BASIS=%u TUYA=%u MATTER=%u MESH=%u AUTOMATION=%u WEITERE=%u\n",
                  basis, tuya, matter, mesh, automation, weitere);
  }
  if (client->isConnected()) client->disconnect();
  Serial.println("PROFIL ENDE");
}
} // namespace Lichtprofil
