#pragma once
#include "Abschnitte.h"

namespace Startfolge {
enum Ende : uint8_t { GelbGruen, DirektGruen, NurAus, GelbAus };
enum class Bild : uint8_t { Ruhe, Rot, Gelb, Gruen, Aus };
struct Plan {
  uint8_t version=1, id=255, gesamt=0, sichtbar=0;
  uint8_t aktiv=0, ende=GelbGruen, hell=50, nurFelder=0;
  uint16_t takt=400;
  uint8_t feld[Abschnitte::maximum]{};

  unsigned stufen() const {
    unsigned n=0;
    for(unsigned i=0;i<sichtbar;i++)if(feld[i]>n)n=feld[i];
    return n;
  }
  bool gueltig(bool teilstrecke=false) const {
    if(version!=1||gesamt<1||gesamt>Abschnitte::maximum||!sichtbar||sichtbar>gesamt||
       aktiv>1||ende>GelbAus||!hell||hell>100||nurFelder>1||(takt && (takt<100||takt>400)))return false;
    unsigned vorhanden=0;
    for(unsigned i=0;i<Abschnitte::maximum;i++){
      if(feld[i]>5||(i>=sichtbar&&feld[i]))return false;
      if(feld[i])vorhanden|=1u<<(feld[i]-1);
    }
    return vorhanden && (teilstrecke||vorhanden==(1u<<stufen())-1);
  }
  // Ein Schritt kann verstreute, gespiegelte oder unterbrochene Felder enthalten.
  uint64_t bis(unsigned stufe) const {
    uint64_t maske=0;
    for(unsigned i=0;i<sichtbar;i++)if(feld[i]&&feld[i]<=stufe)maske|=uint64_t(1)<<i;
    return maske;
  }
};
} // namespace Startfolge
