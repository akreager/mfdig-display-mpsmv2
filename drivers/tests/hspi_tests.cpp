#include "mpsm/hspi_words.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << ": " #expr << '\n'; std::exit(1); } } while (false)
struct Access {
  std::uint32_t registers[17] = {};
  std::uint32_t time = 0;
  bool stuck = false;
  unsigned fences = 0;
  std::vector<unsigned> writes;
  std::uint32_t read(std::uint8_t offset) {
    CHECK(offset == 0 || offset == 0x1c || offset == 0x20 || offset == 0x40);
    if (offset == 0 && !stuck) registers[0] &= ~(1u << 18);
    return registers[offset / 4];
  }
  void write(std::uint8_t offset, std::uint32_t value) {
    CHECK(offset == 0 || offset == 0x1c || offset == 0x20 || offset == 0x40);
    writes.push_back(offset); registers[offset / 4] = value;
  }
  std::uint32_t micros() { time += 1000; return time; }
  void fence() { ++fences; }
};
int main() {
  Access reg; mpsm::HspiWords<Access> words(reg);
  CHECK(words.configureStockUser()); CHECK(reg.registers[0x1c/4] == 0x08000041u);
  CHECK(reg.registers[0x20/4] == ((7u << 17) | (7u << 8)));
  CHECK(!words.setBits(9)); CHECK(words.transfer(0xabcd)); CHECK(reg.registers[0x40/4] == 0xcd);
  reg.registers[0x20/4] |= 0x80000003u; CHECK(words.setBits(16));
  CHECK(reg.registers[0x20/4] == (0x80000003u | (15u << 17) | (15u << 8)));
  CHECK(words.transfer(0xf800)); CHECK(reg.registers[0x40/4] == 0xf800); CHECK(reg.fences == 4);
  CHECK(reg.time==0); // idle/short transfers don't call micros per pixel
  reg.stuck = true; reg.registers[0] = 1u << 18;
  const auto writes = reg.writes.size(); CHECK(!words.transfer(0xffff)); CHECK(reg.writes.size() == writes);
  CHECK(!words.setBits(8)); CHECK(!words.configureStockUser());
  reg.time = 0xfffff000u; CHECK(!words.transfer(0xffff)); // timeout across counter wrap
  reg.stuck = false; CHECK(words.setBits(8)); CHECK(words.transfer(0x80)); CHECK(reg.registers[0x40/4] == 0x80);
  reg.stuck = true; reg.registers[0] = 0; // can start, but hardware never completes
  CHECK(!words.transfer(0x55)); CHECK(reg.registers[0x40/4] == 0x55);
  std::cout << "PASS: HSPI widths/register masks/raw words, unrelated-bit preservation, pre/post-transfer timeout and rollover.\n";
}
