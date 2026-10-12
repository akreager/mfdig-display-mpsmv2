// Independent bounded display preference record; no Wi-Fi/authorization data. MIT.
#pragma once
#include "filament_library.hpp"
#include <cstring>
namespace mpsm_ui {
struct Appearance {
  static constexpr std::uint32_t Key=0xffffffffu;
  static constexpr unsigned Bytes=32;
  static std::uint32_t crc(const std::uint8_t* b,unsigned n){std::uint32_t v=0xffffffff;for(unsigned i=0;i<n;++i){v^=b[i];for(unsigned j=0;j<8;++j)v=(v>>1)^((v&1)?0xedb88320u:0);}return v^0xffffffff;}
  static void encode(bool dark,std::uint8_t (&b)[Bytes]){std::memset(b,0,Bytes);std::memcpy(b,"FAP1",4);b[4]=1;b[6]=Bytes;b[8]=dark?1:0;const auto sum=crc(b,28);for(unsigned i=0;i<4;++i)b[28+i]=std::uint8_t(sum>>(i*8));}
  static bool decode(const std::uint8_t* b,bool& dark){if(std::memcmp(b,"FAP1",4)||b[4]!=1||b[5]||b[6]!=Bytes||b[7]||b[8]>1)return false;for(unsigned i=9;i<28;++i)if(b[i])return false;
    std::uint32_t sum=0;for(unsigned i=0;i<4;++i)sum|=std::uint32_t(b[28+i])<<(i*8);if(crc(b,28)!=sum)return false;dark=b[8]!=0;return true;}
  static bool load(FilamentStore& store,bool& dark){std::uint8_t b[Bytes];return store.available()&&store.read(Key,b,Bytes)&&decode(b,dark);}
  static bool save(FilamentStore& store,bool dark){if(!store.available()||!store.beginGroup())return false;std::uint8_t b[Bytes],verify[Bytes];encode(dark,b);
    const bool ok=store.replace(Key,b,Bytes)&&store.read(Key,verify,Bytes)&&!std::memcmp(b,verify,Bytes)&&store.commitGroup();if(!ok)store.abortGroup();return ok;}
};
}
