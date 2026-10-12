#pragma once
#include <cstdint>

namespace mpsm {
// Testable HSPI1 word engine. Access offsets are relative to 0x60000100.
// Access supplies read(offset), write(offset,value), micros(), fence().
// No flash/SPI0 commands, register-select GPIO or bus ownership here.
template<class Access> class HspiWords {
public:
  explicit HspiWords(Access& access) : access_(access) {}
  HspiWords(const HspiWords&) = delete;
  HspiWords& operator=(const HspiWords&) = delete;
  bool configureStockUser() {
    if (!waitIdle()) return false;
    access_.write(0x1c, 0x08000041u);
    return setBits(8);
  }
  bool setBits(std::uint8_t bits) {
    if ((bits != 8 && bits != 16) || !waitIdle()) return false;
    constexpr std::uint32_t mask = (0x1ffu << 17) | (0x1ffu << 8);
    const std::uint32_t length = bits - 1;
    access_.write(0x20, (access_.read(0x20) & ~mask) | (length << 17) | (length << 8));
    access_.write(0x1c, access_.read(0x1c) & ~0x80u);
    bits_ = bits; return true;
  }
  bool transfer(std::uint16_t raw) {
    if (!waitIdle()) return false;
    access_.write(0x40, bits_ == 8 ? raw & 0xffu : raw);
    access_.fence();
    access_.write(0, access_.read(0) | busy);
    access_.fence();
    return waitIdle();
  }
private:
  static constexpr std::uint32_t busy = 1u << 18;
  Access& access_;
  std::uint8_t bits_ = 8;
  bool waitIdle() {
    // Normal 8/16-bit transfers finish in a few register reads. Do not pay
    // micros() overhead twice for every pixel; retain timeout on a stuck bus.
    for(unsigned spin=0;spin<16;++spin)if(!(access_.read(0)&busy))return true;
    const std::uint32_t start = access_.micros();
    while (access_.read(0) & busy) {
      if (std::uint32_t(access_.micros() - start) >= 25000u) return false;
    }
    return true;
  }
};
} // namespace mpsm
