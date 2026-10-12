#pragma once
#include "io.hpp"
#include "board_profile.hpp"
#include <cstdint>

namespace mpsm {
// Slow, deterministic fallback independent of Arduino/SPI registers.
// Pins supplies bool output(gpio), bool write(gpio, high), delayUs, delayMs,
// and service. Use one instance, owned by main-loop code, not an ISR.
// This is software MODE0; hardware timing still requires qualification.
template<class Pins> class BitBangDisplayIo final : public DisplayIo {
public:
  explicit BitBangDisplayIo(Pins& pins) : pins_(pins) {}
  BitBangDisplayIo(const BitBangDisplayIo&) = delete;
  BitBangDisplayIo& operator=(const BitBangDisplayIo&) = delete;
  bool claim() override { if (held_) return false; held_ = true; return true; }
  void release() override { held_ = false; }
  bool configureSpi(std::uint32_t hz) override {
    if (!held_ || hz == 0 || hz > 1000000u) return false;
    // Whole-microsecond timing deliberately rounds down the actual frequency.
    half_period_us_ = (500000u + hz - 1u) / hz;
    return pins_.write(V2Profile::serial_clock, false) && pins_.write(V2Profile::serial_data, false) &&
      pins_.output(V2Profile::serial_clock) && pins_.output(V2Profile::serial_data);
  }
  bool pinMode(std::uint8_t gpio, PinMode mode) override {
    return held_ && mode == PinMode::Output && V2Profile::may_drive(gpio) && pins_.output(gpio);
  }
  bool writePin(std::uint8_t gpio, bool high) override {
    return held_ && V2Profile::may_drive(gpio) && pins_.write(gpio, high);
  }
  bool setWordBits(std::uint8_t bits) override {
    if (!held_ || (bits != 8 && bits != 16)) return false;
    bits_ = bits; return true;
  }
  bool transferWord(std::uint16_t raw) override {
    if (!held_ || !byte(static_cast<std::uint8_t>(raw))) return false;
    return bits_ == 8 || byte(static_cast<std::uint8_t>(raw >> 8));
  }
  void delayMs(std::uint16_t ms) override { pins_.delayMs(ms); }
  void service() override { pins_.service(); }
private:
  Pins& pins_;
  bool held_ = false;
  std::uint8_t bits_ = 8;
  std::uint32_t half_period_us_ = 1;
  bool byte(std::uint8_t value) {
    for (int bit = 7; bit >= 0; --bit) {
      if (!pins_.write(V2Profile::serial_data, ((value >> bit) & 1) != 0)) return false;
      pins_.delayUs(half_period_us_);
      if (!pins_.write(V2Profile::serial_clock, true)) return false;
      pins_.delayUs(half_period_us_);
      if (!pins_.write(V2Profile::serial_clock, false)) return false;
    }
    return true;
  }
};
} // namespace mpsm
