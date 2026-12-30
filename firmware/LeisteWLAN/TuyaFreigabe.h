#pragma once
#include <Arduino.h>
#include <cJSON.h>
#include <memory>
#include <vector>
#include <mbedtls/md.h>
#include <mbedtls/base64.h>
#include <mbedtls/gcm.h>
#include <esp_random.h>
#include "TuyaKennung.h"

// Kompatibilität zum offiziellen Tuya Device Sharing SDK 0.2.15, MIT.
// Keine Speicherung von App-Anmeldung, Freigabe-QR oder Cloud-Sitzung.
namespace Freigabe {
using Bytes=std::vector<uint8_t>;
inline void weg(String& s) {
  if(s.length()) {volatile char *p=s.begin(); for(size_t n=s.length();n;n--)*p++=0;}
  s.clear();
}
inline void weg(Bytes& a){
  volatile uint8_t *p=a.data();for(size_t n=a.size();n;n--)*p++=0;a.clear();
}
struct Konto {
  String host,token,refresh,terminal;
  void leeren(){weg(host);weg(token);weg(refresh);weg(terminal);}
};
struct Anfrage {
  String rid,zeit,signatur,key;
  ~Anfrage(){weg(key);weg(signatur);}
};
inline String hex(const uint8_t *p,size_t n){
  const char alphabet[]="0123456789abcdef";
  String out;if(!out.reserve(n*2))return "";
  while(n--){out+=alphabet[*p>>4];out+=alphabet[*p++&15];}return out;
}
inline String id(){
  uint8_t x[16];esp_fill_random(x,sizeof(x));x[6]=(x[6]&15)|64;x[8]=(x[8]&63)|128;
  return hex(x,4)+"-"+hex(x+4,2)+"-"+hex(x+6,2)+"-"+hex(x+8,2)+"-"+hex(x+10,6);
}
inline bool md5(const String &s,uint8_t *p){
  auto *md=mbedtls_md_info_from_type(MBEDTLS_MD_MD5);
  return md&&!mbedtls_md(md,(const uint8_t*)s.c_str(),s.length(),p);
}
inline String hmac(const String& key,const String& data){
  uint8_t p[32]{};
  auto *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if(!md||mbedtls_md_hmac(md,(const uint8_t*)key.c_str(),key.length(),(const uint8_t*)data.c_str(),data.length(),p))return "";
  return hex(p,sizeof(p));
}
inline String url(const String &in){
  String out;const char *h="0123456789ABCDEF";
  for(unsigned char c:in){
    if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=(char)c;
    else {out+='%';out+=h[c>>4];out+=h[c&15];}
  }
  return out;
}
inline String verpacken(const String& plain,const String& key){
  if(key.length()!=16||plain.length()>4096)return "";
  Bytes buf(28+plain.length());
  esp_fill_random(buf.data(),12);
  mbedtls_gcm_context g;mbedtls_gcm_init(&g);
  int rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,(const uint8_t*)key.c_str(),128);
  if(!rc)rc=mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,plain.length(),buf.data(),12,nullptr,0,
      (const uint8_t*)plain.c_str(),buf.data()+12,16,buf.data()+12+plain.length());
  mbedtls_gcm_free(&g);
  if(rc)return "";
  Bytes b(4*((buf.size()+2)/3)+1);size_t n=0;
  if(mbedtls_base64_encode(b.data(),b.size(),&n,buf.data(),buf.size()))return "";
  return String((const char*)b.data(),n);
}
inline bool auspacken(const char* b64,const String &key,Bytes &out){
  if(!b64 || key.length()!=16)return false;
  size_t len=strlen(b64),n=0;
  if(!len || len>64000)return false;
  Bytes b(3*(len/4)+4);
  if(mbedtls_base64_decode(b.data(),b.size(),&n,(const uint8_t*)b64,len)||n<28)return false;
  out.resize(n-28+1);
  mbedtls_gcm_context g;mbedtls_gcm_init(&g);
  int rc=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,(const uint8_t*)key.c_str(),128);
  if(!rc)rc=mbedtls_gcm_auth_decrypt(&g,n-28,b.data(),12,nullptr,0,b.data()+n-16,16,b.data()+12,out.data());
  mbedtls_gcm_free(&g);
  if(rc){weg(out);return false;}
  out[n-28]=0;return true;
}
inline bool vorbereiten(const Konto& k,Anfrage &a,const String &plain,String &enc){
  if(!k.refresh.length()||!k.token.length())return false;
  if(!a.rid.length())a.rid=id();
  if(!a.zeit.length())a.zeit=String((long long)time(nullptr)*1000LL);
  uint8_t b[16];
  if(!md5(a.rid+k.refresh,b))return false;
  String hash=hex(b,16);
  a.key=hmac(a.rid,hash).substring(0,16);
  if(a.key.length()!=16)return false;
  enc=plain.length()?verpacken(plain,a.key):String();
  if(plain.length()&&!enc.length())return false;
  String h=String("X-appKey=")+clientId+"||X-requestId="+a.rid+"||X-time="+a.zeit+"||X-token="+k.token+enc;
  a.signatur=hmac(hash,h);weg(h);weg(hash);return a.signatur.length()==64;
}
inline bool dienst(String host){
  if(!host.startsWith("https://"))return false;
  host.remove(0,8);
  if(host.endsWith("/"))host.remove(host.length()-1);
  if(!host.length()||host.length()>100||!isalpha(host[0])||host.indexOf("..")>=0)return false;
  for(unsigned char c:host)if(!isalnum(c)&&c!='-'&&c!='.')return false;
  for(auto suffix:{".tuyaeu.com",".tuyaus.com",".tuyacn.com",".tuyain.com",".iotbing.com",".tuya.com",".ismartlife.me"})
    if(host.endsWith(suffix))return true;
  return false;
}
constexpr char gateway[]="https://apigw.iotbing.com";
constexpr char pfad[]="/v1.0/m/life/home-assistant/qrcode/tokens";
int https(const String &adresse,bool post,const String &body,String &antwort,const Konto *k=nullptr,const Anfrage *a=nullptr);
bool aufruf(const Konto& k,const String &path,const String &param,Bytes &out,bool post=false);
bool abmelden(Konto &k);
} // namespace Freigabe
