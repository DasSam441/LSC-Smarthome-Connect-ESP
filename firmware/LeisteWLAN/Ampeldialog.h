#pragma once
namespace Zuhause::Profile {
using namespace Startfolge;
inline void planJSON(cJSON *obj,int id,int anzahl,const Plan& plan){
  cJSON_AddBoolToObject(obj,"primary",true);
  if(plan.id!=id||plan.gesamt!=anzahl)return;
  auto *j=cJSON_AddObjectToObject(obj,"plan");
  cJSON_AddBoolToObject(j,"enabled",plan.aktiv);
  cJSON_AddNumberToObject(j,"finish",plan.ende);
  cJSON_AddNumberToObject(j,"interval",plan.takt);
  cJSON_AddNumberToObject(j,"level",plan.hell);
  cJSON_AddBoolToObject(j,"mappedOnly",plan.nurFelder);
  auto *arr=cJSON_AddArrayToObject(j,"map");
  for(int i=0;i<plan.sichtbar;i++)cJSON_AddItemToArray(arr,cJSON_CreateNumber(plan.feld[i]));
}
inline bool auslesen(cJSON *r,int id,Plan& p,bool teil){
  const int gesamt=zahl(r,"groups"),ende=zahl(r,"finish"),takt=zahl(r,"interval"),hell=zahl(r,"level");
  auto *arr=feld(r,"map");const int n=cJSON_GetArraySize(arr);
  if(!cJSON_IsArray(arr)||n<1||n>gesamt||gesamt>Abschnitte::maximum||
     ende<0||ende>GelbAus||takt<0||takt>400||hell<1||hell>100||
     !cJSON_IsBool(feld(r,"enabled"))||!cJSON_IsBool(feld(r,"mappedOnly")))return false;
  p.id=id;p.gesamt=gesamt;p.sichtbar=n;p.ende=ende;p.takt=takt;p.hell=hell;
  p.aktiv=cJSON_IsTrue(feld(r,"enabled"));p.nurFelder=cJSON_IsTrue(feld(r,"mappedOnly"));
  for(int i=0;i<n;i++){
    auto *v=cJSON_GetArrayItem(arr,i);
    if(!cJSON_IsNumber(v)||v->valuedouble!=v->valueint||v->valueint<0||v->valueint>5)return false;
    p.feld[i]=v->valueint;
  }
  return p.gueltig(teil);
}
} // namespace Zuhause::Profile
