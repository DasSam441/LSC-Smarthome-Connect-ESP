#pragma once
#include <mbedtls/base64.h>
#include <atomic>
#include "TapoZonen.h"
#include "LeistenTest.h"

// Alle Modellausnahmen und Netzwerkzugriffe der Rennanzeige bleiben hier.
// Der Ablauf arbeitet nur mit Bilddaten, Geräteplatz und Rückmeldung.
namespace Zuhause::Treiber {
using Rennplan::Ausgabe;
using Rennplan::Bilddaten;
enum class Art : uint8_t { Keine, Malen, Statisch, Einfarbig };
inline Art art(int id,const Geraet& d){
  if(d.art!=LichtRGB)return Art::Keine;
  if(d.typ==Tuya35)return Art::Malen;
  if(d.typ==Tapo&&TapoZonen::geeignet(id))return Art::Statisch;
  if(d.typ==Wled||d.typ==Tapo)return Art::Einfarbig;
  return Art::Keine;
}
inline bool geeignet(int id,const Geraet& d){
  auto a=art(id,d);
  return a!=Art::Keine&&(a!=Art::Einfarbig||Profile::aktiv(id));
}
inline bool direkt(int id){
  for(int n=0;n<id;n++){
    if(!liste.rolle[n])continue;
    Geraet d{};bool ja=hole(n,d)&&art(n,d)==Art::Malen;
    clearMem((char*)&d,sizeof d);
    if(ja)return false;
  }
  return true;
}
inline void beschreiben(cJSON* obj,int id,const Geraet& d){
  const auto a=art(id,d);
  cJSON_AddBoolToObject(obj,"raceCapable",a!=Art::Keine);
  cJSON_AddBoolToObject(obj,"zones",a==Art::Malen||a==Art::Statisch);
  cJSON_AddBoolToObject(obj,"black",a==Art::Statisch);
  if(Profile::da(id)){
    const auto &p=Profile::listePlan[id];
    cJSON_AddNumberToObject(obj,"lengthMm",p.laenge);
    cJSON_AddNumberToObject(obj,"visible",p.plan.sichtbar);
    cJSON_AddNumberToObject(obj,"capacity",p.plan.gesamt);
    cJSON_AddNumberToObject(obj,"sectorMode",p.sektor);
    cJSON_AddNumberToObject(obj,"steps",p.anzahl?p.anzahl:p.stufen());
  }
}
inline void dialog(const String& op,cJSON* r,int id,const Geraet& d){
  auto a=art(id,d);
  if(a==Art::Statisch)return TapoZonen::dialog(op,r,id,d);
  if(a==Art::Malen)return LeistenTest::aufruf(r,id,d,op=="stripPaint");
  if(op=="stripInfo"&&a==Art::Einfarbig){
    JSON j(cJSON_CreateObject(),cJSON_Delete);
    cJSON_AddNumberToObject(j.get(),"groups",1);
    cJSON_AddNumberToObject(j.get(),"cm",0);
    Profile::beschreiben(j.get(),id,1);antwort(json(j.get()));return;
  }
  fehlertext("Dieses Profil unterstützt keine Abschnitte.",409);
}
inline bool pruefen(int id,const Geraet& d,int n){
  auto a=art(id,d);
  if(a==Art::Einfarbig)return n==1;
  if(a==Art::Statisch)return n==TapoBild::anzahl;
  if(a!=Art::Malen)return false;
  Zustand z{};
  if(!bedienen(d,Aktion{},z)||!kanal35.client)return false;
  auto j=parse(kanal35.client->lastJson().c_str());auto *dp=feld(j.get(),"dps");
  if(!dp)dp=feld(feld(j.get(),"data"),"dps");
  const int gemeldet=zahl(dp,"47",0);
  Direkt::bereit(id);zuletzt[id]=z;
  return gemeldet>=2&&gemeldet<=Abschnitte::maximum?n==gemeldet:n==1;
}
inline Aktion aktion(const Bilddaten& b){
  Aktion a;
  if(b.art==Ausgabe::Aus)a.was=Aktion::Aus;
  if(b.art==Ausgabe::Farbe){a.was=Aktion::Farbe;a.h=b.farbe;a.v=b.hell;}
  return a;
}
inline bool maldaten(const Bilddaten& b,char (&dp)[152]){
  uint8_t bytes[Abschnitte::puffer]{};
  const auto n=Abschnitte::auswahl(bytes,b.gesamt,b.maske,b.farbe,100,b.hell);
  unsigned char kodiert[4*((sizeof bytes+2)/3)+1]{};size_t len=0;
  if(!n||mbedtls_base64_encode(kodiert,sizeof kodiert,&len,bytes,n)||len>=sizeof kodiert)return false;
  int m=snprintf(dp,sizeof dp,"{\"61\":\"%s\"}",reinterpret_cast<const char*>(kodiert));
  return m>0&&size_t(m)<sizeof dp;
}
template<class Senden> bool malen(const Bilddaten& b,Senden sende){
  if(b.art!=Ausgabe::Farbe||b.gesamt<2)return sende(aktion(b),nullptr);
  char dp[152]{};
  if(!maldaten(b,dp))return false;
  // DP 61 setzt nur ausgewählte Zonen. Schwarz leuchtet an der 3200654.1
  // weiß. Vor dem ersten oder einem kleineren Bild die Grundfarbe setzen.
  if(b.grund){
    Aktion blau;blau.was=Aktion::Farbe;blau.h=240;blau.v=1;
    if(!sende(blau,nullptr))return false;
  }
  return sende(aktion(b),dp);
}
struct Auftrag {
  uint32_t ip,stand,nummer;
  int id;
  Art art;
  Bilddaten bild;
  Geraet d;
};
struct Meldung {int id;uint32_t nummer,versand;bool ok;};
// Wird eine alte Sendung im Puffer von einem neuen Signal überholt,
// darf sie nach einem Verbindungsaufbau nicht mehr abgespielt werden.
static std::atomic<uint32_t> gueltig[plaetze]{};
inline void verwerfen(int id){gueltig[id].store(0);}
struct Sitzung {
  TapoZonen::Verbindung tapo;
  TuyaKanal<TUYA_V35> kanal;
  uint32_t stand=0;
  bool ausgeben(const Auftrag& job,uint32_t& zeit){
    const IPAddress ip(job.ip);const auto &b=job.bild;
    if(stand!=job.stand){kanal.trennen();tapo.client.reset();stand=job.stand;}
    if(job.art==Art::Statisch){
      const bool warm=tapo.client.is_ready();
      for(int versuch=0;versuch<=(warm?1:0);versuch++){
        if(!tapo.verbinden(job.id,job.d,ip,job.stand))return false;
        if(job.nummer!=gueltig[job.id].load())return false;
        zeit=millis();
        bool ok;
        if(b.art==Ausgabe::Lesen){
          auto j=TapoNetz::ruf(tapo.client,"get_device_info","{}");
          ok=zahl(j.get(),"error_code")==0&&cJSON_IsBool(feld(feld(j.get(),"result"),"device_on"));
        }else ok=tapo.senden(b.gesamt==1?TapoBild::alle:b.maske,b.farbe,100,b.art==Ausgabe::Aus?0:b.hell);
        if(ok||tapo.client.is_ready())return ok;
      }
      return false;
    }
    if(job.art==Art::Malen){
      auto &k=kanal;
      if(k.client&&(!k.client->matches(ip,job.d.geheim)||millis()-k.letzteAntwort>8000))k.trennen();
      if(!k.client){
        k.client.reset(new(std::nothrow) LynkTuyaDevice<TUYA_V35>(ip,job.d.geheim));
        if(!k.client)return false;
        k.client->setConnectionTimeout(1300);k.client->setTimeout(1400);
      }
      zeit=millis();
      bool ok=malen(b,[&](const Aktion& a,const char *muster){
        if(a.was==Aktion::Lesen)return k.client->getStatus(false);
        char dp[80]{};if(!muster)datenpunkte(dp,job.d,a);
        return k.client->setLightDps(muster?muster:dp);
      });
      if(!ok)k.trennen();else k.letzteAntwort=millis();
      return ok;
    }
    if(job.art==Art::Einfarbig){
      Zustand z{};zeit=millis();
      return job.d.typ==Wled?offen(ip,job.d,aktion(b),z):tapoEinfach(ip,job.d,aktion(b),z);
    }
    return false;
  }
  static bool tapoEinfach(const IPAddress& ip,const Geraet& d,const Aktion& a,Zustand& z){
    return Zuhause::tapo(ip,d,a,z);
  }
};
struct Status {
  uint32_t nummer=0,ticket=0,versand=0;
  bool wartet=false,fertig=false,ok=false;
};
static Status status[plaetze]{};
static QueueHandle_t jobs=nullptr,antworten=nullptr;
static uint32_t laufnummer=0;
inline void arbeit(void*){
  std::unique_ptr<Sitzung> sitzungen[plaetze];
  Auftrag a{};
  for(;;){
    if(xQueueReceive(jobs,&a,pdMS_TO_TICKS(90000))!=pdTRUE){
      for(auto &s:sitzungen)s.reset();
      continue;
    }
    auto &s=sitzungen[a.id];
    if(!s)s.reset(new(std::nothrow) Sitzung);
    Meldung q{a.id,a.nummer,millis(),false};
    if(s&&gueltig[a.id].load()==a.nummer)q.ok=s->ausgeben(a,q.versand);
    clearMem((char*)&a,sizeof a);
    xQueueSend(antworten,&q,portMAX_DELAY);
  }
}
inline bool worker(){
  if(jobs)return true;
  jobs=xQueueCreate(plaetze,sizeof(Auftrag));antworten=xQueueCreate(plaetze,sizeof(Meldung));
  if(jobs&&antworten&&xTaskCreate(arbeit,"Lichtausgabe",12288,nullptr,1,nullptr)==pdPASS)return true;
  if(jobs)vQueueDelete(jobs);
  if(antworten)vQueueDelete(antworten);
  jobs=antworten=nullptr;return false;
}
inline void tick(){
  Meldung m{};
  while(antworten&&xQueueReceive(antworten,&m,0)==pdTRUE){
    auto &s=status[m.id];s.wartet=false;
    if(m.nummer==s.nummer){s.fertig=true;s.ok=m.ok;s.versand=m.versand;}
  }
  for(auto &s:status){
    if(!s.ticket||s.fertig)continue;
    if(s.ticket==Direkt::nummer&&Direkt::phase==Direkt::Phase::Gesendet)continue;
    s.fertig=true;
    s.ok=s.ticket==Direkt::nummer&&(Direkt::phase==Direkt::Phase::Quittiert||Direkt::phase==Direkt::Phase::Bestaetigt);
  }
}
inline bool senden(int id,const Geraet& d,const Bilddaten& b){
  IPAddress ip;auto &s=status[id];auto a=art(id,d);
  if(s.wartet||a==Art::Keine||!ip.fromString(d.ip)||!lokal(ip))return false;
  s=Status{};s.versand=millis();s.nummer=++laufnummer;
  if(a==Art::Malen&&direkt(id)){
    if(b.art==Ausgabe::Lesen){
      Zustand z;
      if(!bedienen(d,Aktion{},z))return false;
      Direkt::bereit(id);zuletzt[id]=z;s.ok=s.fertig=true;return true;
    }
    if(!malen(b,[&](const Aktion& ak,const char *dp){return Direkt::versenden(id,d,ak,dp)==202;}))return false;
    s.ticket=Direkt::nummer;s.versand=millis();return true;
  }
  if(!worker())return false;
  Auftrag job{uint32_t(ip),revision,s.nummer,id,a,b,d};
  gueltig[id].store(s.nummer);
  s.wartet=xQueueSend(jobs,&job,0)==pdTRUE;
  clearMem((char*)&job,sizeof job);
  return s.wartet;
}
} // namespace Zuhause::Treiber
