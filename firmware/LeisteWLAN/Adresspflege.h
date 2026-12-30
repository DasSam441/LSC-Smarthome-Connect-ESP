#pragma once
// Im Heimnetz nur bekannte Geräte. Keine Suche nach offenen Ports.
// Nach der Kennung folgt bei einer Adressänderung ein authentifizierter
// Statusabruf. Bei Misserfolg bleibt die gespeicherte Zuordnung unverändert.
namespace Zuhause::Adressen {
enum Ergebnis : uint8_t { Unbekannt, Suche, Gemeldet, Geprueft, Geaendert, Fehlt, Konflikt, Fehler };
static Ergebnis stand[plaetze]{};
static WiFiUDP udp;
static bool aktiv=false,manuell=false,wartet=false,online=false;
static uint32_t seit=0,naechste=0,versuch=0,standRev=0,adresse=0;
static int slot=-1;
static TapoNetz::Bindung tapo{};
static uint32_t treffer=0,gefunden=0;
static bool doppelt=false;
inline void beenden(){
  if(aktiv){
    if(tapo.kennung[0])udp.stop();
    else if(LSC::schritt==LSC::Schritt::Aus){LSC::funkEnde();LSC::lampen.clear();}
    if(slot>=0&&stand[slot]==Suche)stand[slot]=Unbekannt;
  }
  aktiv=false;doppelt=false;versuch=treffer=gefunden=0;
  clearMem((char*)&tapo,sizeof tapo);
}
inline void pause(){
  beenden();wartet=false;slot=-1;manuell=false;naechste=millis()+90000;
}
inline void fehlschlag(){
  if(!wartet&&!aktiv)naechste=millis()+1200;
}
inline void starten(bool alle){
  beenden();slot=-1;manuell=alle;wartet=true;standRev=revision;
}
inline bool beginnen(int id){
  Geraet d{};
  struct Weg {Geraet &d;~Weg(){clearMem((char*)&d,sizeof d);}} weg{d};
  if(!hole(id,d)||!Rennen::heimnetz(id))return false;
  if(d.typ==Tapo&&TapoNetz::bekannt(id)){
    if(!lesen(TapoNetz::bindung(id).c_str(),&tapo,sizeof tapo)||!udp.begin(0)){
      stand[id]=Fehler;clearMem((char*)&tapo,sizeof tapo);return false;
    }
  }else if(d.typ==Tuya35||d.typ==Tuya34){
    LSC::Lampe l{};
    if(!LSC::idLesen(id,d.ip,l.id)){
      // Nur ein altes Profil ohne Kennung lernt einmal an der bestätigten IP.
      LSC::lernAdresse=d.ip;
    }
    LSC::lampen.clear();LSC::lampen.push_back(l);
  }else return false;
  stand[id]=Suche;seit=millis();aktiv=true;
  return true;
}
inline void empfange(){
  if(!tapo.kennung[0]){
    LSC::empfangen();
    if(LSC::lampen.size()!=1)return;
    const auto &l=LSC::lampen[0];IPAddress ip;
    if(l.mehrdeutig)doppelt=true;
    if(l.erkannt&&ip.fromString(l.ip)&&lokal(ip))treffer=uint32_t(ip);
  }else{
    for(int k=0;k<4;k++){
      int n=udp.parsePacket();if(n<=0)break;
      auto ip=udp.remoteIP();
      if(n<18||n>2048||!lokal(ip)||udp.remotePort()!=20002){udp.clear();continue;}
      std::unique_ptr<char[]> buf(new(std::nothrow) char[n+1]);
      if(!buf){udp.clear();return;}
      if(udp.read((uint8_t*)buf.get(),n)!=n||buf[0]!=2||buf[16]!='{')continue;
      buf[n]=0;TapoNetz::Leiste l{};
      if(!TapoNetz::erkennen(buf.get()+16,l)||l.werk==1||l.version!=2||l.port!=80||
         strcmp(l.verfahren,"KLAP")||strcmp(l.kennung,tapo.kennung)||strcasecmp(l.mac,tapo.mac))continue;
      if(treffer&&treffer!=uint32_t(ip))doppelt=true;
      treffer=uint32_t(ip);
    }
  }
  if(treffer&&!gefunden)gefunden=millis();
}
inline Ergebnis pruefen(){
  if(doppelt)return Konflikt;
  if(!treffer)return Fehlt;
  const IPAddress ip(treffer);
  Geraet d{};
  struct Weg {Geraet &d;~Weg(){clearMem((char*)&d,sizeof d);}} weg{d};
  if(revision!=standRev||!hole(slot,d)||!lokal(ip))return Fehler;
  const bool istTapo=tapo.kennung[0]!=0;
  if(!istTapo&&(LSC::lampen.size()!=1||LSC::lampen[0].version!=d.typ))return Konflikt;
  const bool neu=ip.toString()!=d.ip;
  if(!neu&&!manuell&&(istTapo||!LSC::lernAdresse.length()))return Gemeldet;
  ip.toString().toCharArray(d.ip,sizeof d.ip);
  for(int id=0;id<plaetze;id++)if(id!=slot){
    Geraet alt{};bool belegt=hole(id,alt)&&blockiert(alt,d);
    clearMem((char*)&alt,sizeof alt);
    if(belegt)return Konflikt;
  }
  Zustand z{};
  if(!bedienen(d,Aktion{},z))return Fehler;
  if(neu){
    if(!slot){
      ziel=ip;zielGesetzt=true;memcpy(key,d.geheim,17);
      const bool ok=LeistenSpeicher::sichern();LeistenSpeicher::laden();
      if(!ok||!zielGesetzt||ziel!=ip)return Fehler;
    }else{
      auto l=std::make_unique<Liste>(liste);l->g[slot]=d;
      const bool ok=speichern("liste",l.get(),sizeof(Liste));
      clearMem((char*)l.get(),sizeof(Liste));
      if(!ok)return Fehler;
      liste.g[slot]=d;
    }
    standRev=++revision;
  }
  if(!istTapo&&!LSC::idSichern(slot,d.ip,LSC::lampen[0].id))return Fehler;
  zuletzt[slot]=z;return neu?Geaendert:Geprueft;
}
inline bool frei(){
  return listeOK&&!wartung&&!wechselAb&&!neuAb&&!scan&&!TapoNetz::ab&&
    LSC::schritt==LSC::Schritt::Aus&&!Rennen::beschaeftigt()&&!Rennen::startphase&&
    Direkt::phase!=Direkt::Phase::Gesendet;
}
inline void tick(){
  if(!WlanProfil::online()||WlanProfil::modus!=WlanProfil::Modus::Online){
    if(online)pause();
    online=false;return;
  }
  const uint32_t jetzt=millis();
  if(!online||adresse!=uint32_t(WiFi.localIP())){
    pause();online=true;adresse=uint32_t(WiFi.localIP());naechste=jetzt+2700;
  }
  if(!frei()||(wartet&&standRev!=revision)){
    if(wartet){pause();naechste=jetzt+4500;}
    return;
  }
  if(!wartet){
    if(int32_t(jetzt-naechste)<0)return;
    starten(false);
  }
  if(!aktiv){
    while(++slot<plaetze)if(beginnen(slot))break;
    if(!aktiv){pause();return;}
  }
  if(!versuch||jetzt-versuch>=2150){
    versuch=jetzt;
    if(tapo.kennung[0])TapoNetz::anfragen(udp,WiFi.broadcastIP());
    else LSC::sendeSuche();
  }
  empfange();
  if((treffer&&millis()-gefunden>=220)||doppelt||millis()-seit>=7200){
    stand[slot]=pruefen();beenden();
  }
}
inline void api(bool startenJetzt,cJSON *r){
  if(ueberAP()||!WlanProfil::online()||web.client().localIP()!=WiFi.localIP()){
    fehlertext("Im Heimnetz öffnen.",409);return;
  }
  if(startenJetzt){
    if(!frei()||zahl(r,"rev")!=int(revision)){
      fehlertext("Leuchten aktualisieren oder laufende Probe abwarten.",409);return;
    }
    starten(true);
  }
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  cJSON_AddBoolToObject(j.get(),"running",wartet);
  cJSON_AddNumberToObject(j.get(),"rev",revision);
  auto *a=cJSON_AddArrayToObject(j.get(),"states");
  for(int i=0;i<plaetze;i++)cJSON_AddItemToArray(a,cJSON_CreateNumber(stand[i]));
  antwort(json(j.get()));
}
} // namespace Zuhause::Adressen
