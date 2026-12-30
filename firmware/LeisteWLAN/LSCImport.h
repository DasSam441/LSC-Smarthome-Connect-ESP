#pragma once
#include "LSCNetz.h"
#include <qrcode.h>
namespace Zuhause::LSC {
using Freigabe::Bytes;
using Freigabe::weg;
struct Wohnung {String nr,name;};
static std::vector<Wohnung> haeuser;
static Freigabe::Konto konto;
static String ticket,benutzercode,auftrag;
static uint32_t bis=0,naechste=0;
static IPAddress browser;
enum class Schritt { Aus, Scannen, Angemeldet, Wohnung, Auswahl, Lokal };
static Schritt schritt=Schritt::Aus;
static String raster;
static int breite=0;
static int gewaehltesHaus=-1;
static void matrix(esp_qrcode_handle_t qr){
  breite=esp_qrcode_get_size(qr);
  raster.clear();
  if(breite<21 || breite>97 || !raster.reserve(breite*breite)){breite=0;return;}
  for(int y=0;y<breite;y++)for(int x=0;x<breite;x++)
    raster+=esp_qrcode_get_module(qr,x,y)?'1':'0';
}
inline bool bild(const String &t){
  esp_qrcode_config_t cfg=ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func=matrix;
  cfg.max_qrcode_version=18;cfg.qrcode_ecc_level=ESP_QRCODE_ECC_MED;
  String s="tuyaSmart--qrLogin?token="+t;
  bool ok=esp_qrcode_generate(&cfg,s.c_str())==ESP_OK && breite>=21 && raster.length()==(unsigned)(breite*breite);
  weg(s);return ok;
}
inline bool ende(){
  funkEnde();schritt=Schritt::Aus;gewaehltesHaus=-1;
  bis=naechste=0;
  weg(ticket);weg(benutzercode);weg(auftrag);weg(raster);
  for(auto &d:lampen)clearMem((char*)&d,sizeof(d));
  std::vector<Lampe>().swap(lampen);
  std::vector<Wohnung>().swap(haeuser);
  if(!WlanProfil::online()){konto.leeren();return false;}
  return Freigabe::abmelden(konto);
}
inline void tick(){
  if(schritt==Schritt::Aus)return;
  if(faellig(bis)||!WlanProfil::online()){ende();return;}
  empfangen();
}
inline void abbruch(const char *msg){
  ende();fehlertext(msg,422);
}
inline String adresse(bool abfrage){
  String s=String(Freigabe::gateway)+Freigabe::pfad;
  if(abfrage)s+="/"+Freigabe::url(ticket);
  s+="?clientid="+String(Freigabe::clientId)+"&usercode="+Freigabe::url(benutzercode);
  if(!abfrage)s+="&schema="+String(Freigabe::schema);
  return s;
}
// Die wiederverwendbare LSC-Kennung bleibt unabhängig von QR-Ticket,
// Geräten und der kurzlebigen Tuya-Sitzung im C5. Nur im Importdialog.
constexpr char codeKey[]="lscIdent";
using Code=char[41];
inline bool gueltig(const char *v){
  return v && strlen(v)>=6 && strlen(v)<sizeof(Code) && passend(v);
}
inline bool merken(const char *v){
  if(!gueltig(v)){
    fehlertext("Bitte den Benutzercode aus Konto und Sicherheit eingeben.");return false;
  }
  Code tmp{};
  strlcpy(tmp,v,sizeof tmp);
  const bool ok=speichern(codeKey,tmp,sizeof tmp);
  clearMem(tmp,sizeof tmp);
  if(!ok)fehlertext("Der C5 konnte den Benutzercode nicht speichern.",507);
  return ok;
}
inline void codeDialog(cJSON *r){
  const char *aktion=text(r,"mode");
  if(!strcmp(aktion,"read")){
    Code tmp{};
    if(!lesen(codeKey,tmp,sizeof tmp)||tmp[sizeof tmp-1]||!gueltig(tmp))tmp[0]=0;
    // gueltig erlaubt nur Buchstaben, Ziffern, Unterstriche und Bindestriche.
    String body=String("{\"user\":\"")+tmp+"\"}";
    clearMem(tmp,sizeof tmp);
    antwort(body);weg(body);return;
  }
  if(schritt!=Schritt::Aus){
    fehlertext("Zuerst den laufenden QR-Import beenden.",409);return;
  }
  if(!strcmp(aktion,"save")){
    if(merken(text(r,"user")))antwort("{\"saved\":true}");
    return;
  }
  if(!strcmp(aktion,"delete")){
    nvs_handle_t h;
    if(nvs_open("c5-home",NVS_READWRITE,&h)!=ESP_OK){
      fehlertext("Speicher nicht verfügbar.",507);return;
    }
    const auto rc=nvs_erase_key(h,codeKey);
    const bool ok=rc==ESP_ERR_NVS_NOT_FOUND||(rc==ESP_OK&&nvs_commit(h)==ESP_OK);
    nvs_close(h);
    if(!ok){fehlertext("Der Benutzercode konnte nicht entfernt werden.",507);return;}
    antwort("{\"removed\":true}");return;
  }
  fehlertext("Unbekannte Aktion für den Benutzercode.");
}
inline void starten(cJSON *r){
  const char *benutzer=text(r,"user");
  if(schritt!=Schritt::Aus && (browser!=web.client().remoteIP() || auftrag!=text(r,"flow"))){
    fehlertext("Auf einem anderen Gerät läuft bereits ein Import. Nach Ablauf erneut versuchen.",409);return;
  }
  // Vor dem ersten Netzaufruf speichern. Auch Abbruch, Timeout und ein
  // Neustart nach der Eingabe lassen die Kennung für den nächsten Import da.
  if(!merken(benutzer))return;
  if(schritt!=Schritt::Aus)ende();
  browser=web.client().remoteIP();benutzercode=benutzer;auftrag=text(r,"flow");
  String res;int status=Freigabe::https(adresse(false),true,"",res);
  if(status!=200){weg(res);abbruch("Tuya ist nicht erreichbar. Internetverbindung und Uhrzeit prüfen.");return;}
  auto j=parse(res.c_str());weg(res);
  ticket=text(feld(j.get(),"result"),"qrcode");
  if(!cJSON_IsTrue(feld(j.get(),"success"))||!ticket.length()||ticket.length()>400){
    abbruch("Tuya hat keinen QR-Code ausgestellt. Prüfe den Benutzercode der LSC-App.");return;
  }
  if(!bild(ticket)){abbruch("QR-Code konnte nicht erstellt werden.");return;}
  schritt=Schritt::Scannen;bis=millis()+168000;naechste=millis()+2200;
  String body=String("{\"state\":\"scan\",\"width\":")+breite+",\"pixels\":\""+raster+"\",\"seconds\":168}";
  antwort(body);weg(body);weg(raster);
}
inline void poll(){
  if(schritt!=Schritt::Scannen){fehlertext("Kein ausstehender QR-Code.",409);return;}
  if(offenBis(naechste)){antwort("{\"state\":\"wait\"}");return;}
  naechste=millis()+2400;
  String res;int status=Freigabe::https(adresse(true),false,"",res);
  if(status!=200){weg(res);antwort("{\"state\":\"wait\",\"retry\":true}");return;}
  auto j=parse(res.c_str());weg(res);
  if(!cJSON_IsTrue(feld(j.get(),"success"))){
    String m=text(j.get(),"msg");m.toLowerCase();
    for(auto w:{"expired","denied","cancel","refused","invalid token"}){
      if(m.indexOf(w)>=0){abbruch("Die Freigabe wurde abgelehnt oder ist abgelaufen. Einen neuen QR-Code anfordern.");return;}
    }
    antwort("{\"state\":\"wait\"}");return;
  }
  auto *o=feld(j.get(),"result");
  konto.host=text(o,"endpoint");
  if(konto.host.endsWith("/"))konto.host.remove(konto.host.length()-1);
  if(!Freigabe::dienst(konto.host)){abbruch("Unbekannter Tuya-Dienst. Bitte die App-Freigabe prüfen.");return;}
  konto.token=text(o,"access_token");konto.refresh=text(o,"refresh_token");konto.terminal=text(o,"terminal_id");
  weg(ticket);weg(benutzercode);
  if(!konto.token.length() || !konto.refresh.length() || !konto.terminal.length() || strpbrk(konto.token.c_str(),"\r\n")){
    abbruch("Die App hat keine vollständige Freigabe übermittelt.");return;
  }
  schritt=Schritt::Angemeldet;bis=millis()+300000;
  antwort("{\"state\":\"accepted\"}");
}
// Große Antworten in einzelne Geräte zerlegen. Keine dauerhafte Liste von Cloud-Kennungen.
template<typename F> bool listeLesen(Bytes &b,F fn){
  if(b.empty())return false;
  const char *p=(const char*)b.data();
  auto skip=[&](){while(*p && isspace((unsigned char)*p))p++;};
  skip();if(*p!='[')return false;p++;skip();
  while(*p && *p!=']'){
    const char *end=nullptr;
    JSON j(cJSON_ParseWithOpts(p,&end,false),cJSON_Delete);
    if(!j || !cJSON_IsObject(j.get()) || !end || end<=p)return false;
    fn(j.get());p=end;skip();
    if(*p==']')break;
    if(*p!=',')return false;
    p++;skip();
  }
  return *p==']';
}
inline void wohnungen(){
  if(schritt!=Schritt::Angemeldet && schritt!=Schritt::Wohnung){fehlertext("Zuerst die App-Freigabe bestätigen.");return;}
  if(haeuser.empty()){
    Bytes b;
    bool ok=Freigabe::aufruf(konto,"/v1.0/m/life/users/homes","",b) && listeLesen(b,[](cJSON *v){
      String id=text(v,"ownerId");
      if(!id.length()&&cJSON_IsNumber(feld(v,"ownerId")))id=String((long long)cJSON_GetNumberValue(feld(v,"ownerId")));
      if(passend(id.c_str())&&haeuser.size()<32)haeuser.push_back({id,text(v,"name")});
    });
    weg(b);
    if(!ok||haeuser.empty()){abbruch("Es konnte kein freigegebenes Zuhause geladen werden. Die Freigabe in der App prüfen.");return;}
  }
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  auto *arr=cJSON_AddArrayToObject(j.get(),"homes");
  for(auto &v:haeuser)cJSON_AddItemToArray(arr,cJSON_CreateString(v.name.c_str()));
  schritt=Schritt::Wohnung;antwort(json(j.get()));
}
inline bool schalter(const char* kat){
  for(auto *v:{"cz","kg","pc","tdq","dlq","qjdcz","wkcz"})if(!strcmp(kat,v))return true;
  return false;
}
inline void merke(cJSON *v){
  auto *id=text(v,"id");
  if(!passend(id)||cJSON_IsTrue(feld(v,"sub"))||lampen.size()>=48)return;
  for(auto& d:lampen)if(!strcmp(d.id,id))return;
  bool relais=schalter(text(v,"category")), farbe=false, hell=false;
  cJSON *item=nullptr;auto *status=feld(v,"status");
  cJSON_ArrayForEach(item,status){
    const char *s=text(item,"code");
    if(!strncmp(s,"colour_data",11))farbe=true;
    if(!strncmp(s,"bright_value",12))hell=true;
    if(!strncmp(s,"switch_1",8))relais=true;
    if(!strcmp(s,"switch_led"))hell=true;
  }
  Lampe d{};strlcpy(d.id,id,sizeof(d.id));
  const char *name=text(v,"name");
  if(!*name)name=text(v,"product_name");
  if(!*name)name="LSC-Gerät";
  size_t len=min(strlen(name),sizeof(d.name)-1);
  while(len && (name[len]&0xc0)==0x80)len--;
  memcpy(d.name,name,len);
  if(relais&&!farbe&&!hell){d.art=Schalter;d.kanal=1;}
  else if(hell&&!farbe)d.art=Dimmer;
  // Eine Cloud-Adresse kann die öffentliche Routeradresse sein. Die
  // lokale Zuordnung kommt aus der Meldung mit der passenden Kennung.
  lampen.push_back(d);
}
inline void auswahl(){
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  auto *arr=cJSON_AddArrayToObject(j.get(),"lamps");
  for(auto &d:lampen){
    auto *v=cJSON_CreateObject();cJSON_AddItemToArray(arr,v);
    cJSON_AddStringToObject(v,"name",d.name);
    cJSON_AddNumberToObject(v,"kind",d.art);cJSON_AddNumberToObject(v,"type",d.version);
    cJSON_AddBoolToObject(v,"found",d.erkannt&&!d.mehrdeutig);
    bool bekannt=false;
    for(int i=0;i<plaetze;i++){Geraet alt{};if(d.erkannt&&!d.mehrdeutig&&hole(i,alt)&&!strcmp(alt.ip,d.ip))bekannt=true;clearMem((char*)&alt,sizeof(alt));}
    cJSON_AddBoolToObject(v,"known",bekannt);
  }
  antwort(json(j.get()));
}
inline void geraete(cJSON *r){
  int i=zahl(r,"home");
  if((schritt!=Schritt::Wohnung&&schritt!=Schritt::Auswahl)||i<0||i>=(int)haeuser.size()){
    fehlertext("Zuhause auswählen.");return;
  }
  funkEnde();lampen.clear();
  Bytes b;
  bool ok=Freigabe::aufruf(konto,"/v1.0/m/life/ha/home/devices","{\"homeId\":\""+haeuser[i].nr+"\"}",b) &&
    listeLesen(b,merke);
  weg(b);
  if(!ok){abbruch("Tuya konnte die Geräteliste nicht liefern. Bitte erneut versuchen.");return;}
  gewaehltesHaus=i;schritt=Schritt::Auswahl;sendeSuche();auswahl();
}
inline void importieren(cJSON *r){
  int k=zahl(r,"index");
  if(schritt!=Schritt::Auswahl||k<0||k>=(int)lampen.size()){fehlertext("Bitte ein Gerät auswählen.");return;}
  if(!listeOK||zahl(r,"rev")!=int(revision)){fehlertext("Die Geräteliste hat sich geändert. Seite neu laden.",409);return;}
  int slot=1;while(slot<plaetze && liste.g[slot].typ)slot++;
  if(slot==plaetze){fehlertext("Kein freier Geräteplatz.");return;}
  auto neu=std::make_unique<Liste>(liste);
  if(!setzeRolle(*neu,slot,r)){fehlertext("Streckenfunktion prüfen.");return;}
  empfangen();
  auto &aus=lampen[k];
  if(!aus.erkannt||aus.mehrdeutig||!aus.ip[0]){
    fehlertext("Noch keine eindeutige Antwort. Schalte die Lampe ein und starte die Suche erneut.",422);return;
  }
  Geraet d{};
  if(!feldKopie(d.name,sizeof(d.name),text(r,"name")) || !d.name[0]||
     !feldKopie(d.raum,sizeof(d.raum),text(r,"room"))||
     !feldKopie(d.ip,sizeof(d.ip),aus.ip)){fehlertext("Name oder Raum prüfen.");return;}
  const int kind=zahl(r,"kind"),typ=aus.version,kanal=zahl(r,"channel");
  IPAddress ip;
  if(kind<0 || kind>2 || (typ!=Tuya34 && typ!=Tuya35) || kanal<1 || kanal>255 ||
     !ip.fromString(d.ip)||ip.type()!=IPv4||!lokal(ip)||ip.toString()!=d.ip){
    fehlertext("Lampe und C5 müssen im selben Heimnetz sein. Bitte erneut suchen.");return;
  }
  d.art=kind;d.typ=typ;d.kanal=kind==Schalter?kanal:20;
  for(int n=0;n<plaetze;n++){
    Geraet alt{};
    bool schon=hole(n,alt)&&blockiert(alt,d);
    clearMem((char*)&alt,sizeof(alt));
    if(schon){fehlertext("Dieses Gerät ist schon gespeichert.");return;}
  }
  Bytes b;
  // Manche Geräte liefern local_key nur über die Hausliste. Lediglich den
  // ausgewählten, anhand seiner Kennung bestätigten Schlüssel übernehmen.
  auto leseSchluessel=[&](cJSON *v){
    const char *wert=text(v,"local_key");
    if(!strcmp(text(v,"id"),aus.id)&&strlen(wert)==16&&!strstr(wert,"****")&&!strpbrk(wert,"\r\n"))
      memcpy(d.geheim,wert,16);
  };
  bool ok=Freigabe::aufruf(konto,"/v1.0/m/life/ha/devices/detail",String("{\"devIds\":\"")+aus.id+"\"}",b) &&
    listeLesen(b,leseSchluessel);
  weg(b);
  if((!ok||!d.geheim[0])&&gewaehltesHaus>=0&&gewaehltesHaus<(int)haeuser.size()){
    clearMem(d.geheim,sizeof(d.geheim));
    ok=Freigabe::aufruf(konto,"/v1.0/m/life/ha/home/devices","{\"homeId\":\""+haeuser[gewaehltesHaus].nr+"\"}",b) &&
      listeLesen(b,leseSchluessel);
    weg(b);
  }
  if(!ok || !d.geheim[0]){clearMem((char*)&d,sizeof(d));fehlertext("Für dieses Gerät hat Tuya keinen verwendbaren lokalen Schlüssel geliefert.",422);return;}
  Zustand z;
  bool bestaetigt=bedienen(d,Aktion{},z);
  if(!bestaetigt){delay(550);bestaetigt=bedienen(d,Aktion{},z);}
  if(!bestaetigt){
    clearMem((char*)&d,sizeof(d));
    fehlertext("Die Lampe hat nicht geantwortet. Schalte sie ein und wähle „Erneut suchen“. Nichts gespeichert.",422);return;
  }
  neu->g[slot]=d;
  clearMem((char*)&d,sizeof(d));
  if(!speichern("liste",neu.get(),sizeof(Liste))){
    clearMem((char*)neu.get(),sizeof(Liste));fehlertext("Speichern auf dem C5 ist fehlgeschlagen.",507);return;
  }
  liste=*neu;zuletzt[slot]=z;++revision;
  clearMem((char*)neu.get(),sizeof(Liste));
  bool zugeordnet=idSichern(slot,aus.ip,aus.id);
  bool beendet=ende();
  antwort(String("{\"saved\":true,\"linked\":")+(zugeordnet?"true":"false")+",\"id\":"+slot+",\"closed\":"+(beendet?"true":"false")+"}");
}
// WLAN-Wechsel oder neue DHCP-Adresse. Es werden ausschließlich die lokalen
// Meldungen zur gewählten Leuchte ausgewertet. Kein Cloudzugriff.
static int suchSlot=-1;
static uint32_t suchRevision=0,suchStart=0;
inline void lokaleSuche(cJSON* r){
  if(schritt!=Schritt::Aus){fehlertext("Eine Suche oder ein Import läuft bereits.",409);return;}
  Geraet d{};
  const int slot=zahl(r,"id");
  if(!listeOK||zahl(r,"rev")!=int(revision)||!hole(slot,d)||(d.typ!=Tuya35&&d.typ!=Tuya34)){
    clearMem((char*)&d,sizeof d);fehlertext("Bitte die Leuchte neu auswählen.",409);return;
  }
  funkEnde();lampen.clear();
  Lampe gesucht{};
  if(!idLesen(slot,d.ip,gesucht.id))lernAdresse=d.ip;
  clearMem((char*)&d,sizeof d);
  lampen.push_back(gesucht);
  suchSlot=slot;suchRevision=revision;
  browser=web.client().remoteIP();auftrag=text(r,"flow");
  schritt=Schritt::Lokal;suchStart=millis();bis=suchStart+22000;
  sendeSuche();antwort("{\"searching\":true}");
}
inline void lokalPruefen(){
  if(schritt!=Schritt::Lokal||lampen.size()!=1){fehlertext("Suche nicht aktiv.",409);return;}
  empfangen();
  const auto &treffer=lampen[0];
  if(suchRevision!=revision){ende();fehlertext("Leuchten geändert. Bitte neu laden.",409);return;}
  if(treffer.mehrdeutig){ende();fehlertext("Mehrere Meldungen für dieselbe Leuchte. Bitte erneut suchen.",409);return;}
  if(!treffer.erkannt){
    if(millis()-suchStart>=12500){
      ende();fehlertext("Kein Signal der Leuchte. Lass sie eingeschaltet und prüfe, ob sie und der C5 im selben Heimnetz sind. Die bisherige Zuordnung bleibt erhalten.",422);return;
    }
    if(millis()-letzteSuche>=2300)sendeSuche();
    antwort("{\"searching\":true}");return;
  }
  Geraet d{};
  struct Aufraeumen { Geraet& d; ~Aufraeumen(){clearMem((char*)&d,sizeof d);ende();} } aufraeumen{d};
  IPAddress ip;
  if(!hole(suchSlot,d)||treffer.version!=d.typ||!ip.fromString(treffer.ip)||!lokal(ip)){
    fehlertext("Die gefundene Leuchte passt nicht zum Profil.",409);return;
  }
  bool neu=strcmp(d.ip,treffer.ip)!=0;
  strlcpy(d.ip,treffer.ip,sizeof d.ip);
  for(int n=0;n<plaetze;++n){
    if(n==suchSlot)continue;
    Geraet alt{};
    const bool belegt=hole(n,alt)&&blockiert(alt,d);
    clearMem((char*)&alt,sizeof alt);
    if(belegt){fehlertext("Der Anschluss ist schon einer anderen Leuchte zugeordnet.",409);return;}
  }
  Zustand z;
  if(!bedienen(d,Aktion{},z)){
    fehlertext("Die Lampe hat sich nicht bestätigt. Nichts geändert. Bitte erneut suchen.",422);return;
  }
  if(!suchSlot){
    ziel=ip;zielGesetzt=true;memcpy(key,d.geheim,17);
    bool ok=LeistenSpeicher::sichern();LeistenSpeicher::laden();
    if(!ok||!zielGesetzt||ziel!=ip){fehlertext("Zuordnung konnte nicht gespeichert werden.",507);return;}
  }else if(neu){
    auto kopie=std::make_unique<Liste>(liste);
    kopie->g[suchSlot]=d;
    const bool ok=speichern("liste",kopie.get(),sizeof(Liste));
    clearMem((char*)kopie.get(),sizeof(Liste));
    if(!ok){fehlertext("Zuordnung konnte nicht gespeichert werden.",507);return;}
    liste.g[suchSlot]=d;
  }
  if(neu)++revision;
  zuletzt[suchSlot]=z;
  if(!idSichern(suchSlot,d.ip,treffer.id)){fehlertext("Leuchte bestätigt. Die Kennung konnte nicht gespeichert werden.",507);return;}
  antwort(neu?"{\"found\":true,\"changed\":true}":"{\"found\":true,\"changed\":false}");
}
inline void api(const String& op,cJSON* r){
  if(!WlanProfil::online()||ueberAP()){
    fehlertext("Den QR-Import im Heimnetz öffnen. Der C5 benötigt für die Freigabe Internet.",409);return;
  }
  if(op=="lscCode"){
    if(web.client().localIP()!=WiFi.localIP()||WlanProfil::modus!=WlanProfil::Modus::Online){
      fehlertext("Benutzercode nur im Heimnetz verfügbar.",403);return;
    }
    codeDialog(r);return;
  }
  const char *flow=text(r,"flow");
  if(strlen(flow)!=32||strspn(flow,"0123456789abcdef")!=32){fehlertext("Ungültiger Importvorgang.");return;}
  double t=cJSON_GetNumberValue(feld(r,"time"));
  if(t>1700000000&&t<4102444800.0){timeval tv{(time_t)t,0};settimeofday(&tv,nullptr);}
  if(op=="lscLocate"){lokaleSuche(r);return;}
  if(op=="lscStart"){starten(r);return;}
  if(schritt==Schritt::Aus || !offenBis(bis) || auftrag!=flow || web.client().remoteIP()!=browser){
    fehlertext("Der Import ist abgelaufen. Öffne den QR-Import erneut.",410);return;
  }
  if(op=="lscStop"){bool ok=ende();antwort(ok?"{\"closed\":true}":"{\"closed\":false}");return;}
  if(op=="lscLocated"){lokalPruefen();return;}
  if(op=="lscPoll"){poll();return;}
  if(op=="lscHomes"){wohnungen();return;}
  if(op=="lscList"){geraete(r);return;}
  if(op=="lscFind"&&schritt==Schritt::Auswahl){
    empfangen();
    if(cJSON_IsTrue(feld(r,"again"))){
      for(auto& d:lampen)if(!d.erkannt||d.mehrdeutig){d.erkannt=d.mehrdeutig=false;d.ip[0]=0;}
      if(millis()-letzteSuche>=2000)sendeSuche();
    }
    auswahl();return;
  }
  if(op=="lscSave"){importieren(r);return;}
  fehlertext("Unbekannter Importschritt.");
}
} // namespace Zuhause::LSC
