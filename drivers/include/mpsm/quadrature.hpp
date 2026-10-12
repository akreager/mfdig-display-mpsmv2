#pragma once
#include <cstdint>
namespace mpsm {
// Full Gray-code cycles, with sign matching legacy GPIO5-fall / GPIO4-high +1.
// Use one coherent GPIO snapshot; illegal two-bit jumps are discarded, never
// guessed as a direction. Edge bounce cancels before a full cycle is emitted.
class QuadratureDecoder {
 public:
  void reset(std::uint8_t state){previous_=detent_=state&3u;quarter_=0;}
  inline __attribute__((always_inline)) std::int8_t edge(std::uint8_t state) {
    state&=3u;
    const std::uint8_t old=previous_;previous_=state;
    if(old==state)return 0;
    if((old^state)==3u){quarter_=0;return 0;}
    constexpr std::uint32_t lut=(1u<<8)|(1u<<26)|(1u<<22)|(1u<<4)|
      (2u<<2)|(2u<<14)|(2u<<28)|(2u<<16);
    const unsigned code=(lut>>(2u*((old<<2)|state)))&3u;
    quarter_+=code==1?1:code==2?-1:0;
    if(state!=detent_)return 0;
    const std::int8_t result=quarter_>=4?1:quarter_<=-4?-1:0;
    quarter_=0;return result;
  }
 private:
  std::uint8_t previous_=3,detent_=3;std::int8_t quarter_=0;
};
}
