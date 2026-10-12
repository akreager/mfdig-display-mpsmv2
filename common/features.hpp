// Extended feature negotiation; the original 16-bit capability word is full. MIT.
#pragma once
#include <stdint.h>
#include <string.h>
namespace Ui1Features {
constexpr uint32_t FileRead = 1;
constexpr uint32_t TaggedLaunch = 2;
inline bool gcodeName(const char* name){
  const char* ext=strrchr(name,'.');if(!ext)return false;
  char lower[8]{};unsigned i=0;for(;ext[i]&&i<7;++i)lower[i]=ext[i]>='A'&&ext[i]<='Z'?char(ext[i]-'A'+'a'):ext[i];
  if(ext[i])return false;
  return !strcmp(lower,".g")||!strcmp(lower,".gc")||!strcmp(lower,".gco")||!strcmp(lower,".gcode");
}
}
