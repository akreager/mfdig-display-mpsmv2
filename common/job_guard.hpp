// Authoritative event epoch plus fresh client binding. No physical RNG needed. MIT.
#pragma once
#include <stdint.h>
namespace Ui1Job {
inline bool epoch(const char* text,uint32_t& out){
  if(!text||!*text)return false;
  uint32_t n=0;
  for(;*text;++text){if(*text<'0'||*text>'9')return false;const unsigned d=unsigned(*text-'0');if(n>(UINT32_MAX-d)/10)return false;n=n*10+d;}
  out=n;return true;
}
}
