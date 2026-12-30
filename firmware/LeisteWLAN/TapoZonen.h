#pragma once
#include "TapoZonenbild.h"

namespace Zuhause::TapoZonen {
using namespace Startfolge;
using TapoNetz::ruf;
inline bool geeignet(int id){
  return id>0&&id<plaetze&&liste.g[id].art==LichtRGB&&TapoNetz::bekannt(id);
}
struct Verbindung {
  std::unique_ptr<Transport> netz;
  TapoNetz::Client client;
  uint32_t adresse=0,zeit=0,stand=0;
  int platz=-1;
  bool bereit(int id,IPAddress ip,uint32_t rev) const {
    return platz==id&&adresse==uint32_t(ip)&&stand==rev&&millis()-zeit<90000&&client.is_ready();
  }
  void trennen(){
    client.reset();client.set_transport(nullptr);netz.reset();platz=-1;
  }
  bool verbinden(int id,const Geraet& d,IPAddress ip,uint32_t rev){
    if(bereit(id,ip,rev)){zeit=millis();return true;}
    trennen();
    netz.reset(new(std::nothrow) Transport(ip,1400));
    if(!netz)return false;
    client.set_transport(netz.get());
    adresse=uint32_t(ip);platz=id;stand=rev;zeit=millis();
    if(tapoAnmelden(client,d))return true;
    trennen();return false;
  }
  bool senden(uint64_t maske,int h,int s,int hell){
    const auto bild=TapoBild::szene(maske,h,s,hell,esp_random());
    if(hell&&bild.empty())return false;
    auto r=hell?ruf(client,"set_lighting_effect",bild.c_str()):
                ruf(client,"set_device_info","{\"device_on\":false}");
    return zahl(r.get(),"error_code")==0;
  }
};
// Die Webbedienung besitzt einen eigenen Kanal. Der Renn-Worker hat
// getrennte Sitzungen. Einrichtung und Adressprüfung melden sich frisch an.
static Verbindung hand;
inline void pflege(){
  if(hand.platz>=0&&(!WlanProfil::online()||hand.stand!=revision||
     wartung||wechselAb||neuAb||TapoNetz::ab||millis()-hand.zeit>=90000))hand.trennen();
}
struct Messung {uint32_t verbindung=0,antwort=0;bool warm=false;};
inline bool bedienenWeb(int id,const Geraet& d,const Aktion& a,Zustand& z,bool schnell,Messung& m){
  IPAddress ip;
  if(!ip.fromString(d.ip)||!lokal(ip)||d.typ!=Tapo||d.art!=LichtRGB||
     a.was==Aktion::Helligkeit)return false;
  const uint32_t beginn=millis();
  m.warm=hand.bereit(id,ip,revision);
  if(!hand.verbinden(id,d,ip,revision))return false;
  const uint32_t verbunden=millis();
  m.verbindung=verbunden-beginn;
  if(!tapoAuftrag(hand.client,a,z,schnell)){
    hand.trennen();return false;
  }
  m.antwort=millis()-verbunden;
  return true;
}
inline bool stimmt(const cJSON* effekt,uint64_t maske,int h,int s,int hell){
  auto *farben=feld(effekt,"sequence"),*zonen=feld(effekt,"segments");
  if(zahl(effekt,"enable")!=1||zahl(effekt,"brightness")!=hell||
     cJSON_GetArraySize(farben)!=50||cJSON_GetArraySize(zonen)!=50)return false;
  for(unsigned i=0;i<TapoBild::anzahl;i++){
    auto *v=cJSON_GetArrayItem(farben,i);
    bool an=(maske&(uint64_t(1)<<i))!=0;
    if(cJSON_GetNumberValue(cJSON_GetArrayItem(zonen,i))!=i||
       cJSON_GetNumberValue(cJSON_GetArrayItem(v,2))!=(an?100:0)||
       (an&&(cJSON_GetNumberValue(cJSON_GetArrayItem(v,0))!=h||
             cJSON_GetNumberValue(cJSON_GetArrayItem(v,1))!=s)))return false;
  }
  return true;
}

inline void dialog(const String& op,cJSON* r,int id,const Geraet& d){
  IPAddress ip;
  if(ueberAP()||wartung||wechselAb||neuAb||!geeignet(id)||!ip.fromString(d.ip)||!lokal(ip)){
    fehlertext("Eine direkt am C5 eingerichtete Tapo L920-5 im Heimnetz auswählen.",409);return;
  }
  auto &leiste=hand;
  if(!leiste.verbinden(id,d,ip,revision)){fehlertext("Die Tapo antwortet nicht.",502);return;}
  if(op=="stripInfo"){
    auto j=ruf(leiste.client,"get_device_info","{}");auto *obj=feld(j.get(),"result");
    if(zahl(j.get(),"error_code")!=0||!cJSON_IsBool(feld(obj,"device_on"))){
      fehlertext("Tapo konnte nicht gelesen werden.",502);return;
    }
    JSON info(cJSON_CreateObject(),cJSON_Delete);
    cJSON_AddNumberToObject(info.get(),"groups",TapoBild::anzahl);
    cJSON_AddNumberToObject(info.get(),"cm",500);
    cJSON_AddNumberToObject(info.get(),"on",cJSON_IsTrue(feld(obj,"device_on"))?1:0);
    cJSON_AddBoolToObject(info.get(),"colour",true);
    auto *effekt=feld(obj,"lighting_effect");
    cJSON_AddBoolToObject(info.get(),"effect",zahl(effekt,"enable")==1);
    cJSON_AddNumberToObject(info.get(),"level",zahl(effekt,"brightness"));
    if(zahl(effekt,"enable")==1&&cJSON_IsTrue(feld(obj,"device_on"))){
      auto muster=ruf(leiste.client,"get_lighting_effect","{}");
      auto *wert=feld(muster.get(),"result");
      auto *farben=feld(wert,"sequence"),*zonen=feld(wert,"segments");
      if(zahl(muster.get(),"error_code")==0&&!strcmp(text(wert,"type"),"static")&&
         cJSON_GetArraySize(farben)==50&&cJSON_GetArraySize(zonen)==50){
        int dunkel=0,h=-1;bool gueltig=true;
        for(int i=0;i<50;i++){
          auto *v=cJSON_GetArrayItem(farben,i);
          const double hell=cJSON_GetNumberValue(cJSON_GetArrayItem(v,2));
          const double farbe=cJSON_GetNumberValue(cJSON_GetArrayItem(v,0));
          if(cJSON_GetNumberValue(cJSON_GetArrayItem(zonen,i))!=i||
             !(hell>=0&&hell<=100&&farbe>=0&&farbe<=359)){gueltig=false;break;}
          if(!hell)dunkel++;
          else if(h==-1)h=int(farbe);
          else if(h!=int(farbe))h=-2;
        }
        if(gueltig){
          cJSON_AddNumberToObject(info.get(),"count",50);
          cJSON_AddNumberToObject(info.get(),"dark",dunkel);
          if(h>=0)cJSON_AddNumberToObject(info.get(),"hue",h);
        }
      }
    }
    Profile::beschreiben(info.get(),id,TapoBild::anzahl);
    antwort(json(info.get()));return;
  }
  const auto maske=TapoBild::bereich(zahl(r,"from"),zahl(r,"to"));
  const int h=zahl(r,"h"),s=zahl(r,"s"),hell=zahl(r,"v");
  if(!maske||zahl(r,"groups")!=TapoBild::anzahl||h<0||s<0||hell<0){
    fehlertext("Bitte die Auswahl der 50 Zonen prüfen.");return;
  }
  if(!leiste.senden(maske,h,s,hell)){fehlertext("Tapo hat den Abschnitt nicht quittiert.",502);return;}
  zuletzt[id]=Zustand{};zuletzt[id].an=hell?1:0;zuletzt[id].v=hell;
  auto j=ruf(leiste.client,hell?"get_lighting_effect":"get_device_info","{}");
  auto *obj=feld(j.get(),"result");
  const bool gelesen=zahl(j.get(),"error_code")==0;
  const bool echo=gelesen&&(hell?stimmt(obj,maske,h,s,hell):cJSON_IsFalse(feld(obj,"device_on")));
  antwort(String("{\"ack\":true,\"echo\":")+(echo?"true":"false")+",\"read\":"+(gelesen?"true":"false")+
    ",\"count\":"+cJSON_GetArraySize(feld(obj,"sequence"))+"}");
}
} // namespace Zuhause::TapoZonen
