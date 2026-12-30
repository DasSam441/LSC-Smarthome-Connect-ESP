#pragma once
#include "Rennplan.h"

// Ein unabhängiger Ablauf je Speicherplatz. Die Rennlogik kennt keine
// Gerätenamen, Funkprotokolle, Hersteller oder Datenpunkte.
namespace Zuhause::Rennen {
using namespace Rennplan;
struct Ziel {
  Profil profil{};
  Ablauf lauf{};
  Bilddaten zuletztGesendet{};
  bool vorhanden=false,offen=false,antwort=false,quittiert=false,fehler=false,erster=false;
  unsigned gesendet=0;
};
static Ziel ziele[plaetze]{};
static bool startphase=false;
static uint16_t vorbereiten=0;
inline bool bereitFuerStart(){
  for(int id=0;id<plaetze;id++){
    const auto &z=ziele[id];
    if(z.vorhanden&&z.lauf.phase==Bild::Ruhe&&!z.fehler&&(z.offen||z.antwort))return false;
  }
  return true;
}
inline bool laeuft(const Ziel& z){
  return z.offen||z.antwort||z.lauf.probe||
    (z.lauf.wartet&&z.lauf.phase==Bild::Rot&&z.lauf.schritt<z.profil.stufen());
}
inline bool beschaeftigt(){
  if(vorbereiten)return true;
  for(int i=0;i<plaetze;i++)if(laeuft(ziele[i])||Treiber::status[i].wartet)return true;
  return false;
}
inline void abbrechen(int id){ziele[id]=Ziel{};vorbereiten&=~(1u<<id);Treiber::verwerfen(id);}
inline void hostAus(){
  startphase=false;
  for(int i=0;i<plaetze;i++)if(!ziele[i].lauf.probe)abbrechen(i);
}
inline bool heimnetz(int id){
  if(id!=0)return true;
  LeistenSpeicher::Profil p{};
  bool ok=LeistenSpeicher::lesen(p)&&WiFi.SSID()==p.netzname;
  LeistenSpeicher::verwerfen(p);return ok;
}
inline bool fehler(Ziel& z){
  z.offen=z.antwort=z.quittiert=z.erster=false;
  z.fehler=true;z.lauf=Ablauf{};Adressen::fehlschlag();return false;
}
inline bool senden(int id){
  auto &z=ziele[id];auto &s=Treiber::status[id];
  if(s.wartet)return true;
  Bilddaten b=z.lauf.bild(z.profil);
  b.grund=z.zuletztGesendet.art!=Ausgabe::Farbe||bool(z.zuletztGesendet.maske&~b.maske);
  Geraet d{};
  bool ok=hole(id,d)&&heimnetz(id)&&Treiber::senden(id,d,b);
  clearMem((char*)&d,sizeof d);
  if(!ok)return fehler(z);
  z.zuletztGesendet=b;z.gesendet++;z.offen=false;z.antwort=true;
  if(z.erster&&s.ticket){z.lauf.start=s.versand;z.erster=false;}
  return true;
}
inline bool neu(int id){
  auto &z=ziele[id];
  Treiber::verwerfen(id);
  z.vorhanden=z.offen=true;z.fehler=z.quittiert=z.antwort=false;
  z.erster=z.lauf.phase==Bild::Rot&&z.gesendet==0;
  return senden(id);
}
inline bool beginnen(int id,const Profil& p){
  abbrechen(id);auto &z=ziele[id];z.profil=p;
  z.lauf.signal(p,Ereignis::Rot,millis(),true);
  return neu(id);
}
inline bool signal(int id,Ereignis e,bool sektor){
  auto &z=ziele[id];
  if(e==Ereignis::Rot||e==Ereignis::Vorbereiten||e==Ereignis::Aus||
     z.lauf.probe||z.fehler||!z.vorhanden)abbrechen(id);
  if(Profile::aktiv(id))z.profil=Profile::listePlan[id];
  else{
    z.profil=Profil{};
    auto &p=z.profil.plan;p.id=id;p.gesamt=p.sichtbar=p.feld[0]=1;p.takt=0;
  }
  if(sektor){
    z.profil.plan.takt=0;z.profil.plan.ende=GelbGruen;z.profil.anzahl=0;
  }
  z.lauf.signal(z.profil,e,millis());
  if(sektor)z.lauf.wartet=false;
  return neu(id);
}
inline int verteilen(Ereignis e,int adresse=0,bool probe=false){
  int erstes=-1;
  if(!probe&&!adresse){
    vorbereiten=0;
    if(e==Ereignis::Rot)startphase=true;
    if(e==Ereignis::Aus||e==Ereignis::Vorbereiten)startphase=false;
  }
  for(int i=0;i<plaetze;i++){
    int rolle=liste.rolle[i];
    int modus=Profile::aktiv(i)?Profile::listePlan[i].sektor:0;
    if(!trifft(rolle,adresse,modus,startphase,e))continue;
    Geraet d{};bool ok=hole(i,d)&&Treiber::geeignet(i,d);
    clearMem((char*)&d,sizeof d);
    if(!ok)continue;
    if(probe&&rolle==Startampel){
      if(!Profile::aktiv(i))continue;
      ok=signal(i,Ereignis::Vorbereiten,false);
      if(ok)vorbereiten|=1u<<i;
    }else ok=signal(i,e,rolle!=Startampel);
    if(ok&&erstes<0)erstes=i;
  }
  if(!adresse&&e==Ereignis::Gruen)startphase=false;
  return erstes;
}
inline void gemeinsam(){
  if(!vorbereiten||!bereitFuerStart())return;
  uint16_t auswahl=vorbereiten;vorbereiten=0;
  if(wartung||neuAb||wechselAb||!WlanProfil::online())return;
  for(int i=0;i<plaetze;i++){
    if(!(auswahl&(1u<<i))||!ziele[i].quittiert||liste.rolle[i]!=Startampel||!Profile::aktiv(i))continue;
    beginnen(i,Profile::listePlan[i]);
  }
}
inline void tick(){
  Treiber::tick();
  for(int i=0;i<plaetze;i++){
    auto &z=ziele[i];auto &s=Treiber::status[i];
    if(!z.vorhanden||z.fehler)continue;
    if(z.antwort&&s.fertig){
      z.antwort=false;
      if(!s.ok){fehler(z);continue;}
      if(z.erster){
        z.lauf.start=millis()-s.versand>=400?millis():s.versand;
        z.erster=false;
      }
      z.quittiert=true;
      auto &b=z.zuletztGesendet;
      if(b.art!=Ausgabe::Lesen){
        auto &v=zuletzt[i];v=Zustand{};v.an=b.art==Ausgabe::Aus?0:1;v.v=b.hell;
        if(!z.lauf.wartet)z.lauf.probe=false;
      }
    }
    if(!z.lauf.wartet&&!z.offen)continue;
    if(!listeOK||wartung||wechselAb||neuAb||!WlanProfil::online()||
       WlanProfil::modus!=WlanProfil::Modus::Online||!liste.rolle[i]){
      fehler(z);continue;
    }
    if(!z.erster&&z.lauf.weiter(z.profil,millis()))neu(i);
    else if(z.offen)senden(i);
  }
  gemeinsam();
}
inline void zustand(int id,cJSON *j){
  const auto &z=ziele[id];
  cJSON_AddNumberToObject(j,"id",id);
  cJSON_AddBoolToObject(j,"running",z.lauf.probe||bool(vorbereiten&(1u<<id)));
  cJSON_AddBoolToObject(j,"busy",laeuft(z)||bool(vorbereiten&(1u<<id)));
  cJSON_AddBoolToObject(j,"error",z.fehler);
  cJSON_AddNumberToObject(j,"phase",int(z.lauf.phase));
  cJSON_AddNumberToObject(j,"step",z.lauf.schritt);
  cJSON_AddNumberToObject(j,"sent",z.gesendet);
  cJSON_AddNumberToObject(j,"hue",z.zuletztGesendet.art==Ausgabe::Farbe?z.zuletztGesendet.farbe:-1);
  cJSON_AddBoolToObject(j,"ack",z.quittiert);
}
inline void gruppe(const String& op,cJSON* r){
  if(ueberAP()||!listeOK||wartung||wechselAb||neuAb||!WlanProfil::online()||
     WlanProfil::modus!=WlanProfil::Modus::Online||zahl(r,"rev")!=int(revision)){
    fehlertext("Im Heimnetz öffnen und Geräteliste aktualisieren.",409);return;
  }
  if(op=="raceTest"){
    if(beschaeftigt()||startphase){fehlertext("Eine Startfolge läuft.",409);return;}
    if(verteilen(Ereignis::Rot,0,true)<0){fehlertext("Zuerst ein aktives Ampelprofil speichern.",409);return;}
  }else if(op=="raceStop"){
    for(int id=0;id<plaetze;id++)if(ziele[id].lauf.probe||(vorbereiten&(1u<<id)))signal(id,Ereignis::Aus,false);
  }else if(op=="sector"){
    const int nr=zahl(r,"sector");String farbe=text(r,"color");
    if(nr<1||nr>3||(farbe!="red"&&farbe!="yellow"&&farbe!="green"&&farbe!="off")){
      fehlertext("Sektor und Farbe prüfen.");return;
    }
    const auto e=farbe=="yellow"?Ereignis::Gelb:farbe=="green"?Ereignis::Gruen:
      farbe=="red"?Ereignis::Rot:Ereignis::Aus;
    if(verteilen(e,nr)<0){fehlertext("Für diesen Sektor ist kein aktives Profil verfügbar.",409);return;}
  }
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  auto *arr=cJSON_AddArrayToObject(j.get(),"lights");
  for(int id=0;id<plaetze;id++)if(ziele[id].vorhanden){
    auto *s=cJSON_CreateObject();cJSON_AddItemToArray(arr,s);zustand(id,s);
  }
  antwort(json(j.get()));
}
inline void vorschauAntwort(const Profil& p){
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  auto *bilder=cJSON_AddArrayToObject(j.get(),"frames");
  vorschau(p,[&](uint32_t t,const Ablauf& a,const Bilddaten& b){
    auto *f=cJSON_CreateObject();
    cJSON_AddItemToArray(bilder,f);
    cJSON_AddNumberToObject(f,"ms",t);
    cJSON_AddNumberToObject(f,"phase",int(a.phase));
    cJSON_AddNumberToObject(f,"step",a.schritt);
    cJSON_AddNumberToObject(f,"h",b.art==Ausgabe::Farbe?b.farbe:-1);
    cJSON_AddNumberToObject(f,"level",b.art==Ausgabe::Farbe?b.hell:0);
    // Ein Zeichen je physischer Adresse vermeidet gerundete JS-Bitmasken.
    char bits[Abschnitte::maximum+1]{};
    for(int k=0;k<p.plan.gesamt;k++)bits[k]=b.art==Ausgabe::Farbe&&(b.maske&(uint64_t(1)<<k))?'1':'0';
    cJSON_AddStringToObject(f,"zones",bits);
  });
  antwort(json(j.get()));
}
inline void dialog(const String& op,cJSON *r,int id,const Geraet& d){
  if(ueberAP()||wartung||wechselAb||neuAb||Treiber::art(id,d)==Treiber::Art::Keine){
    fehlertext("Eine geeignete Farbleuchte im Heimnetz auswählen.",409);return;
  }
  auto &z=ziele[id];
  if(op=="stripStored"){
    if(!Profile::da(id)){fehlertext("Noch kein gespeichertes Profil.",409);return;}
    const auto &p=Profile::listePlan[id];
    JSON j(cJSON_CreateObject(),cJSON_Delete);
    cJSON_AddBoolToObject(j.get(),"stored",true);
    cJSON_AddNumberToObject(j.get(),"groups",p.plan.gesamt);
    Profile::beschreiben(j.get(),id,p.plan.gesamt);
    antwort(json(j.get()));return;
  }
  if(op=="stripState"){
    if(!z.vorhanden){fehlertext("Keine aktuelle Probe.",409);return;}
    JSON j(cJSON_CreateObject(),cJSON_Delete);zustand(id,j.get());antwort(json(j.get()));return;
  }
  if(op=="stripStop"){
    if(!z.lauf.probe&&!(vorbereiten&(1u<<id))){fehlertext("Probe bereits beendet.",409);return;}
    if(!signal(id,Ereignis::Aus,false)){fehlertext("Ausschalten fehlgeschlagen.",502);return;}
    antwort("{\"stopped\":true}");return;
  }
  if(beschaeftigt()){fehlertext("Eine Startfolge läuft.",409);return;}
  if(op=="stripPaint"||op=="stripInfo"){
    if(op=="stripPaint")abbrechen(id);
    return Treiber::dialog(op,r,id,d);
  }
  if(!liste.rolle[id]){fehlertext("Zuerst eine Funktion an der Strecke wählen.",409);return;}
  Profil p{};
  if(!Profile::eingabe(r,id,p)){fehlertext("Abschnitte, Maße und Ablauf prüfen.");return;}
  if(op=="stripPreview"){vorschauAntwort(p);return;}
  const bool gespeichert=op=="stripSave"&&cJSON_IsTrue(feld(r,"stored"));
  if(gespeichert&&(!Profile::da(id)||Profile::listePlan[id].plan.gesamt!=p.plan.gesamt)){
    fehlertext("Nur die bereits geprüfte Kapazität kann ohne Leiste übernommen werden.",409);return;
  }
  if(!gespeichert&&!Treiber::pruefen(id,d,p.plan.gesamt)){fehlertext("Kapazität oder Verbindung hat sich geändert. Erneut öffnen.",409);return;}
  if(op=="stripSave"){
    if(!Profile::schreiben(id,p)){fehlertext("Profil konnte nicht gespeichert werden.",507);return;}
    abbrechen(id);++revision;antwort(String("{\"saved\":true,\"rev\":")+revision+"}");return;
  }
  if(op!="stripTry"||!beginnen(id,p)){fehlertext("Probe konnte nicht beginnen.",502);return;}
  antwort("{\"running\":true}",202);
}
} // namespace Zuhause::Rennen
