#pragma once
#include <WiFiUdp.h>
#include "TuyaFreigabe.h"

// Lokale Geräteankündigungen entsprechend TinyTuya 1.22.0 (MIT).
// Nur während eines QR-Imports oder der lokalen Suche einer gespeicherten
// Leuchte. Ein Statusabruf mit dem Geräteschlüssel prüft den Treffer.
namespace Zuhause::LSC {
struct Lampe {
  char id[65]{};
  char name[45]{};
  char ip[16]{};
  uint8_t art=LichtRGB,version=Tuya35,kanal=20;
  bool erkannt=false,mehrdeutig=false;
};
static std::vector<Lampe> lampen;
static WiFiUDP appPort,geraetePort;
static uint32_t letzteSuche=0;
static bool appOffen=false,geraeteOffen=false;
static uint8_t runde=0;
// Alte Profile haben noch keine Gerätekennung. Einmalig über die zuletzt
// bestätigte Adresse lernen, dann nur noch über die Kennung zuordnen.
static String lernAdresse;
struct Zuordnung {char ip[16],id[65];};
inline String nvsName(int slot){return String("lichtId")+slot;}
inline bool idSichern(int slot,const char *ip,const char *id){
  Zuordnung z{};
  strlcpy(z.ip,ip,sizeof z.ip);strlcpy(z.id,id,sizeof z.id);
  return speichern(nvsName(slot).c_str(),&z,sizeof z);
}
inline bool passend(const char *id){
  return id && strlen(id)>0 && strlen(id)<=64 && strspn(id,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==strlen(id);
}
inline bool idLesen(int slot,const char *ip,char (&id)[65]){
  Zuordnung z{};
  if(!lesen(nvsName(slot).c_str(),&z,sizeof z)||z.ip[15]||z.id[64]||
     strcmp(z.ip,ip)||!passend(z.id))return false;
  strlcpy(id,z.id,sizeof id);return true;
}
inline void sendeSuche(){
  if(!WlanProfil::online() || lampen.empty())return;
  if(!appOffen)appOffen=appPort.begin(7000);
  if(!geraeteOffen)geraeteOffen=geraetePort.begin(6667);
  if(!appOffen&&!geraeteOffen)return;
  letzteSuche=millis();
  uint8_t paket[160]={0,0,0x66,0x99};
  auto ip=WiFi.localIP();
  String msg=String("{\"from\":\"app\",\"ip\":\"")+ip.toString()+"\"}";
  size_t len=msg.length();if(len+50>sizeof(paket))return;
  paket[13]=0x25;paket[17]=len+28;
  esp_fill_random(paket+18,12);
  uint8_t k[16];
  if(!Freigabe::md5("yGAdlopoPVldABfn",k))return;
  mbedtls_gcm_context g;mbedtls_gcm_init(&g);
  int rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,k,128);
  if(!rc)rc=mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,len,paket+18,12,paket+4,14,
                                     (const uint8_t*)msg.c_str(),paket+30,16,paket+30+len);
  mbedtls_gcm_free(&g);if(rc)return;
  paket[len+48]=0x99;paket[len+49]=0x66;
  // Tuya 3.5 antwortet auf Port 7000. Einige Router leiten nur den
  // begrenzten Broadcast weiter. Bei Wiederholung beide Varianten nutzen.
  auto& udp=appOffen?appPort:geraetePort;
  const auto ziel=(runde++%3==1||apAn)?WiFi.broadcastIP():IPAddress(255,255,255,255);
  if(udp.beginPacket(ziel,7000)){
    udp.write(paket,len+50);udp.endPacket();
  }
}
inline void zuordnen(const char *msg,const IPAddress& sender){
  auto j=parse(msg);if(!j)return;
  auto *r=j.get();auto *id=text(r,"gwId");
  auto *ver=text(r,"version");
  if(!passend(id)||sender.toString()!=text(r,"ip")||zahl(r,"active",2)!=2)return;
  if(strcmp(ver,"3.5") && strcmp(ver,"3.4"))return;
  for(auto &d:lampen){
    if(!d.id[0]&&lernAdresse.length()&&sender.toString()==lernAdresse)strlcpy(d.id,id,sizeof d.id);
    if(strcmp(d.id,id))continue;
    if(d.erkannt && sender.toString()!=d.ip){d.mehrdeutig=true;d.ip[0]=0;return;}
    if(!d.mehrdeutig){
      sender.toString().toCharArray(d.ip,sizeof(d.ip));
      d.version=!strcmp(ver,"3.4")?Tuya34:Tuya35;d.erkannt=true;
    }
  }
}
inline void empfangePort(WiFiUDP &udp){
  for(int n=0;n<6;n++){
    int len=udp.parsePacket();if(len<=0)break;
    auto sender=udp.remoteIP();
    if(len<32 || len>1700 || !lokal(sender)){udp.clear();continue;}
    Freigabe::Bytes p(len),buf(len+1);
    if(udp.read(p.data(),len)!=len)continue;
    auto *b=p.data();auto *out=buf.data();size_t size=0;
    uint8_t k[16];
    if(!Freigabe::md5("yGAdlopoPVldABfn",k))continue;
    if(b[0]==0&&b[1]==0&&b[2]==0x66&&b[3]==0x99&&len>50&&b[len-2]==0x99&&b[len-1]==0x66){
      size=len-50;
      mbedtls_gcm_context g;mbedtls_gcm_init(&g);
      int rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,k,128);
      if(!rc)rc=mbedtls_gcm_auth_decrypt(&g,size,b+18,12,b+4,14,b+len-20,16,b+30,out);
      mbedtls_gcm_free(&g);if(rc)continue;
    }else if(b[0]==0&&b[1]==0&&b[2]==0x55&&b[3]==0xaa&&b[len-2]==0xaa&&b[len-1]==0x55){
      size=len-28;
      if(b[20]=='{')memcpy(out,b+20,size);
      else {
        if(size%16)continue;
        mbedtls_aes_context a;mbedtls_aes_init(&a);int rc=mbedtls_aes_setkey_dec(&a,k,128);
        for(size_t off=0;!rc && off<size;off+=16)rc=mbedtls_aes_crypt_ecb(&a,MBEDTLS_AES_DECRYPT,b+20+off,out+off);
        mbedtls_aes_free(&a);if(rc)continue;
        if(out[size-1]>0 && out[size-1]<=16)size-=out[size-1];
      }
    }else continue;
    out[size]=0;
    if(out[0]=='{')zuordnen((char*)out,sender);
    else if(size>4 && out[4]=='{')zuordnen((char*)out+4,sender);
  }
}
inline void empfangen(){
  if(appOffen)empfangePort(appPort);
  if(geraeteOffen)empfangePort(geraetePort);
}
inline void funkEnde(){
  if(appOffen)appPort.stop();
  if(geraeteOffen)geraetePort.stop();
  lernAdresse="";appOffen=geraeteOffen=false;letzteSuche=0;runde=0;
}
} // namespace Zuhause::LSC
