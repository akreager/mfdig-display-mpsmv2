#pragma once
#include <cstdint>

namespace mpsm {
enum class PinMode { Output, InputPullup };

// Operations refer to the ESP's runtime board bus, NEVER an external programmer.
// transferWord sends byte 0 first, MSB first WITHIN each byte. No byte swapping.
// claim/release serialize ownership; implementations must not reset flash pins.
class DisplayIo {
public:
  virtual ~DisplayIo() = default;
  virtual bool claim() = 0;
  virtual void release() = 0;
  virtual bool configureSpi(std::uint32_t hz) = 0;
  virtual bool pinMode(std::uint8_t gpio, PinMode mode) = 0;
  virtual bool writePin(std::uint8_t gpio, bool high) = 0;
  virtual bool setWordBits(std::uint8_t bits) = 0;
  virtual bool transferWord(std::uint16_t raw) = 0; // wait with bounded timeout
  virtual void delayMs(std::uint16_t ms) = 0;
  virtual void service() = 0; // watchdog/UI service; must not reenter this bus
};
} // namespace mpsm
