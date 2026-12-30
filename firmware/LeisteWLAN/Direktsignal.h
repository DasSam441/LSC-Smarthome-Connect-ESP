#pragma once

// Die Streckenansicht schickt neue Wünsche sofort auf dieselbe lokale
// Verbindung. Der Empfang läuft in der Hauptschleife ohne Wartezeit.
namespace Zuhause::Direkt {
enum class Phase { Leer, Gesendet, Bestaetigt, Quittiert, Fehler };
static Phase phase=Phase::Leer;
static int zielId=-1;
static uint32_t nummer=0, gesendet=0, versandMs=0, letzteDaten=0;
static uint32_t abfrage=0, frageZeit=0, pingZeit=0;
static int quittungMs=-1, bestaetigtMs=-1;
static uint8_t versuche=0;
static unsigned ausstehend=0;
static bool abschnitte=false;
static Aktion wunsch;
static Zustand meldung;

inline void abbrechen(){
  if(phase==Phase::Gesendet)phase=Phase::Fehler;
  kanal35.trennen();
}
inline void bereit(int id){
  if(!kanal35.direkt || zielId!=id){
    abfrage=0;pingZeit=0;ausstehend=0;phase=Phase::Leer;
  }
  zielId=id;
  kanal35.direkt=true;
  letzteDaten=kanal35.letzteAntwort=millis();
}
inline int versenden(int id,const Geraet& d,const Aktion& a,const char *muster=nullptr){
  IPAddress ip;
  if(!ip.fromString(d.ip)||!lokal(ip)||d.typ!=Tuya35||d.art!=LichtRGB){
    return 409;
  }
  uint32_t start=millis();
  if(!vorbereiten(kanal35,ip,d,true)){return 503;}
  char dp[80]{};
  if(!muster)datenpunkte(dp,d,a);
  if(!kanal35.client->sendLightDps(muster?muster:dp)){
    abbrechen();return 502;
  }
  bereit(id);
  gesendet=millis();versandMs=gesendet-start;
  nummer=nummer>=0x3fffffff?1:nummer+1;
  ++ausstehend;
  abschnitte=muster!=nullptr;
  wunsch=a;phase=Phase::Gesendet;versuche=0;
  quittungMs=bestaetigtMs=-1;
  zuletzt[id]=Zustand{};
  return 202;
}
inline void senden(int id,const Geraet& d,const Aktion& a){
  const int status=versenden(id,d,a);
  if(status!=202){
    fehlertext(status==409?"Lokales Farbprofil prüfen.":status==503?"Keine Verbindung verfügbar.":"Versand fehlgeschlagen. Zustand prüfen.",status);
    return;
  }
  antwort(String("{\"sent\":true,\"ticket\":")+nummer+",\"sendMs\":"+versandMs+"}",202);
}
inline void pruefen(){
  if(!kanal35.direkt||!kanal35.client){
    if(phase==Phase::Gesendet)phase=Phase::Fehler;
    return;
  }
  auto &client=*kanal35.client;
  for(unsigned i=0;i<8;i++){
    int cmd=client.nextEvent();
    if(!cmd)break;
    if(cmd<0){abbrechen();return;}
    letzteDaten=millis();
    if(cmd==9){pingZeit=0;continue;}
    if(cmd==13 && ausstehend){
      if(!--ausstehend)quittungMs=int(millis()-gesendet);
    }
    // DP 61 liefert bei dieser Leiste nur eine Empfangsquittung.
    if(abschnitte && phase==Phase::Gesendet && quittungMs>=0)phase=Phase::Quittiert;
    bool aktuell=false;
    if(cmd==16){
      aktuell=abfrage==nummer;
      abfrage=0;
    }else if(cmd==8||cmd==13)aktuell=quittungMs>=0;
    if(abschnitte||phase!=Phase::Gesendet||!aktuell||!client.lastJson().length())continue;
    Geraet profil{};profil.art=LichtRGB;
    Zustand z;
    if(tuyaStatus(client.lastJson(),profil,z)&&passt(z,wunsch)){
      meldung=zuletzt[zielId]=z;
      phase=Phase::Bestaetigt;bestaetigtMs=int(millis()-gesendet);
    }
  }
  const uint32_t jetzt=millis();
  if((pingZeit && jetzt-pingZeit>2600) || (abfrage && jetzt-frageZeit>2600)){
    abbrechen();return;
  }
  if(phase==Phase::Gesendet){
    const uint32_t alter=jetzt-gesendet;
    if(alter>3200){abbrechen();return;}
    if(abschnitte)return;
    // Bei einer schnellen Folge genügt eine geteilte Rückfrage für das letzte Signal.
    // Eine verspätete Antwort einer früheren Abfrage zählt nie für die neue Auswahl.
    const uint32_t nach[]={45,220,650,1550};
    if(!abfrage && versuche<4 && alter>=nach[versuche]){
      if(!client.sendQuery()){abbrechen();return;}
      ++versuche;abfrage=nummer;frageZeit=jetzt;
    }
  }else if(!pingZeit && jetzt-letzteDaten>=7000){
    if(!client.sendHeartbeat()){abbrechen();return;}
    pingZeit=jetzt;
  }
}
inline void status(cJSON *r){
  if(phase==Phase::Leer || zahl(r,"rev")!=int(revision) || zahl(r,"id")!=zielId || zahl(r,"ticket")!=int(nummer)){
    fehlertext("Das Signal wurde abgelöst. Zustand aktualisieren.",409);return;
  }
  if(phase==Phase::Fehler){fehlertext("Keine Bestätigung der Leuchte. Zustand prüfen.",502);return;}
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  cJSON_AddNumberToObject(j.get(),"ticket",nummer);
  cJSON_AddNumberToObject(j.get(),"sendMs",versandMs);
  cJSON_AddNumberToObject(j.get(),"ackMs",quittungMs);
  cJSON_AddNumberToObject(j.get(),"confirmedMs",bestaetigtMs);
  cJSON_AddBoolToObject(j.get(),"confirmed",phase==Phase::Bestaetigt);
  if(phase==Phase::Bestaetigt)statusJSON(j.get(),meldung);
  antwort(json(j.get()));
}
} // namespace Zuhause::Direkt
