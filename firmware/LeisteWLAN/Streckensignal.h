#pragma once

// Nur gezielte Signale an der Heimnetz-Schnittstelle. Ohne gespeicherten
// Absender bleibt der Port geschlossen. Keine Freigabe über den Einrichtungs-AP.
namespace Zuhause::Strecke {
constexpr uint16_t port=5017;
static int sock=-1;
static uint32_t adresse=0, versuch=0, boot=0, vorher=0, seq=0, ticket=0;
static sockaddr_in sender{};
static int stufe=0, versand=-1, quittung=-1, bestaetigt=-1;

inline void schliessen(){
  Rennen::hostAus();
  if(sock>=0){::close(sock);sock=-1;}
  adresse=0;versuch=0;ticket=0;
}
inline void einstellen(cJSON *r){
  if(ueberAP()||!cJSON_IsString(feld(r,"ip"))){fehlertext("Im Heimnetz einrichten.",409);return;}
  String v=text(r,"ip");
  IPAddress ip(uint32_t(0));
  if(v.length()&&(!ip.fromString(v)||ip.type()!=IPv4||!lokal(ip)||ip.toString()!=v)){
    fehlertext("Lokale IPv4-Adresse des C-Hosts prüfen.");return;
  }
  uint32_t neu=uint32_t(ip);
  if(neu!=rennleitung){
    if(!speichern("trackHost",&neu,sizeof neu)){fehlertext("Speichern fehlgeschlagen.",507);return;}
    schliessen();rennleitung=neu;boot=vorher=seq=0;stufe=0;
  }
  antwort("{\"saved\":true}");
}
inline void melden(int phase){
  stufe=phase;
  char buf[192];
  const int len=snprintf(buf,sizeof buf,
    "{\"type\":\"chost.ack\",\"v\":1,\"boot\":%lu,\"seq\":%lu,\"stage\":%d,\"forwardUs\":%d,\"ackMs\":%d,\"confirmedMs\":%d}",
    (unsigned long)boot,(unsigned long)seq,stufe,versand,quittung,bestaetigt);
  if(len>0&&size_t(len)<sizeof buf)
    ::sendto(sock,buf,len,MSG_DONTWAIT,(sockaddr*)&sender,sizeof sender);
}
inline void empfang(const sockaddr_in& von,const char* buf,uint32_t zeit){
  auto obj=parse(buf);auto *r=obj.get();
  if(!cJSON_IsObject(r)||strcmp(text(r,"type"),"chost.light")||zahl(r,"v")!=1)return;
  int b=zahl(r,"boot"),n=zahl(r,"seq");
  if(b<1||b>0x3fffffff||n<1||n>0x3fffffff||uint32_t(b)==vorher)return;
  const char* farbe=text(r,"color");
  using Rennplan::Ereignis;
  const int sektor=feld(r,"sector")?zahl(r,"sector"):0;
  if(sektor<0||sektor>3)return;
  Ereignis e;
  if(!strcmp(farbe,"red"))e=Ereignis::Rot;
  else if(!strcmp(farbe,"yellow"))e=Ereignis::Gelb;
  else if(!strcmp(farbe,"green"))e=Ereignis::Gruen;
  else if(!strcmp(farbe,"off"))e=Ereignis::Aus;
  else if(!strcmp(farbe,"prepare"))e=Ereignis::Vorbereiten;
  else return;
  // Der zusätzliche WLAN-Unicast-Stand kann zwischen zwei roten
  // Startphasen eine neue Nummer vergeben. Der Aufbau läuft dabei weiter.
  const bool fortsetzung=boot==uint32_t(b)&&!sektor&&e==Ereignis::Rot&&
    zahl(r,"phase")==2&&Rennen::startphase;
  if(boot==uint32_t(b)){
    if(uint32_t(n)<seq)return;
    if(uint32_t(n)==seq){
      if(sender.sin_port==von.sin_port&&stufe)melden(stufe);
      return;
    }
  }else{vorher=boot;boot=b;}
  if(fortsetzung){seq=n;sender=von;if(stufe)melden(stufe);return;}
  seq=n;sender=von;ticket=0;versand=quittung=bestaetigt=-1;
  melden(1);
  // Wie im Webdialog darf eine gültige Uhr des Senders nach dem Start helfen.
  double epoch=cJSON_GetNumberValue(feld(r,"time"));
  if(time(nullptr)<1700000000&&epoch>1700000000&&epoch<4102444800.0){
    timeval tv{(time_t)epoch,0};settimeofday(&tv,nullptr);
  }
  if(!listeOK||wartung||wechselAb||neuAb){melden(4);return;}
  const int ziel=Rennen::verteilen(e,sektor);
  if(ziel<0){melden(4);return;}
  ticket=ziel+1;versand=int(micros()-zeit);melden(2);
}
inline void tick(){
  if(!rennleitung)return;
  if(WlanProfil::modus!=WlanProfil::Modus::Online||!WlanProfil::online()){
    if(sock>=0)schliessen();
    return;
  }
  const uint32_t hier=uint32_t(WiFi.localIP());
  if(sock>=0&&adresse!=hier)schliessen();
  if(sock<0){
    if(versuch&&millis()-versuch<2000)return;
    versuch=millis();
    if(!hier||!lokal(IPAddress(rennleitung)))return;
    sock=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(sock<0)return;
    sockaddr_in empfaenger{};
    empfaenger.sin_family=AF_INET;empfaenger.sin_port=htons(port);empfaenger.sin_addr.s_addr=hier;
    if(::bind(sock,(sockaddr*)&empfaenger,sizeof empfaenger)<0){::close(sock);sock=-1;return;}
    adresse=hier;
  }
  if(ticket){
    const auto &z=Rennen::ziele[ticket-1];
    if(!z.vorhanden||z.fehler||z.lauf.probe){
      ticket=0;melden(4);
    }else if(z.quittiert&&(z.lauf.phase!=Startfolge::Bild::Ruhe||Rennen::bereitFuerStart())){
      quittung=int(millis()-Treiber::status[ticket-1].versand);
      ticket=0;melden(3);
    }
  }
  sockaddr_in von{};socklen_t groesse=sizeof von;
  static char buf[1201];
  int len=::recvfrom(sock,buf,sizeof buf,MSG_DONTWAIT,(sockaddr*)&von,&groesse);
  if(len<1||len>=int(sizeof buf)||von.sin_addr.s_addr!=rennleitung||!von.sin_port||memchr(buf,0,len))return;
  buf[len]=0;
  if(lokal(IPAddress(rennleitung)))empfang(von,buf,micros());
}
} // namespace Zuhause::Strecke

