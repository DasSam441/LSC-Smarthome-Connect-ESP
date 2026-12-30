#pragma once
#include "Rennplan.h"
#include "Ampeldialog.h"

namespace Zuhause::Profile {
using Rennplan::Profil;
static Profil listePlan[plaetze]{};
inline String key(int id){return String("strecke2_")+id;}
inline bool da(int id){return id>=0&&id<plaetze&&listePlan[id].plan.id==id;}
inline bool aktiv(int id){return da(id)&&listePlan[id].plan.aktiv;}
inline void laden(){
  for(int id=0;id<plaetze;++id){
    Profil &p=listePlan[id];
    if(lesen(key(id).c_str(),&p,sizeof p)){
      if(p.plan.id!=id||!p.gueltig())p=Profil{};
      continue;
    }
    // Lesende Übernahme der beiden bisherigen Flash-Formate. Die erste
    // Änderung schreibt nur das neue Profil für den betroffenen Platz.
    Plan alt{};
    const String quelle=id>0&&liste.g[id].typ==Tapo?String("tapoAmpel")+id:String("startlicht1");
    if(lesen(quelle.c_str(),&alt,sizeof alt)&&alt.id==id&&alt.gueltig()){
      p.plan=alt;
      if(liste.g[id].typ==Tapo&&alt.gesamt==50)p.laenge=100*alt.sichtbar;
    }
  }
}
inline bool schreiben(int id,const Profil& p){
  if(!speichern(key(id).c_str(),&p,sizeof p))return false;
  listePlan[id]=p;return true;
}
inline bool entfernen(int id){
  if(!da(id))return true;
  return schreiben(id,Profil{});
}
inline void beschreiben(cJSON *obj,int id,int anzahl){
  auto& p=listePlan[id];
  planJSON(obj,id,anzahl,p.plan);
  if(!da(id))return;
  if(p.plan.gesamt!=anzahl){
    cJSON_AddBoolToObject(obj,"changed",true);return;
  }
  auto *g=cJSON_AddObjectToObject(obj,"geometry");
  cJSON_AddNumberToObject(g,"first",1+p.anfang);
  cJSON_AddNumberToObject(g,"lengthMm",p.laenge);
  cJSON_AddNumberToObject(g,"offsetMm",p.versatz);
  cJSON_AddNumberToObject(g,"totalMm",p.strecke);
  auto *w=cJSON_AddArrayToObject(g,"widths");
  if(p.einzeln)for(int i=0;i<p.plan.sichtbar;i++)cJSON_AddItemToArray(w,cJSON_CreateNumber(p.breite[i]));
  auto *programm=cJSON_AddObjectToObject(obj,"program");
  cJSON_AddNumberToObject(programm,"yellow",p.warnung);
  cJSON_AddNumberToObject(programm,"green",p.frei);
  cJSON_AddNumberToObject(programm,"sector",p.sektor);
  auto *schritte=cJSON_AddArrayToObject(programm,"steps");
  for(int i=0;i<p.anzahl;i++){
    auto &s=p.schritt[i];auto *j=cJSON_CreateObject();cJSON_AddItemToArray(schritte,j);
    cJSON_AddNumberToObject(j,"h",s.farbe);cJSON_AddNumberToObject(j,"level",s.hell);
    cJSON_AddNumberToObject(j,"target",s.ziel);cJSON_AddNumberToObject(j,"ms",s.dauer);
  }
}
inline bool eingabe(cJSON *r,int id,Profil& p){
  auto *g=feld(r,"geometry"),*programm=feld(r,"program");
  if(g){
    const int first=zahl(g,"first");
    if(first<1||first>Abschnitte::maximum)return false;
    p.anfang=first-1;p.laenge=zahl(g,"lengthMm");
    p.versatz=zahl(g,"offsetMm");p.strecke=zahl(g,"totalMm");
    auto *w=feld(g,"widths");
    if(!cJSON_IsArray(w))return false;
    int n=cJSON_GetArraySize(w);
    if(n>Abschnitte::maximum||(n&&n!=cJSON_GetArraySize(feld(r,"map"))))return false;
    p.einzeln=n>0;
    for(int i=0;i<n;++i){
      auto *v=cJSON_GetArrayItem(w,i);
      if(!cJSON_IsNumber(v)||v->valuedouble!=v->valueint||v->valueint<1||v->valueint>65535)return false;
      p.breite[i]=v->valueint;
    }
  }
  if(!auslesen(r,id,p.plan,p.strecke>0))return false;
  if(programm){
    int gelb=zahl(programm,"yellow"),gruen=zahl(programm,"green"),sektor=zahl(programm,"sector");
    auto *a=feld(programm,"steps");int n=cJSON_GetArraySize(a);
    if(gelb<0||gelb>359||gruen<0||gruen>359||sektor<0||sektor>2||
       !cJSON_IsArray(a)||n>Rennplan::maxSchritte)return false;
    p.warnung=gelb;p.frei=gruen;p.sektor=sektor;p.anzahl=n;
    for(int i=0;i<n;i++){
      auto *item=cJSON_GetArrayItem(a,i);
      int h=zahl(item,"h",-2),v=zahl(item,"level"),ziel=zahl(item,"target"),ms=zahl(item,"ms");
      if(h< -1||h>359||v<1||v>100||ziel<0||ziel>10||ms<100||ms>5000)return false;
      p.schritt[i]={int16_t(h),uint16_t(ms),uint8_t(ziel),uint8_t(v)};
    }
  }
  return p.gueltig();
}
} // namespace Zuhause::Profile
