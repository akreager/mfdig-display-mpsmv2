#include "mpsm/display.hpp"
#include "mpsm/input.hpp"
#include "mpsm/uart.hpp"
#include "mpsm/quadrature.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << ": " #expr << '\n'; std::exit(1); } } while (false)
struct Event { char kind; unsigned a, b; };
class MockDisplay final : public mpsm::DisplayIo {
public:
  std::vector<Event> events;
  bool held = false, busy = false, fail_config = false;
  unsigned bits = 8, transfers = 0, fail_transfer = 0, releases = 0;
  bool claim() override { if (held || busy) return false; held = true; return true; }
  void release() override { CHECK(held); held = false; ++releases; }
  bool configureSpi(std::uint32_t hz) override { events.push_back({'C', hz, 0}); return !fail_config; }
  bool pinMode(std::uint8_t gpio, mpsm::PinMode) override {
    CHECK(mpsm::V2Profile::may_drive(gpio)); events.push_back({'M', gpio, 0}); return true;
  }
  bool writePin(std::uint8_t gpio, bool high) override {
    CHECK(mpsm::V2Profile::may_drive(gpio)); events.push_back({'G', gpio, unsigned(high)}); return true;
  }
  bool setWordBits(std::uint8_t value) override {
    CHECK(value == 8 || value == 16); bits = value; events.push_back({'B', value, 0}); return true;
  }
  bool transferWord(std::uint16_t raw) override {
    CHECK(held); ++transfers;
    if (transfers == fail_transfer) return false;
    events.push_back({'W', raw, bits}); return true;
  }
  void delayMs(std::uint16_t ms) override { events.push_back({'D', ms, 0}); }
  void service() override { events.push_back({'S', 0, 0}); }
  unsigned count(char kind, unsigned a, unsigned b) const {
    unsigned n = 0; for (auto e : events) if (e.kind == kind && e.a == a && e.b == b) ++n; return n;
  }
};
class MockUart final : public mpsm::UartIo {
public:
  bool short_write = false;
  std::vector<std::uint8_t> data;
  bool begin(std::uint32_t baud) override { CHECK(baud == 512000); return true; }
  std::size_t write(const std::uint8_t* bytes, std::size_t n) override {
    data.insert(data.end(), bytes, bytes + n); return short_write ? n - 1 : n;
  }
  int read() override { return 0xfe; }
};

int main(int argc, char** argv) {
  MockDisplay bus;
  mpsm::Display display(bus);
  CHECK(!display.ready()); CHECK(!display.fill({0, 0, 1, 1}, 0)); CHECK(bus.events.empty());
  CHECK(!display.begin(0)); CHECK(!display.begin(40000001)); CHECK(bus.events.empty());
  CHECK(display.begin()); CHECK(display.ready()); CHECK(!bus.held); CHECK(bus.bits == 8);
  CHECK(bus.events.front().a == 1000000);
  CHECK(bus.count('D', 100, 0) == 3); // reset low/high plus stock post-soft-reset delay
  if (argc == 2 && std::string(argv[1]) == "--trace-init") {
    for (auto e : bus.events) std::cout << e.kind << '\t' << e.a << '\t' << e.b << '\n';
    return 0;
  }
  bus.events.clear();
  CHECK(display.fill({1, 2, 2, 3}, 0xf800));
  CHECK(bus.count('W', 0xf800, 16) == 1); // reuse retained shift-register outputs
  CHECK(bus.count('G', 12, 0) == 6); CHECK(bus.count('G', 12, 1) == 6);
  CHECK(bus.count('G', 15, 0) == 9); CHECK(bus.count('G', 15, 1) == 9);
  std::vector<unsigned> bytes;
  for (auto e : bus.events) if (e.kind == 'W' && e.b == 8) bytes.push_back(e.a);
  const std::vector<unsigned> window = {
    0x20,0x2a,0,0,0x40,0, 0x20,0x2a,0,1,0x40,1,
    0x20,0x2a,0,2,0x40,0, 0x20,0x2a,0,3,0x40,2,
    0x20,0x2b,0,0,0x40,0, 0x20,0x2b,0,1,0x40,2,
    0x20,0x2b,0,2,0x40,0, 0x20,0x2b,0,3,0x40,4,
    0x20,0x2c,0,0};
  CHECK(bytes == window); CHECK(bus.bits == 8); CHECK(!bus.held);
  const std::uint16_t pixels[] = {0xf800, 0x07e0, 0x001f, 0xffff};
  bus.events.clear(); CHECK(display.writePixels({852, 478, 2, 2}, pixels, 4));
  for (auto color : pixels) CHECK(bus.count('W', color, 16) == 1);
  CHECK(bus.count('G',12,0) == 4);
  const std::uint16_t repeated[]={0xf800,0xf800,0xf800,0x07e0,0x07e0,0xf800};
  bus.events.clear();CHECK(display.writePixels({0,0,6,1},repeated,6));CHECK(bus.count('W',0xf800,16)==2&&bus.count('W',0x07e0,16)==1&&bus.count('G',12,0)==6);
  // Electrical phase decoding remains unchanged; physical polarity normalized
  // once at the specimen boundary, never separately in menu/movement editors.
  mpsm::QuadratureDecoder wheel;wheel.reset(3);int clockwise=0;
  for(unsigned state:{2u,0u,1u,3u})clockwise+=mpsm::V2Profile::encoder_direction*wheel.edge(std::uint8_t(state));
  CHECK(clockwise==1);int counter=0;for(unsigned state:{1u,0u,2u,3u})counter+=mpsm::V2Profile::encoder_direction*wheel.edge(std::uint8_t(state));CHECK(counter==-1);
  bus.events.clear();
  CHECK(!display.fill({0,0,0,1},0)); CHECK(!display.fill({853,479,2,1},0));
  CHECK(!display.fill({65535,0,1,1},0)); CHECK(!display.fill({0,0,65535,65535},0));
  CHECK(!display.writePixels({0,0,2,2},pixels,3)); CHECK(!display.writePixels({0,0,1,1},nullptr,1));
  CHECK(bus.events.empty());
  bus.busy = true; CHECK(!display.fill({0,0,1,1},0)); CHECK(display.ready()); CHECK(bus.events.empty()); bus.busy = false;
  CHECK(display.fill({0,0,854,480},0x1234)); CHECK(bus.count('G',12,0) == 409920);
  CHECK(bus.count('W',0x1234,16) == 1); CHECK(bus.count('S',0,0) > 0);
  bus.events.clear(); CHECK(display.setEnabled(false)); CHECK(bus.count('W',0x28,8) == 1); CHECK(bus.count('D',100,0) == 1);
  bus.events.clear(); CHECK(display.setEnabled(true)); CHECK(bus.count('W',0x29,8) == 1);
  for (unsigned failure = 1; failure <= 52; ++failure) { // every address-window byte
    bus.events.clear(); bus.fail_transfer = bus.transfers + failure;
    CHECK(!display.fill({0,0,1,1},0)); CHECK(!display.ready()); CHECK(bus.bits == 8); CHECK(!bus.held);
    CHECK(bus.events.back().kind == 'B');
    const auto before = bus.events.size(); CHECK(!display.fill({0,0,1,1},0)); CHECK(bus.events.size() == before);
    bus.fail_transfer = 0; CHECK(display.begin());
  }
  bus.events.clear(); bus.fail_config = true; CHECK(!display.begin()); CHECK(!display.ready()); CHECK(!bus.held);
  bus.fail_config = false; CHECK(display.begin(40000000));
  CHECK(mpsm::Display::rgb565(255,0,0) == 0xf800); CHECK(mpsm::Display::rgb565(0,255,0) == 0x07e0);
  CHECK(mpsm::Display::rgb565(0,0,255) == 0x001f);
  for (unsigned high = 0; high <= 31; ++high) {
    const int score = int(high) * 2 - 30;
    const int expected = high > 30 ? 0 : score >= 21 ? 1 : score <= -21 ? -1 : 0;
    CHECK(mpsm::classifyEncoderVotes(high) == expected);
  }
  mpsm::ButtonDebouncer button;
  CHECK(button.update(true,0) == 0);
  CHECK(button.update(false,10) == 0); CHECK(button.update(true,15) == 0);
  CHECK(button.update(false,30) == 0); CHECK(button.update(false,49) == 0);
  CHECK(button.update(false,50) == mpsm::Pressed);
  CHECK(button.update(true,100) == 0); CHECK(button.update(true,120) == (mpsm::Released | mpsm::Click));
  CHECK(button.update(false,200) == 0); CHECK(button.update(false,220) == mpsm::Pressed);
  CHECK(button.update(false,1719) == 0); CHECK(button.update(false,1720) == mpsm::LongPress);
  CHECK(button.update(false,1900) == 0); CHECK(button.update(true,2000) == 0); CHECK(button.update(true,2020) == mpsm::Released);
  button.reset(false,0); CHECK(button.update(false,2000) == 0);
  CHECK(button.update(true,2100) == 0); CHECK(button.update(true,2120) == 0);
  button.reset(true,0xfffffff0u); CHECK(button.update(false,0xfffffff5u) == 0); CHECK(button.update(false,9) == mpsm::Pressed);
  button.reset(true,0); CHECK(button.update(false,10) == 0); CHECK(button.update(false,30) == mpsm::Pressed);
  CHECK(button.update(true,2000) == 0); CHECK(button.update(true,2020) == (mpsm::Released | mpsm::LongPress));
  MockUart serial; mpsm::PrinterUart uart(serial);
  CHECK(!uart.writeLegacyAscii("{V:0}",5)); CHECK(serial.data.empty());
  CHECK(uart.begin()); CHECK(uart.writeLegacyAscii("{V:0}",5));
  CHECK(serial.data == std::vector<std::uint8_t>({0xfb,0xd6,0xba,0xb0,0xfd})); CHECK(uart.readRaw() == 0xfe);
  const auto size = serial.data.size(); CHECK(!uart.writeLegacyAscii("\x7f",1)); CHECK(serial.data.size() == size);
  CHECK(!uart.writeLegacyAscii("a",128)); CHECK(!uart.writeLegacyAscii(nullptr,1)); CHECK(!uart.writeRaw(nullptr,1));
  serial.short_write = true; CHECK(!uart.writeLegacyAscii("abc",3));
  const auto failed = serial.data.size(); CHECK(!uart.writeLegacyAscii("abc",3)); CHECK(serial.data.size() == failed);
  for (std::uint8_t gpio = 0; gpio <= 16; ++gpio) CHECK(mpsm::V2Profile::may_drive(gpio) == (gpio == 2 || gpio == 12 || gpio == 15));
  std::cout << "PASS: display framing/pixels/bounds/failure recovery, all encoder vote counts, button debounce/hold/rollover, UART encoding/no replay.\n";
}
