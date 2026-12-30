#pragma once
#include <WiFiUdp.h>
#include <TapoSetupProtocol.h>

// Nur die Einrichtungsstation der neuen Leiste darf beim Netzwechsel
// angesprochen werden. In diesem Netz laufen weder Web- noch Rennanfragen.
namespace Zuhause::TapoNetz {
struct Leiste {
  char modell[24]{},hardware[16]{},verfahren[16]{},mac[24]{},kennung[72]{};
  int version=-1,port=0,werk=-1;
  bool l920() const {return !strncmp(modell,"L920-5",6)&&(!modell[6]||modell[6]=='(');}
};
struct Zugang {
  String name;
  uint8_t bssid[6]{};
  int kanal=0;
};
inline bool passend(const String& name){
  const char* anfang="Tapo_Light Strip_";
  if(!name.startsWith(anfang))return false;
  const char *teil=name.c_str()+strlen(anfang);
  return strlen(teil)==4 && strspn(teil,"0123456789ABCDEFabcdef")==4;
}
inline bool erkennen(const char *daten,Leiste& l){
  auto j=parse(daten);
  auto *r=feld(j.get(),"result");
  if(!r||!feldKopie(l.modell,sizeof l.modell,text(r,"device_model"))||!l.l920())return false;
  auto *schema=feld(r,"mgt_encrypt_schm");
  feldKopie(l.verfahren,sizeof l.verfahren,text(schema,"encrypt_type"));
  l.version=zahl(schema,"lv");
  l.port=zahl(schema,"http_port",80);
  const char* hw=text(r,"hardware_version");
  feldKopie(l.hardware,sizeof l.hardware,*hw?hw:text(r,"hw_ver"));
  feldKopie(l.mac,sizeof l.mac,text(r,"mac"));
  feldKopie(l.kennung,sizeof l.kennung,text(r,"device_id"));
  l.werk=cJSON_IsBool(feld(r,"factory_default"))?int(cJSON_IsTrue(feld(r,"factory_default"))):-1;
  return true;
}
inline bool anfragen(WiFiUDP &udp,IPAddress ziel){
  // Öffentliche TP-Link-Geräteabfrage, wie in python-kasa Discover.
  static const uint8_t anfrage[]={2,0,0,1,0,0,0,0,0,0,0,0,0x46,0x3c,0xb5,0xd3};
  return udp.beginPacket(ziel,20002)&&udp.write(anfrage,sizeof anfrage)==sizeof anfrage&&udp.endPacket();
}
inline bool entdecke(IPAddress ziel,Leiste& fund,IPAddress* adresse=nullptr,const char *geraet=nullptr,const char *mac=nullptr){
  WiFiUDP udp;
  if(!udp.begin(0))return false;
  std::unique_ptr<char[]> buf(new(std::nothrow) char[2049]);
  if(!buf)return false;
  for(unsigned runde=0;runde<3;runde++){
    if(!anfragen(udp,ziel))return false;
    const auto start=millis();
    while(millis()-start<800){
      const int n=udp.parsePacket();
      if(n<=0){delay(8);continue;}
      const auto ip=udp.remoteIP();const int port=udp.remotePort();
      const int m=udp.read(reinterpret_cast<uint8_t*>(buf.get()),2048);
      if((adresse?!lokal(ip):ip!=ziel)||port!=20002||m!=n||n<18||buf[0]!=2||buf[16]!='{')continue;
      buf[n]=0;
      Leiste neu{};
      if(!erkennen(buf.get()+16,neu))continue;
      if(adresse){
        if(!geraet||!mac||strcmp(neu.kennung,geraet)||strcasecmp(neu.mac,mac))continue;
        *adresse=ip;
      }
      fund=neu;return true;
    }
  }
  return false;
}
static Zugang ap{};
static Leiste modell{};
static uint32_t ab=0;
static const char* zustand="idle";
inline bool eindeutig(Zugang& fund){
  const int n=WiFi.scanNetworks(false,false,false,200);
  int treffer=0;
  for(int i=0;i<n;++i){
    String name=WiFi.SSID(i);
    if(!passend(name))continue;
    ++treffer;
    if(WiFi.encryptionType(i)==WIFI_AUTH_OPEN&&WiFi.BSSID(i)){
      fund.name=name;fund.kanal=WiFi.channel(i);memcpy(fund.bssid,WiFi.BSSID(i),6);
    }
  }
  WiFi.scanDelete();
  if(treffer>1)zustand="multiple";
  else if(!treffer)zustand="absent";
  else if(!fund.kanal)zustand="protected";
  return treffer==1&&fund.kanal>0;
}
inline bool frei(){
  return WlanProfil::online()&&WlanProfil::modus==WlanProfil::Modus::Online&&!scan&&!wartung&&
         !neuAb&&!wechselAb&&LSC::schritt==LSC::Schritt::Aus&&!Rennen::beschaeftigt()&&Direkt::phase!=Direkt::Phase::Gesendet&&listeOK;
}
// Zusätzliche Kennung für den Adresswechsel. Der dauerhafte Zugang liegt
// ausschließlich in der Geräteliste. Die Kennung verlässt den C5 nicht.
struct Bindung {char kennung[72],mac[24];};
inline String bindung(int id){return String("tapoNr")+id;}
inline bool bekannt(int id){
  if(id<1||id>=plaetze||liste.g[id].typ!=Tapo)return false;
  Bindung b{};
  return lesen(bindung(id).c_str(),&b,sizeof b)&&b.kennung[0]&&b.mac[0]&&!b.kennung[71]&&!b.mac[23];
}
inline bool loeschen(int id){
  if(!bekannt(id))return true;
  nvs_handle_t nvs;
  if(nvs_open("c5-home",NVS_READWRITE,&nvs)!=ESP_OK)return false;
  auto rc=nvs_erase_key(nvs,bindung(id).c_str());
  bool ok=(rc==ESP_OK||rc==ESP_ERR_NVS_NOT_FOUND)&&nvs_commit(nvs)==ESP_OK;
  nvs_close(nvs);return ok;
}
inline bool binden(int id,const Leiste& l){
  Bindung b{};
  if(!l.l920()||!l.kennung[0]||!l.mac[0])return false;
  strlcpy(b.kennung,l.kennung,sizeof b.kennung);strlcpy(b.mac,l.mac,sizeof b.mac);
  return speichern(bindung(id).c_str(),&b,sizeof b);
}
inline void orten(cJSON* r){
  const int id=zahl(r,"id");
  Geraet d{};
  if(!frei()||ab||id<1||!hole(id,d)||d.typ!=Tapo||d.art!=LichtRGB){
    fehlertext("Eine gespeicherte Tapo-Farbleiste im Heimnetz wählen.",409);return;
  }
  IPAddress ip;Leiste l{};
  bool vorher=bekannt(id);
  if(vorher){
    Bindung b{};
    if(!lesen(bindung(id).c_str(),&b,sizeof b)||!entdecke(WiFi.broadcastIP(),l,&ip,b.kennung,b.mac)){
      fehlertext("Diese Tapo wurde im Heimnetz nicht gefunden. Prüfe, ob sie Strom hat.",502);return;
    }
  }else if(!ip.fromString(d.ip)||!lokal(ip)||!entdecke(ip,l)||!l.l920()){
    fehlertext("An der gespeicherten Adresse antwortet keine L920-5.",502);return;
  }
  if(!lokal(ip)||l.werk==1||strcmp(l.verfahren,"KLAP")||l.version!=2){
    fehlertext("Gerätemodell oder Einrichtung stimmt nicht überein.",409);return;
  }
  const bool neu=ip.toString()!=d.ip;
  ip.toString().toCharArray(d.ip,sizeof d.ip);
  if(neu)for(int n=0;n<plaetze;n++){
    Geraet g{};if(n!=id&&hole(n,g)&&blockiert(g,d)){
      fehlertext("Adresse bereits belegt.",409);return;
    }
  }
  Zustand z;
  if(!bedienen(d,Aktion{},z)){fehlertext("Lokale Anmeldung nicht bestätigt. Profil unverändert.",502);return;}
  if(!vorher&&!binden(id,l)){fehlertext("Gerätekennung nicht gespeichert.",507);return;}
  if(neu){
    auto kopie=std::make_unique<Liste>(liste);kopie->g[id]=d;
    if(!speichern("liste",kopie.get(),sizeof(Liste))){fehlertext("Adresse nicht gespeichert.",507);return;}
    liste=*kopie;
  }
  if(neu||!vorher)++revision;
  zuletzt[id]=z;
  antwort(String("{\"verified\":true,\"changed\":")+(neu?"true":"false")+"}");
}
inline String b64(const char* wert){
  unsigned char tmp[128]{};size_t n=0;
  if(mbedtls_base64_encode(tmp,sizeof tmp,&n,(const unsigned char*)wert,strlen(wert)))return "";
  String s((const char*)tmp,n);clearMem((char*)tmp,sizeof tmp);return s;
}
using Client=esphome::tapo::TapoClient;
using Cipher=esphome::tapo::TapoCipher;
inline JSON ruf(Client& c,const char *op,const char *params){
  std::string anfrage="{\"method\":\"";anfrage+=op;anfrage+="\",\"params\":";anfrage+=params;
  anfrage+=",\"requestTimeMils\":"+std::to_string(int64_t(time(nullptr))*1000)+"}";
  auto res=c.send_message(anfrage);
  clearMem(anfrage.data(),anfrage.size());
  auto j=parse(res.c_str());clearMem(res.data(),res.size());
  return j;
}
static bool auth=false,sichtbar=false,licht=false;
static char netzart[24]{};
static int code=0;
inline bool identisch(const Leiste& a,const Leiste& b){
  return a.l920()&&b.l920()&&a.kennung[0]&&a.mac[0]&&
         !strcmp(a.kennung,b.kennung)&&!strcasecmp(a.mac,b.mac);
}
inline bool werk(const Leiste& l){
  return l.l920()&&l.kennung[0]&&l.mac[0]&&l.werk==1&&l.port==80&&!strcmp(l.verfahren,"KLAP")&&l.version==2;
}
inline bool vorpruefen(Client& c,const WlanProfil::Profil& heim){
  if(!werk(modell)){zustand="unsupported";return false;}
  // Ausschließlich Werkseinrichtung dieser neu erkannten Leiste über die
  // Standard-Sitzung der tapo-Bibliothek. Keine anderen Anmeldungen versuchen.
  auth=c.handshake(std::vector<uint8_t>(tapoEinrichtung,tapoEinrichtung+sizeof tapoEinrichtung));
  if(!auth){zustand="session";return false;}
  auto status=ruf(c,"get_device_info","{}");
  auto* o=feld(status.get(),"result");
  licht=zahl(status.get(),"error_code")==0&&cJSON_IsBool(feld(o,"device_on"));
  if(!licht||(strcmp(text(o,"model"),"L920")&&strcmp(text(o,"model"),"L920-5")&&strcmp(text(o,"model"),"L920-5(EU)"))){zustand="different";return false;}
  const String erwartet=b64(heim.ssid);
  if(!erwartet.length()){zustand="home";return false;}
  for(int pass=0;pass<2;pass++){
   if(pass)delay(300);
   for(int start=0;start<80;){
    char argument[40]{};snprintf(argument,sizeof argument,"{\"start_index\":%d}",start);
    auto j=ruf(c,"get_wireless_scan_info",argument);
    code=zahl(j.get(),"error_code",-1);
    if(code!=0){zustand="networkList";return false;}
    auto* r=feld(j.get(),"result");auto* arr=feld(r,"ap_list");
    int n=cJSON_GetArraySize(arr);
    for(int i=0;i<n;i++){
      auto* apInfo=cJSON_GetArrayItem(arr,i);
      if(erwartet!=text(apInfo,"ssid"))continue;
      const char *art=text(apInfo,"key_type");
      if(!strcmp(art,"wpa2_psk")||!strcmp(art,"wpa_wpa2_psk")||!strcmp(art,"wpa3_sae")||!strcmp(art,"wpa2_wpa3_psk")){
        strlcpy(netzart,art,sizeof netzart);sichtbar=true;return true;
      }
    }
    start+=n;
    if(!n||start>=zahl(r,"sum",0))break;
  }
  }
  zustand="invisible";return false;
}
// Erst die lokale Anmeldung sichern, dann genau eine WLAN-Übergabe.
// Nach einem Neustart kann der C5 die Anmeldung im Heimnetz prüfen.
struct Auftrag {
  uint8_t version=1,rolle=0;
  char mac[24]{},kennung[72]{},name[45]{},authHex[65]{};
};
static constexpr const char* eintrag="tapoOffen";
static Auftrag offen{};
static bool vorgemerkt=false,verbinden=false;
static uint32_t suchenAb=0;
static unsigned runden=0;
static int gespeichert=-1;
static char neuerName[45]{};
static int neueRolle=0;
inline bool vorhanden(){
  return offen.version==1&&offen.rolle<=Sektor3&&offen.mac[0]&&!offen.mac[23]&&
    offen.kennung[0]&&!offen.kennung[71]&&offen.name[0]&&!offen.name[44]&&
    !offen.authHex[64]&&strspn(offen.authHex,"0123456789abcdef")==64;
}
inline void laden(){
  vorgemerkt=lesen(eintrag,&offen,sizeof offen)&&vorhanden();
  if(vorgemerkt){zustand="connecting";suchenAb=millis()+5000;runden=0;}
}
inline bool entfernen(){
  nvs_handle_t nvs;
  if(nvs_open("c5-home",NVS_READWRITE,&nvs)!=ESP_OK)return false;
  const auto rc=nvs_erase_key(nvs,eintrag);
  const bool ok=(rc==ESP_OK||rc==ESP_ERR_NVS_NOT_FOUND)&&nvs_commit(nvs)==ESP_OK;
  nvs_close(nvs);
  if(ok){vorgemerkt=false;clearMem((char*)&offen,sizeof offen);}
  return ok;
}
inline int platz(){
  for(int i=1;i<plaetze;i++)if(!liste.g[i].typ)return i;
  return -1;
}
inline std::string zufall(size_t n){
  auto bytes=Client::random_bytes(n);
  auto hex=Cipher::to_hex_string(bytes);
  clearMem((char*)bytes.data(),bytes.size());
  return hex;
}
inline void uebergabe(Client& c,const WlanProfil::Profil& heim){
  if(vorgemerkt||!sichtbar||!auth||!werk(modell)||!Netztest::verbunden(ap.bssid)||
     !WlanProfil::gueltig(heim)||time(nullptr)<1700000000||!neuerName[0]){
    zustand="home";return;
  }
  std::string user="c5-"+zufall(6)+"@example.invalid";
  std::string pw="Z"+zufall(12)+"9";
  auto digest=[](const std::string& s){
    std::vector<uint8_t> v(s.begin(),s.end());
    auto h=Cipher::sha1(v);clearMem((char*)v.data(),v.size());return h;
  };
  auto wert=Cipher::to_hex_string(Cipher::sha256(Cipher::concat(digest(user),digest(pw))));
  offen=Auftrag{};offen.rolle=neueRolle;
  strlcpy(offen.mac,modell.mac,sizeof offen.mac);strlcpy(offen.kennung,modell.kennung,sizeof offen.kennung);
  strlcpy(offen.name,neuerName,sizeof offen.name);
  strlcpy(offen.authHex,wert.c_str(),sizeof offen.authHex);
  clearMem(wert.data(),wert.size());
  String paket;paket.reserve(640);
  paket="{\"account\":{\"username\":\"";paket+=b64(user.c_str());paket+="\",\"password\":\"";paket+=b64(pw.c_str());
  paket+="\"},\"wireless\":{\"ssid\":\"";paket+=b64(heim.ssid);paket+="\",\"password\":\"";paket+=b64(heim.passwort);
  paket+="\",\"key_type\":\"";paket+=netzart;paket+="\"},\"time\":{\"timestamp\":";paket+=String((uint32_t)time(nullptr));
  paket+=",\"time_diff\":60,\"region\":\"Europe/Berlin\"}}";
  clearMem(user.data(),user.size());clearMem(pw.data(),pw.size());
  if(!vorhanden()||!paket.endsWith("}}")||paket.indexOf("\"\"")>=0||!speichern(eintrag,&offen,sizeof offen)){
    clearMem(paket.begin(),paket.length());zustand="flash";return;
  }
  vorgemerkt=true;
  auto j=ruf(c,"set_qs_info",paket.c_str());
  clearMem(paket.begin(),paket.length());
  if(cJSON_IsObject(j.get())&&zahl(j.get(),"error_code",0)!=0){
    code=zahl(j.get(),"error_code",-1);zustand="rejected";
    entfernen();return;
  }
  zustand="connecting";suchenAb=millis()+3400;runden=0;
}
inline void abschliessen(){
  if(!vorgemerkt||!faellig(suchenAb)||!frei())return;
  suchenAb=0;
  Leiste fund{};IPAddress ip;
  if(!entdecke(WiFi.broadcastIP(),fund,&ip,offen.kennung,offen.mac)||!lokal(ip)){
    if(++runden<8)suchenAb=millis()+2800;
    else zustand="pending";
    return;
  }
  int id=platz();
  for(int i=0;i<plaetze;i++){
    Geraet alt{};
    bool da=hole(i,alt);
    if(da&&alt.typ==Tapo&&!strcmp(alt.geheim,offen.authHex))id=i;
    else if(da&&ip.toString()==alt.ip){clearMem((char*)&alt,sizeof alt);zustand="conflict";return;}
    clearMem((char*)&alt,sizeof alt);
  }
  if(id<1){zustand="full";return;}
  auto neu=std::make_unique<Liste>(liste);
  Geraet& d=neu->g[id];
  d.typ=Tapo;d.art=LichtRGB;d.kanal=0;
  strlcpy(d.name,offen.name,sizeof d.name);strlcpy(d.geheim,offen.authHex,sizeof d.geheim);
  ip.toString().toCharArray(d.ip,sizeof d.ip);neu->rolle[id]=offen.rolle;
  Zustand z;
  if(!bedienen(d,Aktion{},z)){zustand="pending";return;}
  if(!binden(id,fund)||!speichern("liste",neu.get(),sizeof(Liste))){zustand="flash";return;}
  liste=*neu;zuletzt[id]=z;++revision;gespeichert=id;
  zustand=entfernen()?"saved":"flash";
}
inline void pruefen(){
  const auto erwartet=modell;const auto vorher=ap;
  auth=sichtbar=licht=false;netzart[0]=0;code=0;
  modell=Leiste{};ap=Zugang{};
  if(!frei()){zustand="busy";return;}
  if(!eindeutig(ap))return;
  if(verbinden&&(memcmp(ap.bssid,vorher.bssid,6)||ap.name!=vorher.name)){
    zustand="different";return;
  }
  WlanProfil::Profil heim{};
  if(!WlanProfil::lesen(heim)){WlanProfil::verwerfen(heim);zustand="home";return;}
  web.stop();trenneLeuchten();Strecke::schliessen();
  if(mdns){MDNS.end();mdns=false;}
  if(apAn)apStopp();
  WiFi.setAutoReconnect(false);WiFi.persistent(false);
  WiFi.disconnect(false,false);delay(250);
  WiFi.setMinSecurity(WIFI_AUTH_OPEN);
  WiFi.begin(ap.name.c_str(),nullptr,ap.kanal,ap.bssid);
  const auto start=millis();
  while(millis()-start<11500&&(!Netztest::verbunden(ap.bssid)||!WlanProfil::online()))delay(35);
  IPAddress gw=WiFi.gatewayIP();
  zustand="connect";
  if(Netztest::verbunden(ap.bssid)&&Netztest::lokal(gw)){
    zustand="unknown";
    if(entdecke(gw,modell)){
      Transport kanal(gw);Client client;client.set_transport(&kanal);
      if(verbinden&&!identisch(erwartet,modell))zustand="different";
      else if(vorpruefen(client,heim)){
        if(verbinden)uebergabe(client,heim);
        else zustand="found";
      }
    }
  }
  WiFi.disconnect(false,false);delay(200);
  WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
  // Den STA-Netzadapter während des Wechsels erhalten. In Warteschlangen
  // liegende Empfangspuffer gehören weiterhin diesem Adapter.
  WiFi.setAutoReconnect(true);
  WlanProfil::modus=WlanProfil::Modus::Start;
  WlanProfil::seit=millis();
  WiFi.begin(heim.ssid,heim.passwort);
  WlanProfil::verwerfen(heim);
  web.begin();
}
inline void tick(){
  if(faellig(ab)){ab=0;pruefen();verbinden=false;return;}
  abschliessen();
}
inline void api(const String& op,cJSON* r){
  if(ueberAP()||!WlanProfil::online()||web.client().localIP()!=WiFi.localIP()||(op!="tapoState"&&zahl(r,"rev")!=int(revision))){
    fehlertext("Im Heimnetz öffnen und Geräteliste aktualisieren.",409);return;
  }
  if(op=="tapoLocate"){orten(r);return;}
  if(op=="tapoResume"){
    if(!vorgemerkt){fehlertext("Keine offene Einrichtung. Für eine neue Leiste zuerst die Suche starten.",409);return;}
    runden=0;suchenAb=millis()+500;zustand="connecting";antwort("{\"state\":\"connecting\"}",202);return;
  }
  if(op=="tapoFind"||op=="tapoJoin"){
    if(vorgemerkt){fehlertext("Bitte die gespeicherte Einrichtung fortsetzen.",409);return;}
    if(platz()<1){fehlertext("Kein Geräteplatz frei.",409);return;}
    if(!frei()||ab){fehlertext("Gerade läuft eine andere Aktion.",409);return;}
    double jetzt=cJSON_GetNumberValue(feld(r,"time"));
    if(jetzt>1700000000&&jetzt<4102444800.0){timeval tv{(time_t)jetzt,0};settimeofday(&tv,nullptr);}
    verbinden=op=="tapoJoin";
    if(verbinden){
      neueRolle=zahl(r,"role");
      if(strcmp(zustand,"found")||!werk(modell)||!auth||!sichtbar||!cJSON_IsTrue(feld(r,"confirmed"))||
         !feldKopie(neuerName,sizeof neuerName,text(r,"name"))||!neuerName[0]||
         neueRolle<Reserve||neueRolle>Sektor3||time(nullptr)<1700000000){
        verbinden=false;fehlertext("Leiste erneut suchen und Übernahme bestätigen.",409);return;
      }
    }
    gespeichert=-1;ab=millis()+600;zustand="searching";
    antwort("{\"state\":\"searching\"}",202);return;
  }
  JSON j(cJSON_CreateObject(),cJSON_Delete);
  cJSON_AddStringToObject(j.get(),"state",zustand);
  cJSON_AddBoolToObject(j.get(),"pending",vorgemerkt);
  if(gespeichert>=1)cJSON_AddNumberToObject(j.get(),"id",gespeichert);
  cJSON_AddBoolToObject(j.get(),"auth",auth);
  cJSON_AddBoolToObject(j.get(),"light",licht);
  cJSON_AddBoolToObject(j.get(),"visible",sichtbar);
  cJSON_AddNumberToObject(j.get(),"code",code);
  if(sichtbar)cJSON_AddStringToObject(j.get(),"keytype",netzart);
  if(modell.l920()){
    cJSON_AddStringToObject(j.get(),"model",modell.modell);
    cJSON_AddStringToObject(j.get(),"hw",modell.hardware);
    cJSON_AddStringToObject(j.get(),"protocol",modell.verfahren);
    cJSON_AddNumberToObject(j.get(),"lv",modell.version);
    cJSON_AddNumberToObject(j.get(),"factory",modell.werk);
    cJSON_AddNumberToObject(j.get(),"port",modell.port);
    cJSON_AddBoolToObject(j.get(),"identifiable",modell.kennung[0]&&modell.mac[0]);
  }
  antwort(json(j.get()));
}
} // namespace Zuhause::TapoNetz
