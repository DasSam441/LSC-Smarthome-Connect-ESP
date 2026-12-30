#pragma once
#include "Abschnitte.h"
#include <stdio.h>
#include <string>

namespace TapoBild {
constexpr unsigned anzahl=50;
constexpr uint64_t alle=(uint64_t(1)<<anzahl)-1;

inline uint64_t bereich(int von,int bis){
  if(von<1||bis<von||bis>int(anzahl))return 0;
  return Abschnitte::alle(bis)^Abschnitte::alle(von-1);
}

// Eine komplette statische Szene, ohne Lauflicht und ohne Altfarben.
// API set_lighting_effect, Zonen ab 0. Die Bedienoberfläche zählt ab 1.
inline std::string szene(uint64_t maske,int h,int s,int hell,uint32_t nummer){
  if(!maske||(maske&~alle)||h<0||h>359||s<0||s>100||hell<1||hell>100)return {};
  char farbe[20],kopf[256];
  snprintf(farbe,sizeof farbe,"[%d,%d,100]",h,s);
  const int len=snprintf(kopf,sizeof kopf,
    "{\"brightness\":%d,\"custom\":1,\"display_colors\":[%s],\"enable\":1,"
    "\"id\":\"c5a000000000400080000000%08lx\",\"name\":\"C5 Startampel\","
    "\"type\":\"static\",\"transition\":0,\"expansion_strategy\":1,\"segments\":[",hell,farbe,(unsigned long)nummer);
  if(len<0||size_t(len)>=sizeof kopf)return {};
  std::string bild;
  bild.reserve(1152);bild+=kopf;
  for(unsigned i=0;i<anzahl;i++){
    if(i)bild+=',';
    bild+=std::to_string(i);
  }
  bild+="],\"sequence\":[";
  for(unsigned i=0;i<anzahl;i++){
    if(i)bild+=',';
    bild+=(maske&(uint64_t(1)<<i))?farbe:"[0,0,0]";
  }
  bild+="]}";
  return bild;
}
} // namespace TapoBild
