#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Abschnitte {
// Tuya Dreamcolor DP 61 (paint_colour_data). Die Nummerierung beginnt bei 1.
// Direkte Auswahl statt Verlauf. Ein Index entspricht einer Treibergruppe.
constexpr int maximum=64;
constexpr size_t puffer=12+maximum;
inline uint64_t alle(int n){return n==64?UINT64_MAX:(uint64_t(1)<<n)-1;}
inline size_t auswahl(uint8_t (&out)[puffer],int gesamt,uint64_t maske,int h,int s,int v){
  if(gesamt<2||gesamt>maximum||!maske||(maske&~alle(gesamt))||
     h<0||h>359||s<0||s>100||v<0||v>100)return 0;
  bool alles=maske==alle(gesamt);
  out[0]=0;out[1]=1;out[2]=0;out[3]=gesamt;
  out[4]=v==0?2:alles?0:1;
  auto wort=[&](size_t pos,int x){out[pos]=x>>8;out[pos+1]=x&255;};
  wort(5,v?h:0);wort(7,v?10*s:0);wort(9,10*v);
  if(alles&&v)return 11;
  size_t n=12;
  for(int i=0;i<gesamt;i++)if(maske&(uint64_t(1)<<i))out[n++]=i+1;
  out[11]=0x80|(n-12);
  return n;
}
inline size_t paket(uint8_t (&out)[puffer],int gesamt,int von,int bis,int h,int s,int v){
  if(von<1||bis<von||bis>gesamt||gesamt>maximum)return 0;
  return auswahl(out,gesamt,alle(bis)^alle(von-1),h,s,v);
}
}
