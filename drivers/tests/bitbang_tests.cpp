#include "mpsm/bitbang.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << ": " #expr << '\n'; std::exit(1); } } while (false)
struct Pins {
  bool levels[17] = {};
  std::vector<bool> rising_bits;
  std::vector<std::uint32_t> delays;
  bool fail = false;
  bool output(std::uint8_t gpio) { CHECK(gpio == 13 || gpio == 14 || gpio == 12 || gpio == 15 || gpio == 2); return !fail; }
  bool write(std::uint8_t gpio, bool high) {
    CHECK(gpio == 13 || gpio == 14 || gpio == 12 || gpio == 15 || gpio == 2);
    if (fail) return false;
    if (gpio == 14 && high && !levels[14]) rising_bits.push_back(levels[13]);
    levels[gpio] = high; return true;
  }
  void delayUs(std::uint32_t us) { delays.push_back(us); }
  void delayMs(std::uint16_t) {}
  void service() {}
  unsigned streamValue() const { unsigned n = 0; for (auto bit : rising_bits) n = (n << 1) | unsigned(bit); return n; }
};
int main() {
  Pins pins; mpsm::BitBangDisplayIo<Pins> io(pins);
  CHECK(!io.transferWord(1)); CHECK(io.claim()); CHECK(!io.claim());
  CHECK(!io.configureSpi(0)); CHECK(!io.configureSpi(1000001)); CHECK(io.configureSpi(1000000));
  CHECK(!io.setWordBits(9)); CHECK(io.setWordBits(8)); CHECK(io.transferWord(0x20));
  CHECK(pins.rising_bits.size() == 8); CHECK(pins.streamValue() == 0x20); CHECK(!pins.levels[14]);
  CHECK(pins.delays.size() == 16); for (auto d : pins.delays) CHECK(d == 1);
  pins.rising_bits.clear(); pins.delays.clear(); CHECK(io.setWordBits(16)); CHECK(io.transferWord(0xf800));
  CHECK(pins.rising_bits.size() == 16); CHECK(pins.streamValue() == 0x00f8); CHECK(!pins.levels[14]);
  CHECK(!io.writePin(6,true)); CHECK(!io.pinMode(6,mpsm::PinMode::Output));
  CHECK(io.configureSpi(100000)); CHECK(io.transferWord(0xabcd));
  CHECK(pins.delays.back() == 5);
  pins.fail = true; CHECK(!io.transferWord(0)); CHECK(!io.writePin(12,false));
  io.release(); CHECK(!io.setWordBits(8)); CHECK(!io.configureSpi(100000));
  std::cout << "PASS: bitbang MODE0 rising-edge bits, raw16 low-byte-first, conservative frequency, pin restrictions and failures.\n";
}
