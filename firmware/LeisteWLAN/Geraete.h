#pragma once
#include <HTTPClient.h>
#include <memory>
#include <esp_random.h>
#include "src/tapo/tapo_client.h"

namespace Zuhause {
using JSON = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
inline JSON parse(const char *v) {return JSON(cJSON_Parse(v), cJSON_Delete);}
inline cJSON *feld(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
inline const char *text(const cJSON *j,const char *k) {
  const char *v=cJSON_GetStringValue(feld(j,k)); return v?v:"";
}
inline int zahl(const cJSON *j,const char *k,int fallback=-1){
  auto *v=feld(j,k);
  return cJSON_IsNumber(v) && v->valuedouble==v->valueint ? v->valueint : fallback;
}
inline String json(const cJSON *j){
  char *p=cJSON_PrintUnformatted(j);String s=p?p:"{}"; cJSON_free(p);return s;
}
inline bool speichern(const char *k,const void *p,size_t n) {
  nvs_handle_t h;
  if (nvs_open("c5-home",NVS_READWRITE,&h)!=ESP_OK) return false;
  std::unique_ptr<uint8_t[]> tmp(new(std::nothrow) uint8_t[n]);
  bool ok=false;
  if(tmp) {
    size_t m=n;
    auto stimmt=[&](){m=n;return nvs_get_blob(h,k,tmp.get(),&m)==ESP_OK && n==m && memcmp(tmp.get(),p,n)==0;};
    ok=stimmt()||(nvs_set_blob(h,k,p,n)==ESP_OK && nvs_commit(h)==ESP_OK && stimmt());
    clearMem((char*)tmp.get(),n);
  }
  nvs_close(h);return ok;
}
inline bool lesen(const char *k,void *p,size_t n){
  nvs_handle_t h;
  if (nvs_open("c5-home",NVS_READONLY,&h)!=ESP_OK) return false;
  size_t m=n;bool ok=nvs_get_blob(h,k,p,&m)==ESP_OK && m==n;nvs_close(h);return ok;
}
constexpr int plaetze=13;
enum Typ : uint8_t { Leer, Tuya35, Tuya34, Tapo, Wled, Shelly };
enum Art : uint8_t { Schalter, LichtRGB, Dimmer };
struct Geraet {
  char name[45], raum[33], ip[16], geheim[65];
  uint8_t typ, art, kanal, favorit;
};
// Das bisherige Profil bleibt bytegenau erhalten. Die Rollen folgen der v1-Liste.
enum Rolle : uint8_t { Reserve, Startampel, Sektor1, Sektor2, Sektor3 };
struct Liste {
  uint8_t version=2;
  Geraet g[plaetze]{};
  uint8_t rolle[plaetze]{};
};
constexpr size_t altGroesse=offsetof(Liste,rolle);
static_assert(altGroesse==1+163*plaetze);
inline bool rollenLaden(Liste &l,esp_err_t status,size_t len){
  if(status==ESP_ERR_NVS_NOT_FOUND || (status==ESP_OK && len==altGroesse)){
    if(status==ESP_OK && (!lesen("liste",&l,altGroesse)||l.version!=1))return false;
    l.version=2;
    l.rolle[0]=Startampel;
    return true; // Erst beim nächsten Speichern in das erweiterte Format schreiben.
  }
  if(status!=ESP_OK||len!=sizeof(Liste)||!lesen("liste",&l,len)||l.version!=2)return false;
  for(uint8_t v:l.rolle)if(v>Sektor3)return false;
  return true;
}
inline bool setzeRolle(Liste& l,int slot,const cJSON* j){
  int w=feld(j,"role")?zahl(j,"role"):(slot==0||l.g[slot].typ?int(l.rolle[slot]):int(Reserve));
  if(w<Reserve||w>Sektor3)return false;
  l.rolle[slot]=uint8_t(w);
  return true;
}
static Liste liste;
static bool listeOK=true;
static uint32_t revision;
struct Zustand {
  int8_t an=-1; int16_t h=-1,s=-1,v=-1; bool weiss=false;
};
static Zustand zuletzt[plaetze];
struct Aktion {
  enum Was { Lesen, Aus, An, Farbe, Weiss, Helligkeit } was=Lesen;
  int h=0,s=100,v=50;
  bool an() const { return was!=Aus; }
};

inline bool typPasst(const Geraet &d){
  if (d.art>Dimmer || d.typ<Tuya35 || d.typ>Shelly || !d.name[0] || d.name[44] ||
      d.raum[32] || d.ip[15] || d.geheim[64]) return false;
  IPAddress ip;
  if (!ip.fromString(d.ip) || ip.type()!=IPv4 || !privatesZiel(ip) || ip.toString()!=d.ip) return false;
  if (d.typ==Tapo) return strlen(d.geheim)==64 && strspn(d.geheim,"0123456789abcdefABCDEF")==64;
  if (d.typ==Wled) return d.art==LichtRGB && !d.geheim[0];
  if (d.typ==Shelly) return d.art==Schalter && d.kanal<=15 && !d.geheim[0];
  return strlen(d.geheim)==16 && !strpbrk(d.geheim,"\r\n") && (d.art!=Schalter || d.kanal>0);
}

inline bool lokal(const IPAddress &ip){
  if (!WlanProfil::online() || !privatesZiel(ip) || ip==WiFi.localIP() || ip==WiFi.gatewayIP() ||
      ip==WiFi.broadcastIP() || ip==WiFi.networkID() || ip==WiFi.softAPIP()) return false;
  auto m=WiFi.subnetMask(), hier=WiFi.localIP();
  for(int n=0;n<4;n++) if((ip[n]&m[n])!=(hier[n]&m[n])) return false;
  return true;
}
// Die vorhandene Leiste bleibt im bisherigen Flash-Eintrag, auch für USB.
inline bool hole(int id,Geraet& d) {
  if(id<0 || id>=plaetze || !listeOK) return false;
  d=liste.g[id];
  if(id==0) {
    LeistenSpeicher::Profil p{};
    bool ok=LeistenSpeicher::lesen(p);
    if(ok){
      if(!d.name[0]) strlcpy(d.name,"LSC Neonleiste",sizeof(d.name));
      d.typ=Tuya35; d.art=LichtRGB; d.kanal=20;
      IPAddress ip(p.ip[0],p.ip[1],p.ip[2],p.ip[3]);
      ip.toString().toCharArray(d.ip,sizeof(d.ip));
      memcpy(d.geheim,p.schluessel,16); d.geheim[16]=0;
    }
    LeistenSpeicher::verwerfen(p);
    if(!ok)return false;
  }
  return typPasst(d);
}
inline bool eintrag(const Geraet &d,cJSON *j){
  if(!j)return false;
  cJSON_AddStringToObject(j,"name",d.name);cJSON_AddStringToObject(j,"room",d.raum);
  cJSON_AddStringToObject(j,"ip",d.ip);cJSON_AddNumberToObject(j,"type",d.typ);
  cJSON_AddNumberToObject(j,"kind",d.art);cJSON_AddNumberToObject(j,"channel",d.kanal);
  cJSON_AddBoolToObject(j,"favorite",d.favorit);
  return true;
}
inline void statusJSON(cJSON *j,const Zustand &z) {
  cJSON_AddNumberToObject(j,"on",z.an);cJSON_AddNumberToObject(j,"h",z.h);
  cJSON_AddNumberToObject(j,"s",z.s);cJSON_AddNumberToObject(j,"v",z.v);
  cJSON_AddBoolToObject(j,"white",z.weiss);
}
inline bool passt(const Zustand& z,const Aktion& a) {
  if(z.an<0)return false;
  if(a.was==Aktion::Lesen)return true;
  if(z.an!=int(a.an()))return false;
  if(a.was==Aktion::An || a.was==Aktion::Aus)return true;
  if(abs(z.v-a.v)>1)return false;
  if(a.was==Aktion::Weiss)return z.weiss;
  if(a.was==Aktion::Helligkeit)return true;
  return !z.weiss && (a.s==0 || min(abs(z.h-a.h),360-abs(z.h-a.h))<=3) && abs(z.s-a.s)<=2;
}
inline bool tuyaStatus(const String& result,const Geraet& d,Zustand &z){
  auto root=parse(result.c_str());
  auto *p=feld(root.get(),"dps");
  if(!p)p=feld(feld(root.get(),"data"),"dps");
  char id[5];snprintf(id,sizeof(id),"%u",d.art==Schalter?d.kanal:20);
  auto *sw=feld(p,id);
  if(!cJSON_IsBool(sw))return false;
  z.an=cJSON_IsTrue(sw)?1:0;
  if(d.art!=Schalter){
    if(d.art==LichtRGB && !*text(p,"21"))return false;
    z.weiss=!strcmp(text(p,"21"),"white")||d.art==Dimmer;
    if(z.weiss) {int w=zahl(p,"22"); if(w>=0)z.v=(w+5)/10;}
    else {
      auto hsv=text(p,"24");unsigned h=0,s=0,v=0;
      if(strlen(hsv)==12 && sscanf(hsv,"%04x%04x%04x",&h,&s,&v)==3 && h<=360 && s<=1000 && v<=1000){
        z.h=h;z.s=(s+5)/10;z.v=(v+5)/10;
      }
    }
  }
  return true;
}
// Nur das zuletzt bediente Ziel offen halten. Nach Ablauf, bei Fehlern
// und vor Profilwechseln schließen. Schaltbefehle nie automatisch wiederholen.
template<auto version> struct TuyaKanal {
  std::unique_ptr<LynkTuyaDevice<version>> client;
  uint32_t letzteAntwort=0;
  bool direkt=false;
  void trennen(){
    direkt=false;
    if(client)client->closeConnection();
    client.reset();
  }
  void pruefen(){
    if(client && (millis()-letzteAntwort>=(direkt?90000u:8000u) || WlanProfil::modus!=WlanProfil::Modus::Online))trennen();
  }
};
static TuyaKanal<TUYA_V35> kanal35;
static TuyaKanal<TUYA_V34> kanal34;
inline void trenneLeuchten(){kanal35.trennen();kanal34.trennen();}

inline void datenpunkte(char (&dp)[80],const Geraet& d,const Aktion& a){
  if(a.was==Aktion::Farbe)
    snprintf(dp,80,"{\"20\":true,\"21\":\"colour\",\"24\":\"%04x%04x%04x\"}",a.h,a.s*10,a.v*10);
  else if(a.was==Aktion::Weiss || a.was==Aktion::Helligkeit)
    snprintf(dp,80,"{\"20\":true,\"21\":\"white\",\"22\":%d}",a.v*10);
  else
    snprintf(dp,80,"{\"%d\":%s}",d.art==Schalter?d.kanal:20,a.an()?"true":"false");
}

template<auto version> bool vorbereiten(TuyaKanal<version>& k,const IPAddress& ip,const Geraet& d,bool direkt){
  k.pruefen();
  if(k.client && (direkt||!k.direkt) && k.client->matches(ip,d.geheim))return true;
  trenneLeuchten();
  k.client.reset(new(std::nothrow) LynkTuyaDevice<version>(ip,d.geheim));
  if(!k.client)return false;
  k.client->setConnectionTimeout(2300);
  k.client->setTimeout(2700);
  return true;
}

template<auto version> bool tuya(TuyaKanal<version>& k,const IPAddress &ip,const Geraet &d,const Aktion& a,Zustand &z) {
  auto &client=k.client;
  bool offen=client && client->matches(ip,d.geheim) && !k.direkt && millis()-k.letzteAntwort<8000;
  if(!vorbereiten(k,ip,d,false))return false;
  auto fertig=[&](bool ok){
    if(ok)k.letzteAntwort=millis();
    else k.trennen();
    return ok;
  };
  auto lesen=[&](){
    z=Zustand{};
    return client->getStatus(false) && tuyaStatus(client->lastJson(),d,z);
  };
  // Bei 3.5 prüft die Bibliothek bereits beim Verbindungsaufbau den GCM-Tag.
  if(a.was==Aktion::Lesen || (version==TUYA_V34 && !offen)){
    if(!lesen())return fertig(false);
    if(passt(z,a))return fertig(true);
  }
  char dp[80]{};
  datenpunkte(dp,d,a);
  if(!client->setLightDps(dp))return fertig(false);
  // Direkt zurückgemeldete Datenpunkte und bereits eingetroffene
  // Statusmeldungen auswerten. Nur fehlende Bestätigungen nachfragen.
  auto gemeldet=[&](){
    z=Zustand{};
    return client->lastJson().length() && tuyaStatus(client->lastJson(),d,z) && passt(z,a);
  };
  if(gemeldet() || (client->poll() && gemeldet()))return fertig(true);
  if(!lesen())return fertig(false);
  if(passt(z,a))return fertig(true);
  // Erst wenn die Lampe noch den alten Zustand meldet, auf Nachmeldungen
  // reagieren und nur den Status erneut abrufen.
  const uint32_t start=millis();
  for(uint32_t bis:{100u,400u,1500u}){
    while(millis()-start<bis){
      if(client->poll()){
        if(gemeldet())return fertig(true);
      }else delay(2);
    }
    if(!lesen())break;
    if(passt(z,a))return fertig(true);
  }
  return fertig(false);
}

// Begrenzte lokale Antworten. Keine Weiterleitungen und keine frei wählbaren URLs.
struct Puffer : Stream {
  std::string data;
  size_t write(uint8_t v) override {return write(&v,1);}
  size_t write(const uint8_t *p,size_t n) override {
    if(data.size()+n>10000)return 0;
    data.append((const char*)p,n);return n;
  }
  int available() override{return 0;}
  int read() override{return -1;}
  int peek() override{return -1;}
};
class Transport: public esphome::tapo::TapoTransport {
  // HTTPClient schreibt Kopf und Nutzdaten separat. Der zweite Teil eines
  // kurzen Kommandos darf nicht auf die TCP-Bestätigung des ersten warten.
  struct SofortClient : NetworkClient {
    using NetworkClient::connect;
    int connect(const char *host,uint16_t port,int32_t timeout) override {
      int ok=NetworkClient::connect(host,port,timeout);
      if(ok)setNoDelay(true);
      return ok;
    }
  } tcp;
  HTTPClient http;
  String host;
  bool start=true;
  uint16_t limit;
 public:
  explicit Transport(IPAddress ip,uint16_t ms=0):host(ip.toString()),limit(ms){}
  ~Transport() override {reset();}
  void reset() override {http.end();tcp.stop();start=true;}
  Response request(const String &path,const std::string &body,bool post,bool binary,const std::string &cookie=""){
    Response r;
    if(start){
      if(!http.begin(tcp,host,80,path,false))return r;
      start=false; http.setConnectTimeout(limit?limit:2200);http.setTimeout(limit?limit:2900);http.setReuse(true);
      const char *h[]={"Set-Cookie"};http.collectHeaders(h,1);
    }else if(!http.setURL(path)) return r;
    if(post)http.addHeader("Content-Type",binary?"application/octet-stream":"application/json");
    if(!cookie.empty() && cookie.find_first_of("\r\n")==std::string::npos)http.addHeader("Cookie",cookie.c_str());
    r.status=post?http.POST((uint8_t*)body.data(),body.size()):http.GET();
    if(r.status!=200 || http.getSize()>10000) {reset();return Response{};}
    r.set_cookie=http.header("Set-Cookie").c_str();
    Puffer p;
    if(http.getSize()!=0 && http.writeToStream(&p)<0){reset();return Response{};}
    r.body.swap(p.data);return r;
  }
  Response post(const std::string &path,const std::string &body,const std::string &cookie) override {
    return request(path.c_str(),body,true,true,cookie);
  }
};
inline bool tapoAnmelden(esphome::tapo::TapoClient& client,const Geraet& d){
  std::vector<uint8_t> auth(32);
  for(int i=0;i<32;i++)auth[i]=(Licht::ziffer(d.geheim[i*2])<<4)|Licht::ziffer(d.geheim[i*2+1]);
  bool ok=client.handshake(auth);
  clearMem((char*)auth.data(),auth.size());
  return ok;
}
inline bool tapoAuftrag(esphome::tapo::TapoClient& client,const Aktion& a,Zustand& z,bool direkt=false){
  auto ruf=[&](const char *method,const String &params) {
    String msg=String("{\"method\":\"")+method+"\",\"params\":"+params+",\"requestTimeMils\":"+String((long long)time(nullptr)*1000)+"}";
    return parse(client.send_message(msg.c_str()).c_str());
  };
  auto abfrage=[&](){
    auto r=ruf("get_device_info","{}");auto *j=feld(r.get(),"result");
    if(zahl(r.get(),"error_code")!=0 || !cJSON_IsBool(feld(j,"device_on")))return false;
    z.an=cJSON_IsTrue(feld(j,"device_on"))?1:0; z.h=zahl(j,"hue");z.s=zahl(j,"saturation");z.v=zahl(j,"brightness");
    z.weiss=zahl(j,"color_temp")>0;
    auto *effekt=feld(j,"lighting_effect");
    if(zahl(effekt,"enable")==1){
      z.h=z.s=-1;z.weiss=false;z.v=zahl(effekt,"brightness",z.v);
    }
    return true;
  };
  if(a.was==Aktion::Lesen)return abfrage();
  String param=a.an()?"{\"device_on\":true":"{\"device_on\":false";
  if(a.was==Aktion::Farbe) param+=",\"color_temp\":0,\"hue\":"+String(a.h)+",\"saturation\":"+String(a.s);
  if(a.was==Aktion::Weiss) param+=",\"color_temp\":4000";
  if(a.was>=Aktion::Farbe)param+=",\"brightness\":"+String(a.v);
  auto r=ruf("set_device_info",param+"}");
  if(zahl(r.get(),"error_code")!=0)return false;
  // Direktbefehle melden die Quittung. Nur der Lesepfad meldet den
  // tatsächlichen Zustand. Ein Schreibbefehl wird nie blind wiederholt.
  if(direkt)return true;
  if(!abfrage())return false;
  if(passt(z,a))return true;
  // Einzelne Geräte melden nach einem Wechsel noch das vorige Bild.
  // Nur in diesem Fall kurz nachlesen.
  for(unsigned ms:{40u,120u,220u}){
    delay(ms);
    if(!abfrage())return false;
    if(passt(z,a))return true;
  }
  return false;
}
inline bool tapo(const IPAddress &ip,const Geraet& d,const Aktion& a,Zustand &z){
  Transport t(ip);
  esphome::tapo::TapoClient client;
  client.set_transport(&t);
  if(!tapoAnmelden(client,d))return false;
  return tapoAuftrag(client,a,z);
}
inline void rgb(const Aktion& a,int *out) {
  float h=a.h/60.f, c=255*a.s/100.f, x=c*(1-fabsf(fmodf(h,2)-1)), m=255-c;
  float pal[6][3]={{c,x,0},{x,c,0},{0,c,x},{0,x,c},{x,0,c},{c,0,x}};
  for(int i=0;i<3;i++)out[i]=lroundf(pal[(int)h%6][i]+m);
}
inline bool offen(const IPAddress& ip,const Geraet& d,const Aktion& a,Zustand& z){
  Transport t(ip);bool w=d.typ==Wled;
  const String suffix="?id="+String(d.kanal);
  String read=w?String("/json/state"):String("/rpc/Switch.GetStatus")+suffix;
  int farbe[3]={255,255,255};
  if(a.was==Aktion::Farbe)rgb(a,farbe);
  auto frage=[&](bool pruefe) {
    auto r=t.request(read,"",false,false);
    auto j=parse(r.body.c_str());
    auto *sw=feld(j.get(),w?"on":"output");
    if(!cJSON_IsBool(sw))return false;
    z.an=cJSON_IsTrue(sw)?1:0;
    if(w){
      z.v=roundf(zahl(j.get(),"bri")*100.f/255.f);
      auto *seg=cJSON_GetArrayItem(feld(j.get(),"seg"),0);
      auto *col=cJSON_GetArrayItem(feld(seg,"col"),0);
      if(cJSON_GetArraySize(col)>=3){
        int c[3];for(int i=0;i<3;i++)c[i]=cJSON_GetArrayItem(col,i)->valueint;
        int hi=max(c[0],max(c[1],c[2])),lo=min(c[0],min(c[1],c[2])),delta=hi-lo;
        z.weiss=delta==0;z.s=hi?(100*delta+hi/2)/hi:0;
        z.h=!delta?0:(360+int(60.f*(hi==c[0]?(c[1]-c[2])/float(delta):hi==c[1]?2+(c[2]-c[0])/float(delta):4+(c[0]-c[1])/float(delta))))%360;
        if(pruefe && a.was>=Aktion::Farbe)
          for(int i=0;i<3;i++)if(c[i]!=farbe[i])return false;
      }else if(pruefe && a.was>=Aktion::Farbe)return false;
    }
    return true;
  };
  if(!frage(false))return false;
  if(a.was==Aktion::Lesen)return true;
  if(w) {
    String body=a.an()?"{\"on\":true":"{\"on\":false";
    if(a.was>=Aktion::Farbe){
      body+=",\"bri\":"+String((a.v*255+50)/100)+",\"seg\":[{\"id\":0,\"on\":true,\"fx\":0,\"col\":[["+String(farbe[0])+","+String(farbe[1])+","+String(farbe[2])+"]]}]";
    }
    body+='\x7d';
    if(t.request("/json/state",body.c_str(),true,false).status!=200)return false;
  } else if(t.request("/rpc/Switch.Set"+suffix+"&on="+(a.an()?"true":"false"),"",false,false).status!=200)return false;
  delay(250);
  return frage(true) && z.an==int(a.an()) && (a.was<Aktion::Farbe || abs(z.v-a.v)<=1);
}
inline bool bedienen(const Geraet& d,const Aktion& a,Zustand& z){
  IPAddress ip;
  if(!typPasst(d)||!ip.fromString(d.ip)||!lokal(ip))return false;
  if(a.was>=Aktion::Farbe && (d.art==Schalter || (d.art==Dimmer && a.was!=Aktion::Helligkeit)))return false;
  if(d.typ==Tapo)return tapo(ip,d,a,z);
  if(d.typ==Wled||d.typ==Shelly)return offen(ip,d,a,z);
  if(d.typ==Tuya34)return tuya(kanal34,ip,d,a,z);
  return tuya(kanal35,ip,d,a,z);
}
} // namespace Zuhause
