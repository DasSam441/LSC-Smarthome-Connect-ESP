#include "TuyaFreigabe.h"
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

namespace Freigabe {
static esp_err_t ereignis(esp_http_client_event_t *evt){
  if(evt->event_id==HTTP_EVENT_ON_DATA && evt->data_len>0){
    auto &s=*static_cast<String*>(evt->user_data);
    if(s.length()+evt->data_len>65000 || !s.concat((const char*)evt->data,evt->data_len))return ESP_FAIL;
  }
  return ESP_OK;
}
int https(const String &adresse,bool post,const String &body,String &antwort,const Konto *k,const Anfrage *a){
  if(!adresse.startsWith("https://") || adresse.length()>4500 || time(nullptr)<1700000000)return 0;
  esp_http_client_config_t cfg{};
  cfg.url=adresse.c_str();cfg.crt_bundle_attach=esp_crt_bundle_attach;
  cfg.timeout_ms=8500;cfg.disable_auto_redirect=true;
  cfg.event_handler=ereignis;cfg.user_data=&antwort;
  cfg.buffer_size=2100;cfg.buffer_size_tx=2200;
  auto c=esp_http_client_init(&cfg);if(!c)return 0;
  esp_http_client_set_method(c,post?HTTP_METHOD_POST:HTTP_METHOD_GET);
  esp_http_client_set_header(c,"Accept","application/json");
  esp_http_client_set_header(c,"Accept-Encoding","identity");
  if(k && a){
    esp_http_client_set_header(c,"X-appKey",clientId);
    esp_http_client_set_header(c,"X-token",k->token.c_str());
    esp_http_client_set_header(c,"X-requestId",a->rid.c_str());
    esp_http_client_set_header(c,"X-sid","");
    esp_http_client_set_header(c,"X-time",a->zeit.c_str());
    esp_http_client_set_header(c,"X-sign",a->signatur.c_str());
  }
  if(post && body.length()){
    esp_http_client_set_header(c,"Content-Type","application/json");
    esp_http_client_set_post_field(c,body.c_str(),body.length());
  }
  int result=esp_http_client_perform(c)==ESP_OK?esp_http_client_get_status_code(c):0;
  esp_http_client_cleanup(c);return result;
}
bool aufruf(const Konto& k,const String &path,const String &param,Bytes &out,bool post){
  if(!dienst(k.host)||!path.startsWith("/v1.0/m/"))return false;
  Anfrage a;String enc;
  if(!vorbereiten(k,a,param,enc))return false;
  String u=k.host+path;
  if(!post&&enc.length())u+="?encdata="+url(enc);
  String res,body=post?String("{\"encdata\":\"")+enc+"\"}":String();
  if(https(u,post,body,res,&k,&a)!=200)return false;
  std::unique_ptr<cJSON,decltype(&cJSON_Delete)> doc(cJSON_Parse(res.c_str()),cJSON_Delete);
  weg(res);
  if(!doc||!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(doc.get(),"success")))return false;
  if(post)return true;
  const char *b64=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc.get(),"result"));
  return auspacken(b64,a.key,out);
}
bool abmelden(Konto &k){
  bool ok=true;
  if(k.token.length() && k.terminal.length()){
    auto *j=cJSON_CreateObject();
    cJSON_AddStringToObject(j,"accessToken",k.token.c_str());
    cJSON_AddStringToObject(j,"terminalId",k.terminal.c_str());
    char *raw=cJSON_PrintUnformatted(j);cJSON_Delete(j);
    Bytes b;ok=raw&&aufruf(k,"/v1.0/m/token/terminal/expire",raw,b,true);
    if(raw){memset(raw,0,strlen(raw));cJSON_free(raw);}
  }
  k.leeren();return ok;
}
}
