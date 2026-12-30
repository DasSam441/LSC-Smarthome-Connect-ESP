#pragma once
#include "Abschnitte.h"
#include <mbedtls/base64.h>

namespace Zuhause::LeistenTest {
inline bool entspricht(const String& meldung,const char *soll){
  auto j=parse(meldung.c_str());
  auto *dp=feld(j.get(),"dps");
  if(!dp)dp=feld(feld(j.get(),"data"),"dps");
  return !strcmp(text(dp,"61"),soll);
}
inline void aufruf(cJSON *r,int id,const Geraet& d,bool schreiben){
  if(d.typ!=Tuya35||d.art!=LichtRGB||ueberAP()){
    fehlertext("Für eine Tuya-3.5-Farbleiste im Heimnetz vorgesehen.",409);return;
  }
  if(Direkt::phase==Direkt::Phase::Gesendet||wartung||wechselAb||neuAb){
    fehlertext("Gerade läuft eine andere Aktion. Bitte kurz warten.",409);return;
  }
  Zustand z;
  // Nur prüfen, wenn das gewählte Profil und der gespeicherte Schlüssel passen.
  if(!bedienen(d,Aktion{},z)||!kanal35.client){
    fehlertext("Die Leiste hat ihre Daten nicht gemeldet.",502);return;
  }
  zuletzt[id]=z;
  auto& client=*kanal35.client;
  int anzahl=0,cm=0;
  {
    auto j=parse(client.lastJson().c_str());
    auto *dp=feld(j.get(),"dps");
    if(!dp)dp=feld(feld(j.get(),"data"),"dps");
    anzahl=zahl(dp,"47",0);cm=zahl(dp,"46",0);
  }
  if(!schreiben){
    Direkt::bereit(id);
    JSON info(cJSON_CreateObject(),cJSON_Delete);
    if(anzahl<2)anzahl=1;
    cJSON_AddNumberToObject(info.get(),"groups",anzahl);
    cJSON_AddNumberToObject(info.get(),"cm",cm);
    cJSON_AddNumberToObject(info.get(),"on",z.an);
    cJSON_AddBoolToObject(info.get(),"colour",!z.weiss&&z.h>=0);
    Profile::beschreiben(info.get(),id,anzahl);
    antwort(json(info.get()));return;
  }
  if(!z.an||z.weiss||z.h<0){
    fehlertext("Wähle zuerst eine Grundfarbe für die ganze Leiste.",409);return;
  }
  uint8_t raw[Abschnitte::puffer]{};
  const auto len=Abschnitte::paket(raw,anzahl,zahl(r,"from"),zahl(r,"to"),
    zahl(r,"h"),zahl(r,"s"),zahl(r,"v"));
  if(!len||zahl(r,"groups")!=anzahl){
    fehlertext("Die gemeldete Anzahl und den gewählten Bereich prüfen.",409);return;
  }
  unsigned char encoded[4*((Abschnitte::puffer+2)/3)+1]{};
  size_t used=0;
  if(mbedtls_base64_encode(encoded,sizeof encoded,&used,raw,len)||used>=sizeof encoded){
    fehlertext("Abschnittsdaten ungültig.",500);return;
  }
  const char* wert=reinterpret_cast<const char*>(encoded);
  if(!client.setDps("61",wert,false)){
    kanal35.trennen();fehlertext("Keine Quittung der Leiste. Bitte den Zustand prüfen.",502);return;
  }
  bool echo=entspricht(client.lastJson(),wert);
  // Ein Transport-ACK ist keine Bestätigung der sichtbaren Segmentfarbe.
  bool gelesen=client.getStatus(false);
  if(gelesen){
    echo=echo||entspricht(client.lastJson(),wert);
    Zustand danach;
    if(tuyaStatus(client.lastJson(),d,danach))zuletzt[id]=danach;
    Direkt::bereit(id);
  }else kanal35.trennen();
  antwort(String("{\"ack\":true,\"echo\":")+(echo?"true":"false")+",\"read\":"+(gelesen?"true":"false")+"}");
}
}

