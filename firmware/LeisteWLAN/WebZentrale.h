#pragma once
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <lwip/sockets.h>
#include <ESPmDNS.h>
#include "Index.h"

namespace Zuhause {
static WebServer web(80);
static uint8_t dauerAP=0;
static uint32_t rennleitung=0;
static bool bereit=false, mdns=false, apAn=false, scan=false, wartung=false;
static uint32_t offlineSeit=0, apSeit=0, neuAb=0, wechselAb=0, scanAb=0;
static String apName;
static WlanProfil::Profil neuNetz{};
static bool offenBis(uint32_t t){return t && (int32_t)(t-millis())>0;}
static bool faellig(uint32_t t){return t && !offenBis(t);}
static void kopf(){
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("X-Content-Type-Options","nosniff");
  web.sendHeader("Referrer-Policy","no-referrer");
  web.sendHeader("Content-Security-Policy","default-src 'self'; style-src 'self' 'unsafe-inline'; script-src 'self'; connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'; form-action 'self'; base-uri 'none'");
}
static void antwort(const String& body,int status=200){kopf();web.send(status,"application/json; charset=utf-8",body);}
static void fehlertext(const char *msg,int status=400){
  JSON j(cJSON_CreateObject(),cJSON_Delete);cJSON_AddStringToObject(j.get(),"error",msg);antwort(json(j.get()),status);
}
static bool ueberAP(){
  auto remote=web.client().remoteIP();
  return apAn && web.client().localIP()==WiFi.softAPIP() &&
         remote[0]==192 && remote[1]==168 && remote[2]==247;
}
static void apStart(){
  if(apAn || !bereit)return;
  WiFi.persistent(false);
  IPAddress ap(192,168,247,1);
  if(WiFi.mode(WIFI_AP_STA) && WiFi.softAPConfig(ap,ap,IPAddress(255,255,255,0)) &&
       WiFi.softAP(apName.c_str(),nullptr,1,false,4)){
    apAn=true;apSeit=millis(); WlanProfil::mitAP=true;
  }else {WiFi.softAPdisconnect(true);offlineSeit=millis();}
}
static void apStopp(){
  if(!apAn)return;
  WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA);
  apAn=false; WlanProfil::mitAP=false;
}
static void verwalteNetz(){
  if(faellig(neuAb)){ESP.restart();return;}
  if(faellig(wechselAb)){
    wechselAb=0;
    trenneLeuchten();
    LeistenSpeicher::trennen();
    WlanProfil::neu(neuNetz.ssid,neuNetz.passwort);
    WlanProfil::verwerfen(neuNetz);
  }
  if(WlanProfil::wechselFertig){
    WlanProfil::wechselFertig=false;
    LeistenSpeicher::laden();
    for(auto &z:zuletzt)z=Zustand{};
  }
  if(scan && faellig(scanAb)){WiFi.scanDelete();scan=false;}
  if(wartung||Einrichtung::aktiv||Netztest::aktiv)return;
  if(WlanProfil::online()){
    offlineSeit=0;
    if(!mdns){
      mdns=MDNS.begin("smart-c5");
      if(mdns)MDNS.addService("http","tcp",80);
    }
    if(apAn && !dauerAP && millis()-apSeit>90000 && !WiFi.softAPgetStationNum())apStopp();
  }else{
    if(!offlineSeit)offlineSeit=millis();
    if(mdns){MDNS.end();mdns=false;}
  }
  if(!apAn && (dauerAP || !WlanProfil::gespeichert || (offlineSeit && millis()-offlineSeit>42000)))apStart();
}
namespace TapoNetz { inline bool bekannt(int id);inline bool loeschen(int id); }
namespace Adressen {inline void fehlschlag();}
namespace Rennen {inline bool beschaeftigt();inline void abbrechen(int id);}
namespace Strecke {inline void schliessen();}
namespace Treiber {inline void beschreiben(cJSON*,int,const Geraet&);}
} // namespace Zuhause
#include "Streckenprofile.h"
namespace Zuhause {
static void daten(){
  JSON doc(cJSON_CreateObject(),cJSON_Delete);auto *r=doc.get();
  cJSON_AddNumberToObject(r,"version",1);cJSON_AddNumberToObject(r,"rev",revision);
  cJSON_AddBoolToObject(r,"online",WlanProfil::online());
  cJSON_AddBoolToObject(r,"stored",WlanProfil::gespeichert);
  cJSON_AddBoolToObject(r,"permanent",dauerAP);
  cJSON_AddBoolToObject(r,"ap",apAn);cJSON_AddBoolToObject(r,"viaAP",ueberAP());
  cJSON_AddStringToObject(r,"apName",apName.c_str());
  cJSON_AddStringToObject(r,"address",WiFi.localIP().toString().c_str());
  cJSON_AddNumberToObject(r,"rssi",WiFi.RSSI());
  cJSON_AddNumberToObject(r,"uptime",millis()/1000);
  static const uint32_t laenge=ESP.getSketchSize();
  const auto *app=esp_ota_get_running_partition();
  cJSON_AddNumberToObject(r,"firmwareBytes",laenge);
  cJSON_AddNumberToObject(r,"slotBytes",app?app->size:0);
  cJSON_AddNumberToObject(r,"flashBytes",ESP.getFlashChipSize());
  cJSON_AddStringToObject(r,"ssid",WlanProfil::online()?WiFi.SSID().c_str():"");
  cJSON_AddBoolToObject(r,"testing",wechselAb || WlanProfil::modus==WlanProfil::Modus::Test);
  cJSON_AddNumberToObject(r,"wifiResult",(int)WlanProfil::ergebnis);
  cJSON_AddBoolToObject(r,"listOk",listeOK);
  cJSON_AddStringToObject(r,"trackHost",rennleitung?IPAddress(rennleitung).toString().c_str():"");
  auto *arr=cJSON_AddArrayToObject(r,"devices");
  int frei=0;
  for(int i=0;i<plaetze;i++){
    Geraet d{};
    if(hole(i,d)){
      auto *j=cJSON_CreateObject();cJSON_AddItemToArray(arr,j);
      eintrag(d,j);
      cJSON_AddNumberToObject(j,"role",liste.rolle[i]);
      cJSON_AddNumberToObject(j,"id",i);
      cJSON_AddBoolToObject(j,"startPlan",Profile::aktiv(i));
      if(d.typ==Tapo)cJSON_AddBoolToObject(j,"tapoBound",TapoNetz::bekannt(i));
      Treiber::beschreiben(j,i,d);
      statusJSON(j,zuletzt[i]);
    }else if(i>0)++frei;
    clearMem((char*)&d,sizeof(d));
  }
  cJSON_AddNumberToObject(r,"free",frei);
  antwort(json(r));
}
static bool feldKopie(char *out,size_t maxlen,const char *in){
  if(strlen(in)>=maxlen || strpbrk(in,"\r\n"))return false;
  strlcpy(out,in,maxlen);return true;
}
static bool fuellen(cJSON *j,Geraet& d,int id){
  int typ=zahl(j,"type"), art=zahl(j,"kind"), kanal=zahl(j,"channel",0);
  if(typ<1 || typ>Shelly || art<0 || art>Dimmer || kanal<0 || kanal>255)return false;
  Geraet alt{};
  bool vorhanden=hole(id,alt);
  if(!feldKopie(d.name,sizeof(d.name),text(j,"name"))||
     !feldKopie(d.raum,sizeof(d.raum),text(j,"room"))||
     !feldKopie(d.ip,sizeof(d.ip),text(j,"ip")))return false;
  d.typ=typ;d.art=art;d.kanal=kanal;d.favorit=cJSON_IsTrue(feld(j,"favorite"));
  if(!feldKopie(d.geheim,sizeof(d.geheim),text(j,"secret")))return false;
  if(!d.geheim[0] && vorhanden && d.typ==alt.typ)memcpy(d.geheim,alt.geheim,sizeof(d.geheim));
  if(!typPasst(d))return false;
  if(!id && (!vorhanden || d.typ!=alt.typ || d.art!=alt.art ||
             strcmp(d.ip,alt.ip) || strcmp(d.geheim,alt.geheim)))return false;
  return true;
}
static bool blockiert(const Geraet &a,const Geraet &b) {
  return !strcmp(a.ip,b.ip) && !(a.typ==b.typ && a.art==Schalter && b.art==Schalter &&
    (a.typ==Shelly||a.typ==Tuya35||a.typ==Tuya34) && a.kanal!=b.kanal);
}
static void aendern(cJSON *r,bool loeschen){
  if(Rennen::beschaeftigt()){fehlertext("Eine Startfolge läuft.",409);return;}
  if(!listeOK || zahl(r,"rev")!=int(revision)){fehlertext("Geräteliste hat sich geändert. Bitte neu laden.",409);return;}
  auto neu=std::make_unique<Liste>(liste);
  Geraet primaer{};bool hat=hole(0,primaer);
  int id=zahl(r,"id");
  if(loeschen) {
    if(id<0 || id>=plaetze || (id==0 && !hat)){fehlertext("Gerät fehlt.");return;}
    if(id==0&&!cJSON_IsTrue(feld(r,"confirmed"))){fehlertext("Entfernen bestätigen.");return;}
    if(!TapoNetz::loeschen(id)){fehlertext("Tapo-Zuordnung konnte nicht entfernt werden.",507);return;}
    if(!Profile::entfernen(id)){fehlertext("Ampelprofil konnte nicht gelöscht werden.",507);return;}
    if(id==0){
      if(!cJSON_IsTrue(feld(r,"confirmed")) || !LeistenSpeicher::loeschen()){
        fehlertext("Leiste konnte nicht entfernt werden.");return;
      }
    }
    neu->g[id]=Geraet{};neu->rolle[id]=Reserve;
  }else{
    auto *items=feld(r,"devices");int n=cJSON_GetArraySize(items);
    if(!cJSON_IsArray(items)||!n||n>plaetze){fehlertext("Keine gültige Geräteliste.");return;}
    for(int k=0;k<n;k++){
      auto *j=cJSON_GetArrayItem(items,k);
      id=zahl(j,"id");
      if(id<0){
        for(id=1;id<plaetze && neu->g[id].typ;id++){}
      }else if(n>1 || id>=plaetze || (id && !liste.g[id].typ)){
        fehlertext("Ungültiger Eintrag.");return;
      }
      Geraet d{};
      if(id>=plaetze){fehlertext("Alle zwölf zusätzlichen Plätze sind belegt.");return;}
      if(!fuellen(j,d,id)){fehlertext("Name, Adresse, Typ, Kanal oder Zugangsdaten prüfen.");return;}
      if(TapoNetz::bekannt(id)&&(d.typ!=Tapo||d.art!=LichtRGB||strcmp(d.geheim,liste.g[id].geheim)||strcmp(d.ip,liste.g[id].ip))){
        fehlertext("Bei einer verbundenen Tapo die Adresse über die WLAN-Suche ändern.",409);return;
      }
      for(int p=0;p<plaetze;p++){
        const Geraet &andere=p?neu->g[p]:primaer;
        if(p!=id && (p?andere.typ!=0:hat) && blockiert(d,andere)){
          fehlertext("Diese Adresse und dieser Kanal sind schon vergeben.",409);return;
        }
      }
      if(!id){memset(d.geheim,0,sizeof(d.geheim));}
      if(!setzeRolle(*neu,id,j)){fehlertext("Streckenfunktion prüfen.");return;}
      neu->g[id]=d;
    }
  }
  if(!loeschen)for(int i=1;i<plaetze;i++){
    if(liste.g[i].typ&&(neu->g[i].typ!=liste.g[i].typ||neu->g[i].art!=liste.g[i].art||
       strcmp(neu->g[i].geheim,liste.g[i].geheim))&&!Profile::entfernen(i)){
      fehlertext("Ampelprofil konnte nicht zurückgesetzt werden.",507);return;
    }
  }
  if(!speichern("liste",neu.get(),sizeof(Liste))){fehlertext("Flash-Speicher konnte nicht bestätigt werden.",507);return;}
  for(int i=0;i<plaetze;i++)if(memcmp(&neu->g[i],&liste.g[i],sizeof(Geraet)))zuletzt[i]=Zustand{};
  for(int i=0;i<plaetze;i++)if(neu->rolle[i]!=liste.rolle[i]||memcmp(&neu->g[i],&liste.g[i],sizeof(Geraet)))Rennen::abbrechen(i);
  trenneLeuchten();liste=*neu;++revision;antwort("{\"saved\":true}");
}
// Adresse oder WLAN der USB-Leiste nur nach erfolgreichem Lesen mit dem
// vorhandenen Geräteschlüssel ändern. Der Browser kennt den Schlüssel nie.
static void neuZuordnen(cJSON *r){
  Geraet d{};
  if(!hole(0,d) || zahl(r,"rev")!=int(revision) || !feldKopie(d.ip,sizeof(d.ip),text(r,"ip")) || !typPasst(d)){
    fehlertext("Bitte Adresse und Gerätezuordnung prüfen.");return;
  }
  for(int n=1;n<plaetze;n++)if(liste.g[n].typ && blockiert(d,liste.g[n])){
    fehlertext("Adresse bereits vergeben.");return;
  }
  IPAddress ip;ip.fromString(d.ip);
  if(WlanProfil::modus!=WlanProfil::Modus::Online || !lokal(ip)){
    fehlertext("Die Leiste muss im aktuellen Heimnetz sein.");return;
  }
  Zustand z;
  if(!bedienen(d,Aktion{},z)){
    fehlertext("Die Leiste hat sich an dieser Adresse nicht bestätigt. Zuordnung unverändert.",502);return;
  }
  ziel=ip;zielGesetzt=true;memcpy(key,d.geheim,17);
  bool ok=LeistenSpeicher::sichern();
  clearMem((char*)&d,sizeof(d));LeistenSpeicher::laden();
  if(!ok || !zielGesetzt || ziel!=ip){fehlertext("Speichern nicht bestätigt.",507);return;}
  zuletzt[0]=z;++revision;antwort("{\"saved\":true}");
}
} // namespace Zuhause
#include "Direktsignal.h"
#include "LSCImport.h"
#include "TapoNetz.h"
#include "Lichttreiber.h"
#include "Startampel.h"
#include "Streckensignal.h"
#include "Adresspflege.h"
namespace Zuhause {
static void schaltwunsch(cJSON *r,bool abschnitt=false){
  int id=zahl(r,"id");Geraet d{};
  if(!hole(id,d) || zahl(r,"rev")!=int(revision)){fehlertext("Geräteliste neu laden.",409);return;}
  int art=zahl(r,"action");Aktion a;
  a.h=zahl(r,"h",0);a.s=zahl(r,"s",100);a.v=zahl(r,"v",50);
  if(art<0 || art>5 || a.h<0 || a.h>359 || a.s<0 || a.s>100 || a.v<(abschnitt&&art==3?0:1) || a.v>100){
    fehlertext("Ungültiger Steuerwert.");return;
  }
  if(!WlanProfil::online() || WlanProfil::modus!=WlanProfil::Modus::Online){fehlertext("C5 ist noch nicht im Heimnetz.",503);return;}
  if(id==0){
    LeistenSpeicher::Profil p{};
    bool gleich=LeistenSpeicher::lesen(p) && WiFi.SSID()==p.netzname;
    LeistenSpeicher::verwerfen(p);
    if(!gleich){fehlertext("Die ursprüngliche Leiste ist einem anderen WLAN zugeordnet.",409);return;}
  }
  a.was=(Aktion::Was)art;
  // Uhrzeit kommt lokal vom Browser. Ohne externen Zeitdienst.
  double epoch=cJSON_GetNumberValue(feld(r,"time"));
  if(epoch>1700000000 && epoch<4102444800.0){timeval tv{(time_t)epoch,0};settimeofday(&tv,nullptr);}
  if(art && time(nullptr)<1700000000){fehlertext("Browseruhr prüfen.");return;}
  if(abschnitt){
    Rennen::dialog(text(r,"op"),r,id,d);clearMem((char*)&d,sizeof d);return;
  }
  if(Rennen::beschaeftigt()){
    fehlertext("Eine Startfolge läuft. Bei einer Probe zuerst Stopp drücken.",409);return;
  }
  if(art)Rennen::abbrechen(id);
  const bool direkt=cJSON_IsTrue(feld(r,"fast")) && d.typ==Tuya35 && d.art==LichtRGB;
  if(direkt && art){
    if(a.was==Aktion::Helligkeit){fehlertext("Für die Farbleuchte Farbe oder Weiß wählen.");return;}
    Direkt::senden(id,d,a);return;
  }
  Zustand z;
  const bool tapoRGB=d.typ==Tapo&&d.art==LichtRGB&&a.was!=Aktion::Helligkeit;
  const bool quittung=tapoRGB&&cJSON_IsTrue(feld(r,"fast"))&&
    (a.was==Aktion::Farbe||a.was==Aktion::Weiss||a.was==Aktion::Aus);
  TapoZonen::Messung dauer;
  auto ausfuehren=[&](){return tapoRGB?TapoZonen::bedienenWeb(id,d,a,z,quittung,dauer):bedienen(d,a,z);};
  bool ok=ausfuehren();
  if(!ok && art==0){if(!tapoRGB)delay(650);ok=ausfuehren();}
  if(!ok){
    zuletzt[id]=Zustand{};Adressen::fehlschlag();
    fehlertext(art?"Keine Bestätigung. Zustand prüfen, bevor du erneut schaltest.":"Keine Antwort. IP-Adresse, Geräteprofil und lokalen Zugang prüfen.",502);
    return;
  }
  if(direkt)Direkt::bereit(id);
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  if(quittung){
    zuletzt[id]=Zustand{};
    cJSON_AddBoolToObject(j.get(),"ack",true);
    cJSON_AddBoolToObject(j.get(),"confirmed",false);
    cJSON_AddBoolToObject(j.get(),"warm",dauer.warm);
    cJSON_AddNumberToObject(j.get(),"connectMs",dauer.verbindung);
    cJSON_AddNumberToObject(j.get(),"ackMs",dauer.antwort);
    antwort(json(j.get()));return;
  }
  zuletzt[id]=z;
  statusJSON(j.get(),z);
  const auto &ziel=Rennen::ziele[id];
  if(!art&&z.an==1&&ziel.quittiert&&ziel.zuletztGesendet.art==Rennplan::Ausgabe::Farbe){
    cJSON_AddNumberToObject(j.get(),"lastStart",int(ziel.lauf.phase));
    cJSON_AddNumberToObject(j.get(),"lastHue",ziel.zuletztGesendet.farbe);
    cJSON_AddNumberToObject(j.get(),"startLevel",ziel.zuletztGesendet.hell);
  }
  antwort(json(j.get()));
}
} // namespace Zuhause
namespace Zuhause {
static void api(){
  String host=web.hostHeader();host.toLowerCase();
  if(host.endsWith(":80"))host.remove(host.length()-3);
  String origin=web.header("Origin");
  if((host!="smart-c5.local" && host!=web.client().localIP().toString()) ||
     (origin.length() && origin!=String("http://")+web.hostHeader()) ||
     web.header("X-C5")!="1" || web.clientContentLength()>12288){
    fehlertext("Nur direkt im lokalen Netz öffnen.",403);return;
  }
  String body=web.arg("plain");
  if(body.length()>12288 || body.indexOf("\\u0000")>=0){fehlertext("Ungültige Eingabe.");return;}
  auto obj=parse(body.c_str());auto *r=obj.get();
  if(!cJSON_IsObject(r)){fehlertext("Ungültige Eingabe.");return;}
  String op=text(r,"op");
  if(!ueberAP() && !lokal(web.client().remoteIP())){fehlertext("Nur im lokalen Netz erreichbar.",403);return;}
  if(op=="locateAll"||op=="locateState"){Adressen::api(op=="locateAll",r);return;}
  if(Adressen::wartet&&(op.startsWith("lsc")||op.startsWith("tapo")||op=="wifi"||op=="scan"))Adressen::pause();
  if(op=="tapoFind"||op=="tapoState"||op=="tapoJoin"||op=="tapoResume"||op=="tapoLocate"){TapoNetz::api(op,r);return;}
  if(op.startsWith("lsc")){LSC::api(op,r);return;}
  if(op=="raceTest"||op=="raceStop"||op=="raceState"||op=="sector"){
    const double epoch=cJSON_GetNumberValue(feld(r,"time"));
    if(time(nullptr)<1700000000&&epoch>1700000000&&epoch<4102444800.0){
      timeval tv{(time_t)epoch,0};settimeofday(&tv,nullptr);
    }
    Rennen::gruppe(op,r);return;
  }
  if(op=="track"){Strecke::einstellen(r);return;}
  if(op=="signalStatus"){Direkt::status(r);return;}
  if(op=="overview"){daten();return;}
  if(op=="rebind"){neuZuordnen(r);return;}
  if(op=="stripStored"||op=="stripPreview"||op=="stripSave"||op=="stripTry"||op=="stripStop"||op=="stripState"){
    if(zahl(r,"action")!=(op=="stripTry"?3:op=="stripStop"?1:0)){fehlertext("Ungültige Ampelaktion.");return;}
    schaltwunsch(r,true);return;
  }
  if(op=="stripInfo"||op=="stripPaint"){
    if(zahl(r,"action")!=(op=="stripInfo"?0:3)){fehlertext("Unbekannte Abschnittsaktion.");return;}
    schaltwunsch(r,true);return;
  }
  if(op=="read" || op=="set"){
    if((op=="read")!=(zahl(r,"action")==0)){fehlertext("Ungültige Aktion.");return;}
    schaltwunsch(r);return;
  }
  if(op=="save" || op=="delete"){aendern(r,op=="delete");return;}
  if(op=="wifi"){
    const char *name=text(r,"ssid"),*pw=text(r,"password");
    if(!*name || strlen(name)>32 || strlen(pw)<8 || strlen(pw)>63 || strpbrk(name,"\r\n") || strpbrk(pw,"\r\n") ||
       wechselAb || WlanProfil::modus==WlanProfil::Modus::Test || WiFi.scanComplete()==WIFI_SCAN_RUNNING){
      fehlertext("Bitte Netzname und Passwort prüfen oder laufende Suche abwarten.");return;
    }
    strlcpy(neuNetz.ssid,name,sizeof(neuNetz.ssid));strlcpy(neuNetz.passwort,pw,sizeof(neuNetz.passwort));
    wechselAb=millis()+900;antwort("{\"testing\":true}");return;
  }
  if(op=="scan"){
    if(wechselAb || WlanProfil::modus==WlanProfil::Modus::Test){fehlertext("WLAN-Wechsel läuft.");return;}
    if(!scan){
      WiFi.scanDelete();
      int rc=WiFi.scanNetworks(true,false,false,200);
      if(rc==WIFI_SCAN_FAILED){fehlertext("Suche konnte nicht starten.",503);return;}
      scan=true;scanAb=millis()+30000;
    }
    int n=WiFi.scanComplete();
    if(n==WIFI_SCAN_RUNNING){antwort("{\"pending\":true}");return;}
    JSON doc(cJSON_CreateObject(),cJSON_Delete);auto *arr=cJSON_AddArrayToObject(doc.get(),"networks");
    for(int i=0;i<n && i<35;i++){
      String ss=WiFi.SSID(i);
      if(!ss.length() || ss==apName)continue;
      cJSON_AddItemToArray(arr,cJSON_CreateString(ss.c_str()));
    }
    WiFi.scanDelete();scan=false;antwort(json(doc.get()));return;
  }
  if(op=="ap"){
    uint8_t an=cJSON_IsTrue(feld(r,"permanent"));
    if(!speichern("apmodus",&an,sizeof(an))){fehlertext("AP-Modus nicht gespeichert.",507);return;}
    dauerAP=an;
    antwort("{\"saved\":true}");
    if(!an && WlanProfil::online() && apAn){delay(180);apStopp();}
    else if(an || !WlanProfil::online())apStart();
    return;
  }
  if(op=="restart" && !wechselAb && WlanProfil::modus!=WlanProfil::Modus::Test){neuAb=millis()+800;antwort("{}");return;}
  fehlertext("Aktion nicht verfügbar.");
}
static void indexSeite(){
  kopf();web.sendHeader("Content-Encoding","gzip");
  web.send_P(200,"text/html; charset=utf-8",(const char*)Startseite,sizeof(Startseite));
}
static void jsSeite(){
  kopf();web.sendHeader("Content-Encoding","gzip");
  web.send_P(200,"application/javascript; charset=utf-8",(const char*)Skript,sizeof(Skript));
}
static bool usb(const char *z){
  if(strncmp(z,"WEB ",4))return false;
  if(!bereit){Serial.println("WEB SPEICHERFEHLER");return true;}
  if(!strcmp(z,"WEB INFO")){
    Serial.printf("C5WEB IP=%s AP=%u WLAN=%u LED=%u LISTE=%u\n",WiFi.localIP().toString().c_str(),apAn,WlanProfil::online(),
                  LeistenSpeicher::quelle==LeistenSpeicher::Quelle::Flash,listeOK);
  }else if(!strcmp(z,"WEB QRTEST") && LSC::schritt==LSC::Schritt::Aus && WlanProfil::online()){
    // Nur bei explizitem USB-Aufruf. Keine Nutzerkennung, Anmeldung oder Schaltaktion.
    bool qr=LSC::bild("fixture");Freigabe::weg(LSC::raster);
    Freigabe::Konto test;test.refresh="fixture";test.token="fixture";
    Freigabe::Anfrage a;a.rid="11111111-2222-4333-8444-555555555555";a.zeit="1700000000000";
    String enc;Freigabe::Bytes b;
    // Testantwort mit dem Tuya Device Sharing SDK 0.2.15 für fiktive Daten erstellt.
    bool sdk=Freigabe::vorbereiten(test,a,"",enc) &&
      Freigabe::auspacken("MkdlV3NTdFJyaXNH4SA4vpHzXoES3lv1i2SI0y0rXW+eTv14Qhxjlpy3e6gb",a.key,b) &&
      !strcmp((const char*)b.data(),R"([{"name":"Test"}])");
    Freigabe::weg(b);test.leeren();
    String res;
    int status=Freigabe::https(String(Freigabe::gateway)+"/",false,"",res);
    Freigabe::weg(res);
    Serial.printf("C5TEST QR=%u SDK=%u HTTPS=%d HEAP=%u\n",unsigned(qr),unsigned(sdk),status,unsigned(ESP.getFreeHeap()));
  }else if(!strcmp(z,"WEB AP START")){
    wartung=false;apStart();Serial.println(apAn?"WEB AP OK":"WEB AP FEHLER");
  }else Serial.println("UNBEKANNT");
  return true;
}
static void starten(){
  nvs_handle_t h;
  if(nvs_open("c5-home",NVS_READWRITE,&h)!=ESP_OK)return;
  size_t len=0;
  auto listenStatus=nvs_get_blob(h,"liste",nullptr,&len);
  // Entferne nur die veralteten Browserfreigaben des Vorabstands.
  if(nvs_erase_key(h,"zugang")==ESP_OK)nvs_commit(h);
  nvs_close(h);
  listeOK=rollenLaden(liste,listenStatus,len);
  Profile::laden();
  TapoNetz::laden();
  if(!lesen("trackHost",&rennleitung,sizeof(rennleitung)))rennleitung=0;
  if(!lesen("apmodus",&dauerAP,sizeof(dauerAP)) || dauerAP!=1)dauerAP=0;
  if(WiFi.getMode()==WIFI_OFF){WiFi.persistent(false);WiFi.mode(WIFI_STA);}
  revision=esp_random()&0x3fffffff;
  char name[24];snprintf(name,sizeof(name),"Smart-C5-%04X",unsigned(ESP.getEfuseMac()&0xffff));
  apName=name; bereit=true;
  const char *headers[]={"X-C5","Origin"};
  web.collectHeaders(headers,2);
  web.on("/",HTTP_GET,indexSeite);web.on("/app.js",HTTP_GET,jsSeite);web.on("/api",HTTP_POST,api);
  web.onNotFound([](){web.send(404,"text/plain","Nicht gefunden");});
  verwalteNetz();web.begin();
}
static void tick(){
  if(!bereit)return;
  verwalteNetz();
  kanal35.pruefen();kanal34.pruefen();TapoZonen::pflege();
  Direkt::pruefen();
  Strecke::tick();
  Rennen::tick();
  LSC::tick();
  TapoNetz::tick();
  Adressen::tick();
  if(!wartung && (apAn || WlanProfil::online()))web.handleClient();
}
} // namespace Zuhause
