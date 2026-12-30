#pragma once
#include "Ampelplan.h"

// Keine Abhängigkeit von Netzwerk, Gerätetreibern oder Speicherformat der Lampen.
namespace Rennplan {
using namespace Startfolge;
enum class Ereignis : uint8_t { Vorbereiten, Rot, Gelb, Gruen, Aus };
enum class Ausgabe : uint8_t { Lesen, Farbe, Aus };
constexpr int maxSchritte=12;
struct Schritt {
  int16_t farbe=0; // -1 schaltet aus
  uint16_t dauer=400;
  uint8_t ziel=0,hell=50; // 0 alle, 1..5 kumulativ, 6..10 einzelnes Feld
};
struct Profil {
  uint8_t version=2;
  Plan plan{};
  uint8_t anfang=0,einzeln=0,anzahl=0,sektor=0;
  uint16_t warnung=53,frei=130;
  uint32_t laenge=0,versatz=0,strecke=0;
  uint16_t breite[Abschnitte::maximum]{};
  Schritt schritt[maxSchritte]{};

  bool gueltig() const {
    if(version!=2||!plan.gueltig(strecke>0)||anfang+plan.sichtbar>plan.gesamt||
       einzeln>1||anzahl>maxSchritte||warnung>359||frei>359||sektor>2||
       laenge>1000000||strecke>1000000||versatz>1000000||
       (laenge&&laenge<plan.sichtbar)||(!strecke&&versatz)||
       (strecke&&(!laenge||strecke<versatz+laenge)))return false;
    if(einzeln){
      uint32_t summe=0;
      for(int i=0;i<plan.sichtbar;i++){
        if(!breite[i])return false;
        summe+=breite[i];
      }
      if(summe!=laenge)return false;
    }
    for(int i=0;i<anzahl;i++){
      const auto &s=schritt[i];
      if(s.farbe< -1||s.farbe>359||s.ziel>10||s.hell<1||s.hell>100||
         s.dauer<100||s.dauer>5000)return false;
    }
    return true;
  }
  uint64_t bereich(unsigned ziel=0)const{
    uint64_t maske=Abschnitte::alle(plan.sichtbar);
    if(ziel>5)maske=plan.bis(ziel-5)^plan.bis(ziel-6);
    else if(ziel)maske=plan.bis(ziel);
    else if(plan.nurFelder)maske=plan.bis(5);
    return maske<<anfang;
  }
  unsigned stufen() const {return anzahl?anzahl:strecke?5:plan.stufen();}
  uint32_t rotDauer()const{
    if(!anzahl)return 2000;
    uint32_t ms=0;
    for(int i=0;i<anzahl;i++)ms+=schritt[i].dauer;
    return ms;
  }
  unsigned stufe(uint32_t ms)const{
    if(anzahl){
      for(int i=0;i<anzahl;i++){
        if(ms<schritt[i].dauer)return i+1;
        ms-=schritt[i].dauer;
      }
    }else if(plan.takt&&ms<plan.takt*stufen())return 1+ms/plan.takt;
    return stufen();
  }
};
struct Bilddaten {
  Ausgabe art=Ausgabe::Lesen;
  uint64_t maske=0;
  int farbe=0,hell=0,gesamt=0;
  bool grund=false;
};
struct Ablauf {
  Bild phase=Bild::Ruhe;
  unsigned schritt=0;
  uint32_t start=0;
  bool probe=false,wartet=false;
  void signal(const Profil& p,Ereignis e,uint32_t jetzt,bool test=false){
    if(e==Ereignis::Rot){
      phase=Bild::Rot;probe=test;wartet=true;start=jetzt;schritt=p.stufe(0);
    }else if(e==Ereignis::Gelb){
      if(wartet&&(p.plan.ende==DirektGruen||p.plan.ende==NurAus)){
        phase=Bild::Rot;schritt=p.stufen();
      }else phase=Bild::Gelb;
    }else if(e==Ereignis::Gruen){
      phase=wartet&&(p.plan.ende==NurAus||p.plan.ende==GelbAus)?Bild::Aus:Bild::Gruen;
      wartet=false;
    }else{
      *this=Ablauf{};
      if(e==Ereignis::Aus)phase=Bild::Aus;
    }
  }
  bool weiter(const Profil& p,uint32_t jetzt){
    if(!wartet)return false;
    uint32_t ms=jetzt-start;
    auto alt=phase;auto vorher=schritt;
    if(probe&&ms>=p.rotDauer()+1300)signal(p,Ereignis::Gruen,jetzt);
    else if(probe&&ms>=p.rotDauer())signal(p,Ereignis::Gelb,jetzt);
    else if(phase==Bild::Rot&&p.stufe(ms)>schritt)schritt=p.stufe(ms);
    return alt!=phase||vorher!=schritt;
  }
  Bilddaten bild(const Profil& p)const{
    Bilddaten b;
    if(phase==Bild::Ruhe)return b;
    b.gesamt=p.plan.gesamt;b.hell=p.plan.hell;
    if(phase==Bild::Aus){b.art=Ausgabe::Aus;return b;}
    b.art=Ausgabe::Farbe;
    if(phase==Bild::Rot&&p.anzahl){
      const Schritt& s=p.schritt[schritt-1];
      b.maske=p.bereich(s.ziel);b.farbe=s.farbe;b.hell=s.hell;
    }else if(phase==Bild::Rot)b.maske=p.bereich(schritt);
    else{b.maske=p.bereich();b.farbe=phase==Bild::Gelb?p.warnung:p.frei;}
    if(!b.maske||b.farbe<0)b.art=Ausgabe::Aus;
    return b;
  }
};
// Vorschau und Rennbetrieb verwenden denselben Ablauf. Wir besuchen nur
// Zeitpunkte, an denen sich die Ausgabe der lokalen Probe ändern kann.
template<class Zeigen> inline void vorschau(const Profil& p,Zeigen anzeigen){
  Ablauf l;
  l.signal(p,Ereignis::Rot,0,true);
  anzeigen(0,l,l.bild(p));
  uint32_t zeit=0;
  if(p.anzahl||p.plan.takt)for(unsigned i=1;i<p.stufen();++i){
    zeit+=p.anzahl?p.schritt[i-1].dauer:p.plan.takt;
    if(l.weiter(p,zeit))anzeigen(zeit,l,l.bild(p));
  }
  zeit=p.rotDauer();
  if(l.weiter(p,zeit))anzeigen(zeit,l,l.bild(p));
  zeit+=1300;
  if(l.weiter(p,zeit))anzeigen(zeit,l,l.bild(p));
}
// 0 steht für ein allgemeines Signal. Warnungen während der Startphase
// werden von Sektoranzeigen erst nach der Freigabe berücksichtigt.
inline bool trifft(int rolle,int adresse,int modus,bool startphase,Ereignis e){
  if(rolle==0)return false;
  if(adresse)return rolle==adresse+1&&modus>0;
  if(rolle==1)return true;
  if(!modus)return false;
  if(e==Ereignis::Aus||e==Ereignis::Vorbereiten)return true;
  return modus==1&&!startphase&&(e==Ereignis::Gelb||e==Ereignis::Gruen);
}
} // namespace Rennplan
