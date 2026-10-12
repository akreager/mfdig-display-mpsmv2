// Bounded, completion-aware extrusion contract. MIT.
#pragma once
#include <stdint.h>
#include <string.h>
namespace Ui1Extruder {
enum Result : uint8_t { Unknown=0, Ready=1, Running=2, Done=3, Cancelling=4, Cancelled=5, Failed=6, Closed=7 };
constexpr uint32_t LeaseMs = 30000, SegmentMs = 65000;
inline bool token(const char* text) {
  if (!text || strlen(text) != 32) return false;
  bool nonzero = false;
  for (unsigned i=0; i<32; ++i) {
    const char c=text[i];
    if (!((c>='0'&&c<='9')||(c>='a'&&c<='f'))) return false;
    nonzero = nonzero || c!='0';
  }
  return nonzero;
}
inline bool fields(const char* text, char (&storage)[96], char* (&items)[4], unsigned count) {
  if (!text || strlen(text)>=sizeof(storage) || !count || count>4) return false;
  strcpy(storage,text); unsigned n=1; items[0]=storage;
  for (char* c=storage; *c; ++c) if (*c==',') {
    if (n==count) return false;
    *c=0; items[n++]=c+1;
  }
  return n==count;
}
}
