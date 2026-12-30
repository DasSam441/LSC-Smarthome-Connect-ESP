// LSC 3200654.1. Lokaler Versuch für ESP32-C5, keine WLAN-Daten im Flash.
// Gerätefilter, WLAN-Test und erste BLE-Anfrage portiert aus
// 11z4t/tuya-cloudless, 55a29f18472010ee171947407d07e97b5e429f5f
// pairing_server.py (_is_tuya_ap), pairing_ui/app.js (HEAD, BLE_SERVICE).
// MIT, Copyright (c) 2026 4recon. Siehe LICENSE-Tuya-Cloudless.txt.
// Kein Kontozugriff, kein Aktivierungsserver, keine Übermittlung von Schlüsseln.
#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEClient.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <atomic>
#include <esp_random.h>
#if !defined(CONFIG_NIMBLE_ENABLED)
#error "Diese Diagnose erfordert den NimBLE-Stack des ESP32-C5."
#endif
SET_LOOP_TASK_STACK_SIZE(16384);
namespace Test {
static const char* const apPrefixes[] = {
  "smartlife-", "tuya-", "sl-", "az-", "smartlife_", "sl_", "az_", "tuya_"
};
static const char model[]="zptxb3enehf8a1uz";
static uint8_t prior[6];
static bool armed, started, tried;
static uint8_t target[6]; static uint32_t seenAt;
static bool directOnly=true;
static bool recent=false;
static BLEAddress blePeer;
static uint8_t bleType;
static bool checkServices=false, checked=false, peerSeen=false, multiPeer=false;
// Standard-Verbindungsanfrage aus pairing_ui/app.js, keine Aktivierung.
static bool requestHello=false, confirmWrite=false, sdkTransport=false;
static bool useMTU=false;
static std::atomic<bool> sdkComplete{false};
// Nur die äußere Länge der Empfangsteile prüfen. Daten werden nicht gespeichert.
static unsigned nextPart=0, pendingBytes=0;
static void checkTransport(const uint8_t* data, size_t size) {
  if(!data || size<2 || data[0]>=128 || sdkComplete)return;
  unsigned index=data[0], pos=1;
  if(index==0){
    unsigned length=0,shift=0;
    for(;;){
      if(pos>=size || shift>14)return;
      uint8_t item=data[pos++];
      length|=unsigned(item&127)<<shift;
      if(!(item&128))break;
      shift+=7;
    }
    if(!length || length>4096 || pos>=size)return;
    ++pos;
    pendingBytes=length;
    nextPart=0;
  }
  if(index!=nextPart || pos>=size || size-pos>pendingBytes)return;
  ++nextPart;
  pendingBytes-=size-pos;
  if(!pendingBytes)sdkComplete=true;
}
// Sonderfall einer einzelnen 26-Byte-Nachricht bei 20 Byte je Schreibvorgang.
// Getestet gegen trsmitr_send_pkg_encode aus der Apache-2.0-Referenz des Tuya BLE SDK.
static size_t transportPart(const uint8_t (&frame)[26],uint8_t seq,bool sdk,uint8_t (&out)[20]){
  if(seq>1)return 0;
  out[0]=seq;
  if(sdk){
    if(seq==0){
      out[1]=sizeof(frame);
      out[2]=uint8_t(frame[2]<<4);
      memcpy(out+3,frame,17);
      return 20;
    }
    memcpy(out+1,frame+17,9);
    return 10;
  }
  out[1]=2;
  size_t len=seq?8:18;
  memcpy(out+2,frame+18*seq,len);
  return len+2;
}

static ble_gap_event_listener eventMonitor{};
static bool listenerReady=false;
static std::atomic<uint16_t> activeLink{0xffff},notifyHandle{0xffff};
static std::atomic<unsigned> linkEvents{0},targetEvents{0};
static std::atomic<bool> linkDropped{false};
static std::atomic<unsigned> nameHint{0};

// Der zweite Zähler liegt vor der Zuordnung zur Arduino-Characteristic.
// Keine Nachrichteninhalte oder Adressen in der seriellen Ausgabe.
static int monitor(ble_gap_event *ev,void*) {
  const uint16_t link=activeLink.load();
  if(link==0xffff)return 0;
  if(ev->type==BLE_GAP_EVENT_DISCONNECT && ev->disconnect.conn.conn_handle==link)linkDropped=true;
  if(ev->type==BLE_GAP_EVENT_NOTIFY_RX && ev->notify_rx.conn_handle==link){
    ++linkEvents;
    if(ev->notify_rx.attr_handle==notifyHandle.load())++targetEvents;
  }
  return 0;
}
static int notificationState(BLERemoteDescriptor* d) {
  if(!d)return -1;
  String value=d->readValue();
  if(value.length()!=2)return -1;
  return ((uint8_t(value[0])&1)!=0) ? 1:0;
}

static std::atomic<bool> received{false},valid{false};
static uint16_t crcModbus(const uint8_t* buf, size_t len){
  uint16_t r=0xffff;
  for(size_t i=0;i<len;i++){
    r^=buf[i];
    for(int j=0;j<8;j++) r=(r&1)?(r>>1)^0xa001:r>>1;
  }
  return r;
}
static uint8_t incoming[8*18]={},parts=0,totalParts=0,finalLen=0;
static void handleReply(BLERemoteCharacteristic*,uint8_t *data,size_t size,bool){
  received=true;
  if(sdkTransport){checkTransport(data,size);return;}
  if(!data || size<3 || size>20 || data[1]<1 || data[1]>8 || data[0]>=data[1])return;
  uint8_t seq=data[0],count=data[1];
  if((totalParts && totalParts!=count) || (seq+1<count && size!=20))return;
  totalParts=count;
  if(seq+1==count)finalLen=size-2;
  memcpy(incoming+seq*18,data+2,size-2);
  parts|=1u<<seq;
  if(parts!=(1u<<count)-1 || !finalLen)return;
  size_t len=(count-1)*18+finalLen;
  if(len<26 || incoming[0]!=0x55 || incoming[1]!=0xaa || incoming[2]!=4)return;
  if((size_t(incoming[6])*256+incoming[7])+10!=len)return;
  if(crcModbus(incoming,len-2)==(incoming[len-2]|(uint16_t(incoming[len-1])<<8)))valid=true;
}
static void hello(BLEClient* c,BLERemoteCharacteristic *w,BLERemoteCharacteristic *n){
  if(!w || !n || !n->canNotify()){Serial.println("TEST KANAL FEHLT");return;}
  Serial.printf("TEST MIT_QUITTUNG=%d OHNE_QUITTUNG=%d\n",int(w->canWrite()),int(w->canWriteNoResponse()));
  if((confirmWrite&&!w->canWrite())||(!confirmWrite&&!w->canWriteNoResponse())){
    Serial.println("TEST SCHREIBART FEHLT");return;
  }
  sdkComplete=false;nextPart=0;pendingBytes=0;
  received=false;valid=false;parts=totalParts=finalLen=0;
  linkEvents=0;targetEvents=0;linkDropped=false;
  notifyHandle=n->getHandle();
  activeLink=c->getConnId();
  // subscribe prüft den Abschluss der Standard-GATT-Anmeldung.
  // Im Arduino-Core kann auch bei fehlendem CCCD true zurückkommen.
  auto d=n->getDescriptor(BLEUUID(uint16_t(0x2902)));
  int before=notificationState(d);
  bool ok=d && n->subscribe(true,handleReply,true);
  int after=notificationState(d);
  auto map=n->getRemoteService()->getCharacteristicsByHandle();
  bool routing=map && map->count(n->getHandle()) && map->at(n->getHandle())==n;
  Serial.printf("TEST CCCD=%d VORHER=%d ABO=%d AKTIV=%d ROUTE=%d MONITOR=%d MTU=%u\n",
    int(d!=nullptr),before,int(ok),after,int(routing),int(listenerReady),unsigned(c->getMTU()));
  if(!d || !ok || after==0 || !routing || c->getMTU()<23 || !c->isConnected()){
    Serial.println("TEST KANAL FEHLER");return;
  }
  delay(200);
  uint8_t frame[26]={0x55,0xaa,4,0,0,0,0,16};
  esp_fill_random(frame+8,16);
  uint16_t crc=crcModbus(frame,24); frame[24]=crc&255;frame[25]=crc>>8;
  bool sent=true; unsigned ack=0;
  if(useMTU && sdkTransport){
    // Eine vollständige Übertragung ohne Aufteilung bei ausgehandelter MTU.
    uint8_t one[3+sizeof(frame)]={0,sizeof(frame),uint8_t(frame[2]<<4)};
    if(c->getMTU()<sizeof(one)+3){ Serial.println("TEST MTU KLEIN");return; }
    memcpy(one+3,frame,sizeof(frame));
    sent=w->writeValue(one,sizeof(one),confirmWrite);
    ack=sent && confirmWrite ? 1:0;
  } else for(int seq=0;seq<2;++seq){
    uint8_t chunk[20]={};
    const size_t size=transportPart(frame,seq,sdkTransport,chunk);
    if(!size || !w->writeValue(chunk,size,confirmWrite)){sent=false;break;}
    if(confirmWrite) ++ack;
    delay(30);
  }
  Serial.printf("TEST ANFRAGE=%d QUITTUNGEN=%u\n",int(sent),ack);
  uint32_t t=millis();
  while(sent && !valid && !sdkComplete && !linkDropped && c->isConnected() && millis()-t<15000)delay(20);
  unsigned elapsed=millis()-t;
  bool connected=c->isConnected() && !linkDropped;
  int stillOn=connected?notificationState(d):-1;
  Serial.printf("TEST ZEIT_MS=%u LINK=%u AKTIV=%d EREIGNISSE=%u ZIEL=%u\n",
    elapsed,unsigned(connected && c->isConnected() && !linkDropped),stillOn,linkEvents.load(),targetEvents.load());
  if(sdkTransport)Serial.printf("TEST SDK_EMPFAENGER=%d\n",int(sdkComplete.load()));
  Serial.printf("TEST ANTWORT=%d FORMAT=%d\n",int(received.load()),int(valid.load()));
}
static void checkProfile(){
  checked=true;
  static BLEClient* c=BLEDevice::createClient();
  if(!c || !c->connect(blePeer,bleType,4500)){Serial.println("TEST BLELINK=0");return;}
  auto service=c->getService(BLEUUID((uint16_t)0xfd50));
  if(!service) service=c->getService(BLEUUID("0000fd50-0000-1000-8000-00805f9b34fb"));
  auto w=service?service->getCharacteristic(BLEUUID("00000001-0000-1001-8001-00805f9b07d0")):nullptr;
  auto n=service?service->getCharacteristic(BLEUUID("00000002-0000-1001-8001-00805f9b07d0")):nullptr;
  Serial.printf("TEST BLELINK=1 DIENST=%d SCHREIBKANAL=%d MELDEKANAL=%d\n",int(service!=nullptr),
    int(w && (w->canWrite()||w->canWriteNoResponse())),int(n && n->canNotify()));
  if(requestHello)hello(c,w,n);
  activeLink=0xffff;
  if(c->isConnected())c->disconnect();
}
static uint8_t lastAP[6];
static unsigned sameAP=0;
static uint32_t startedAt, cycle;
static BLEScan *receiver;
static std::atomic<bool> bleService{false}, relatedBle{false}, productSeen{false}, matterSeen{false};

static bool cloudlessAP(String ssid){
  ssid.trim();
  ssid.toLowerCase();
  for(auto p:apPrefixes) if(ssid.startsWith(p)) return true;
  return false;
}
static bool lscExtra(String ssid){
  ssid.trim(); ssid.toLowerCase();
  return ssid.startsWith("lsc-") || ssid.startsWith("lsc_");
}
static unsigned match(const uint8_t* addr){
  if(!addr || memcmp(prior+1,addr+1,5)) return 0;
  if(prior[0]==addr[0]) return 2;
  return (prior[0]^addr[0])==2 ? 1:0;
}
static bool decode(const String& addr,uint8_t* out){
  if(addr.length()!=12) return false;
  for(unsigned i=0;i<12;i++) if(!isxdigit(addr[i])) return false;
  for(unsigned i=0;i<6;i++) out[i]=strtoul(addr.substring(2*i,2*i+2).c_str(),nullptr,16);
  uint8_t any=0;
  for(unsigned i=0;i<6;i++) any|=out[i];
  return any && !(out[0]&1);
}
class Ads : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    auto p=d.getPayload();
    size_t n=d.getPayloadLength();
    if(!p||!n) return;
    bool tuya=false, matter=false, prod=false; unsigned hint=0;
    for(size_t i=0;i<n;){
      const size_t len=p[i++];
      if(!len || len>n-i) break;
      const uint8_t type=p[i];
      if(type==8 || type==9){
        if(len>=7 && !memcmp(p+i+1,"TUYA__",6))hint=4;
        else if(len==3 && !memcmp(p+i+1,"TY",2))hint=3;
      }
      if(type==2 || type==3 || type==0x16){
        const size_t end=type==0x16?min(len,size_t(3)):len;
        for(size_t j=1;j+1<end;j+=2){
          uint16_t uuid=p[i+j]|(uint16_t(p[i+j+1])<<8);
          tuya|=uuid==0xfd50;
          matter|=uuid==0xfff6;
        }
      } else if(type==6 || type==7 || type==0x21) {
        const uint8_t fd50[16]={0xfb,0x34,0x9b,0x5f,0x80,0,0,0x80,0,0x10,0,0,0x50,0xfd,0,0};
        for(size_t j=1;j+15<len;j+=16){
          tuya|=!memcmp(p+i+j,fd50,16);
          if(type==0x21) break;
        }
      }
      i+=len;
    }
    for(size_t i=0;i+sizeof(model)-1<=n;++i)
      if(!memcmp(p+i,model,sizeof(model)-1)) {prod=true; break;}
    if(prod) productSeen=true;
    if(tuya || matter) {
      auto a=d.getAddress();
      const uint8_t* raw=a.getNative();
      uint8_t rev[6];
      for(unsigned j=0;j<6;++j) rev[j]=raw[5-j];
      bool same=prod || match(raw) || match(rev);
      if(tuya && prod) {
        if(hint) nameHint=hint;
        if(peerSeen && !(blePeer==a)) multiPeer=true;
        blePeer=a; bleType=d.getAddressType(); peerSeen=true;
        String id=a.toString();
        id.replace(":","");
        if(decode(id,target)){recent=true;seenAt=millis();}
      }
      if(tuya) bleService=true;
      if(tuya && same) relatedBle=true;
      if(matter && same) matterSeen=true;
    }
  }
};
static void stop(){
  armed=false;
  if(started) {
    WiFi.disconnect(false,false);
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
    started=false;
  }
  sameAP=0;memset(lastAP,0,sizeof(lastAP));recent=false; memset(target,0,sizeof(target)); memset(prior,0,sizeof(prior));
  blePeer=BLEAddress(); peerSeen=false; Serial.println("TEST STOPP");
}
static void begin(const String& mac) {
  if(armed || !decode(mac,prior)){Serial.println("TEST FEHLER");return;}
  if(!receiver){
    BLEDevice::init("");
    listenerReady=ble_gap_event_listener_register(&eventMonitor,monitor,nullptr)==0;
    receiver=BLEDevice::getScan();
    static Ads ads;
    if(!receiver){Serial.println("TEST BLEFEHLER");return;}
    receiver->setAdvertisedDeviceCallbacks(&ads,true,false);
    receiver->setActiveScan(true);
    receiver->setInterval(110);
    receiver->setWindow(95);
  }
  nameHint=0;
  if(checkServices){
    startedAt=millis();cycle=0;tried=true;checked=false;armed=true;
    Serial.println("TEST START");return;
  }
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if(!WiFi.mode(WIFI_STA)){Serial.println("TEST WLANFEHLER");return;}
  started=true;
  if(!WiFi.setBandMode(WIFI_BAND_MODE_2G_ONLY)){Serial.println("TEST BANDFEHLER");stop();return;}
  WiFi.setMinSecurity(WIFI_AUTH_OPEN);
  startedAt=millis(); cycle=0; tried=checkServices; checked=false; armed=true;
  Serial.println("TEST START");
}
static void connectAP(String name,uint8_t *bssid,int channel){
  // Nur offener Einrichtungszugang der ausgewählten Hardware, niemals das Heimnetz.
  tried=true;
  Serial.println("TEST VERBINDUNG");
  WiFi.begin(name.c_str(),nullptr,channel,bssid);
  const uint32_t t=millis();
  while(WiFi.status()!=WL_CONNECTED && millis()-t < 8500) delay(50);
  const bool connected=WiFi.status()==WL_CONNECTED && WiFi.BSSID() && !memcmp(bssid,WiFi.BSSID(),6);
  IPAddress expected(192,168,4,1);
  IPAddress gw=WiFi.gatewayIP();
  IPAddress me=WiFi.localIP();
  IPAddress mask=WiFi.subnetMask();
  bool known=connected && gw==expected;
  bool local=connected && gw!=me && gw!=WiFi.broadcastIP() && gw!=WiFi.networkID() &&
    (gw[0]==10 || (gw[0]==172 && gw[1]>=16 && gw[1]<=31) || (gw[0]==192 && gw[1]==168));
  for(unsigned i=0;i<4;i++) if((gw[i]&mask[i])!=(me[i]&mask[i])) local=false;
  Serial.printf("TEST LINK=%u LOKAL=%u STANDARD=%u\n",unsigned(connected),unsigned(local),unsigned(known));
  bool answered=false;
  if(local){
    for(int i=0;i<3 && !answered;i++){
      WiFiClient client;
      if(client.connect(gw,80,1500)){
        client.printf("HEAD / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",gw.toString().c_str());
        client.setTimeout(1500);
        char pre[5];
        answered=client.readBytes(pre,5)==5 && !memcmp(pre,"HTTP/",5);
      }
      client.stop();
      if(!answered) delay(1000);
    }
  }
  Serial.printf("TEST WLAN=%d GATEWAY=%d HTTP=%d\n",int(connected),int(known),int(answered));
  WiFi.disconnect(false,false);
}
static void run(){
  if(!armed) return;
  if(millis()-startedAt > 300000){ stop();return; }
  if(!checkServices){
  String ssid;
  int channel=0;
  uint8_t chosen[6]={};
  unsigned bleMatch=0, near=0, ready=0, numOpen=0, count=0, matched=0, exact=0, extra=0, other=0, open=0;
  int n=WiFi.scanNetworks(false,false,true,145);
  for(int i=0;i<n && i<256;++i){
    String name=WiFi.SSID(i);
    auto ap=WiFi.BSSID(i);
    unsigned id=match(ap);
    bool prefix=cloudlessAP(name), lsc=lscExtra(name);
    if(prefix) ++count;
    if(lsc) ++extra;
    if(prefix || lsc){
      if(WiFi.encryptionType(i)==WIFI_AUTH_OPEN) ++numOpen;
      if(recent && millis()-seenAt<12000 && ap){
        ++ready;
        if(!memcmp(target,ap,6)){id=2; ++bleMatch;}
        else if((target[0]^ap[0])==2 && !memcmp(target+1,ap+1,5)){id=1; ++bleMatch;}
        else if((target[0]&0xfd)==(ap[0]&0xfd) && !memcmp(target+1,ap+1,4) && abs(int(target[5])-int(ap[5]))<=3){id=1; ++near;}
      }
    }
    if(!id && (prefix || lsc) && ap && recent && millis()-seenAt<10000 && WiFi.encryptionType(i)==WIFI_AUTH_OPEN){
      if(!memcmp(lastAP,ap,6)){ ++sameAP; }
      else { memcpy(lastAP,ap,6);sameAP=1; }
      if(sameAP>=2) {
        ssid=name;
        memcpy(chosen,ap,6);
        channel=WiFi.channel(i);
      }
    }
    if(!id) continue;
    if(!prefix&&!lsc){++other;continue;}
    ++matched;
    if(id==2) ++exact;
    if(WiFi.encryptionType(i)==WIFI_AUTH_OPEN) {
      ++open;
      ssid=name;
      memcpy(chosen,ap,6); channel=WiFi.channel(i);
    }
  }
  WiFi.scanDelete();
  Serial.printf("TEST RUNDE=%lu FUNK=%d AP=%u LSC=%u MATCH=%u EXAKT=%u ANDERE=%u OFFEN=%u\n",
    (unsigned long)++cycle,n<0?-1:n>0?1:0,count,extra,matched,exact,other,open);
  if(count || extra) Serial.printf("TEST JETZT=%u BLEAP=%u NAH=%u FREI=%u\n",ready,bleMatch,near,numOpen);
  if(count+extra!=1 || numOpen!=1 || ready!=1) sameAP=0;
  if(!directOnly && !tried && sameAP>=2 && matched==0 && !other && !ssid.isEmpty()) {
    Serial.println("TEST EINZELKANDIDAT");
    connectAP(ssid,chosen,channel);
  }
  if(!tried && matched==1 && open==1 && (exact==1 || (!other && (count+extra==1)))) connectAP(ssid,chosen,channel);
  }
  bleService=false; relatedBle=false; productSeen=false; matterSeen=false;
  peerSeen=false; multiPeer=false; receiver->clearResults();
  bool ok=receiver->start(3,false)!=nullptr;
  Serial.printf("TEST SCAN=%u FD50=%u ZUGEORDNET=%u MODELL=%u MATTER=%u\n",unsigned(ok),unsigned(bleService.load()),
    unsigned(relatedBle.load()),unsigned(productSeen.load()),unsigned(matterSeen.load()));
  if(checkServices && !checked && peerSeen && !multiPeer && ok){
    Serial.printf("TEST NAMENSHINWEIS=%u\n",nameHint.load());
    checkProfile();
    stop();
  }
}
static void self(){
  bool ok=cloudlessAP(" SMARTLIFE-1234") && cloudlessAP("AZ_1234") && !cloudlessAP("wifi_example")
      && lscExtra("LSC-1234") && !cloudlessAP("xxTUYA-a") && !lscExtra("my_lsc-test");
  Serial.println(ok?"TEST FILTER OK":"TEST FILTER FEHLER");
}
}
void setup(){ Serial.begin(115200);Serial.setTimeout(500); }
void loop(){
  if(Serial.available()){
    String line=Serial.readStringUntil('\n');
    line.trim();
    if(!Test::armed) Test::useMTU=false;
    if(Test::armed && line!="STATUS" && line!="STOPP"){Serial.println("TEST LAEUFT");return;}
    if(line=="STATUS") Serial.println(Test::armed?"C5-CLOUDLESS AKTIV":"C5-CLOUDLESS BEREIT");
    else if(line=="CHECK") Test::self();
    else if(line.startsWith("MTU ")) { Test::useMTU=true; Test::sdkTransport=true; Test::confirmWrite=true; Test::requestHello=true; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(4)); }
    else if(line.startsWith("DIREKT ")) { Test::sdkTransport=true; Test::confirmWrite=false; Test::requestHello=true; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(7)); }
    else if(line.startsWith("TRANSPORT ")) { Test::sdkTransport=true; Test::confirmWrite=true; Test::requestHello=true; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(10)); }
    else if(line.startsWith("QUITTUNG ")) { Test::sdkTransport=false; Test::confirmWrite=true; Test::requestHello=true; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(9)); }
    else if(line.startsWith("HELLO ")) { Test::sdkTransport=false; Test::confirmWrite=false; Test::requestHello=true; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(6)); }
    else if(line.startsWith("PROFIL ")) { Test::requestHello=false; Test::checkServices=true; Test::directOnly=true; Test::begin(line.substring(7)); }
    else if(line.startsWith("START ")) { Test::checkServices=false; Test::directOnly=true; Test::begin(line.substring(6)); }
    else if(line.startsWith("FENSTER ")) { Test::checkServices=false; Test::directOnly=false; Test::begin(line.substring(8)); }
    else if(line=="STOPP") Test::stop();
    line.clear();
  }
  Test::run();
  delay(10);
}
