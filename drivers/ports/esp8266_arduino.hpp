#pragma once
#if !defined(ARDUINO_ARCH_ESP8266)
#error "This port is only for the ESP8266 Arduino core; do not use it on ESP32 or a programmer."
#endif
#include <Arduino.h>
#include <SPI.h>
#include "mpsm/display.hpp"
#include "mpsm/input.hpp"
#include "mpsm/hspi_words.hpp"
#include "mpsm/quadrature.hpp"
#include "mpsm/uart.hpp"

namespace mpsm {
// Runtime ESP8266 HSPI only. Modern Arduino core required for attachInterruptArg.
// GPIO6..11, SPI0, flash status and flash programming APIs are never accessed.
class Esp8266DisplayIo final : public DisplayIo {
public:
  Esp8266DisplayIo() = default;
  Esp8266DisplayIo(const Esp8266DisplayIo&) = delete;
  Esp8266DisplayIo& operator=(const Esp8266DisplayIo&) = delete;
  bool claim() override {
    const auto saved = lockInterrupts();
    const bool success = owner() == nullptr;
    if (success) { claimed_ = true; owner() = this; }
    restoreInterrupts(saved);
    return success;
  }
  void release() override {
    const auto saved = lockInterrupts();
    if (owner() == this) owner() = nullptr;
    claimed_ = false; restoreInterrupts(saved);
  }
  bool configureSpi(std::uint32_t hz) override {
    if (!claimed_ || hz == 0 || hz > V2Profile::stock_spi_hz) return false;
    // Do not call SPI.begin(): GPIO12 is the LCD acceptance strobe, not MISO.
    // Check that HSPI is idle before mux/register changes; flash SPI0 is separate.
    if (!words_.setBits(8)) return false;
    ::pinMode(V2Profile::serial_clock, SPECIAL);
    ::pinMode(V2Profile::serial_data, SPECIAL);
    reg(0x60000108) = 0; // HSPI CTRL, as in stock begin; byte bit-order flags clear
    reg(0x6000010c) = 0; // HSPI CTRL1
    SPI.setBitOrder(MSBFIRST);
    SPI.setDataMode(SPI_MODE0); // explicit conservative mode; stock CPHA=0
    SPI.setFrequency(hz);
    return words_.configureStockUser();
  }
  bool pinMode(std::uint8_t gpio, PinMode mode) override {
    if (!claimed_ || !V2Profile::may_drive(gpio) || mode != PinMode::Output) return false;
    ::pinMode(gpio, OUTPUT); return true;
  }
  bool writePin(std::uint8_t gpio, bool high) override {
    if (!claimed_ || !V2Profile::may_drive(gpio)) return false;
    // Atomic GPIO set/clear, no read-modify-write of unrelated output bits.
    asm volatile("memw" ::: "memory");
    reg(high ? 0x60000304 : 0x60000308) = std::uint32_t(1) << gpio;
    asm volatile("memw" ::: "memory");
    return true;
  }
  bool setWordBits(std::uint8_t bits) override {
    return claimed_ && words_.setBits(bits);
  }
  bool transferWord(std::uint16_t value) override {
    return claimed_ && words_.transfer(value);
  }
  void delayMs(std::uint16_t ms) override { ::delay(ms); }
  void service() override { ::yield(); }
private:
  static Esp8266DisplayIo*& owner() { static Esp8266DisplayIo* active = nullptr; return active; }
  volatile bool claimed_ = false;
  struct RegisterAccess {
    std::uint32_t read(std::uint8_t offset) { fence(); return reg(0x60000100u + offset); }
    void write(std::uint8_t offset, std::uint32_t value) {
      fence(); reg(0x60000100u + offset) = value; fence();
    }
    std::uint32_t micros() { return ::micros(); }
    void fence() { asm volatile("memw" ::: "memory"); }
  } access_;
  HspiWords<RegisterAccess> words_{access_};
  static volatile std::uint32_t& reg(std::uintptr_t addr) {
    return *reinterpret_cast<volatile std::uint32_t*>(addr);
  }
  static std::uint32_t lockInterrupts() {
    std::uint32_t saved; asm volatile("rsil %0, 15" : "=a"(saved) :: "memory"); return saved;
  }
  static void restoreInterrupts(std::uint32_t saved) {
    asm volatile("wsr %0, ps; rsync" :: "a"(saved) : "memory");
  }
};

struct InputEvents { std::int16_t rotation; std::uint8_t button; bool rotation_overflow; };
class Esp8266Inputs {
public:
  Esp8266Inputs() = default;
  Esp8266Inputs(const Esp8266Inputs&) = delete;
  Esp8266Inputs& operator=(const Esp8266Inputs&) = delete;
  // Must live until end(); no hardware operations in constructor/destructor.
  bool begin() {
    if (started_) return false;
    const auto saved = lockInterrupts();
    if (owner() != nullptr) { restoreInterrupts(saved); return false; }
    owner() = this;
    restoreInterrupts(saved);
    ::pinMode(V2Profile::encoder_phase, INPUT_PULLUP);
    ::pinMode(V2Profile::encoder_interrupt, INPUT_PULLUP);
    ::pinMode(V2Profile::button, INPUT_PULLUP);
    button_.reset((gpioInput() & 1u) != 0, ::millis());
    pending_ = 0; overflow_ = false;
    decoder_.reset((gpioInput()>>4)&3u);
    ::attachInterruptArg(V2Profile::encoder_phase, encoderIsr, this, CHANGE);
    ::attachInterruptArg(V2Profile::encoder_interrupt, encoderIsr, this, CHANGE);
    started_ = true; return true;
  }
  void end() {
    const auto saved = lockInterrupts();
    if (started_ && owner() == this) {
      ::detachInterrupt(V2Profile::encoder_phase);::detachInterrupt(V2Profile::encoder_interrupt);owner()=nullptr;
    }
    started_ = false;
    restoreInterrupts(saved);
  }
  InputEvents poll() {
    if (!started_) return {0, NoButtonEvent, false};
    std::uint32_t saved; asm volatile("rsil %0, 15" : "=a"(saved) :: "memory");
    const auto rotation = pending_; const bool overflow = overflow_;
    pending_ = 0; overflow_ = false;
    asm volatile("wsr %0, ps; rsync" :: "a"(saved) : "memory");
    return {rotation, button_.update((gpioInput() & 1u) != 0, ::millis()), overflow};
  }
private:
  static Esp8266Inputs*& owner() { static Esp8266Inputs* active = nullptr; return active; }
  static std::uint32_t lockInterrupts() {
    std::uint32_t saved; asm volatile("rsil %0, 15" : "=a"(saved) :: "memory"); return saved;
  }
  static void restoreInterrupts(std::uint32_t saved) {
    asm volatile("wsr %0, ps; rsync" :: "a"(saved) : "memory");
  }
  bool started_ = false;
  volatile std::int16_t pending_ = 0;
  volatile bool overflow_ = false;
  ButtonDebouncer button_;
  QuadratureDecoder decoder_;
  static inline __attribute__((always_inline)) std::uint32_t gpioInput() {
    asm volatile("memw" ::: "memory");
    return *reinterpret_cast<volatile std::uint32_t*>(0x60000318);
  }
  static void IRAM_ATTR encoderIsr(void* context) {
    auto* self = static_cast<Esp8266Inputs*>(context);
    const int delta=V2Profile::encoder_direction*self->decoder_.edge((gpioInput()>>4)&3u);
    if(!delta)return;
    const int next = self->pending_ + delta;
    if (next > 32767 || next < -32768) self->overflow_ = true;
    else self->pending_ = static_cast<std::int16_t>(next);
  }
};

// Optional Pins implementation for BitBangDisplayIo. No SPI peripheral setup.
class Esp8266BitBangPins {
public:
  bool output(std::uint8_t gpio) {
    if (!allowed(gpio)) return false;
    ::pinMode(gpio, OUTPUT); return true;
  }
  bool write(std::uint8_t gpio, bool high) {
    if (!allowed(gpio)) return false;
    asm volatile("memw" ::: "memory");
    *reinterpret_cast<volatile std::uint32_t*>(high ? 0x60000304 : 0x60000308) = std::uint32_t(1) << gpio;
    asm volatile("memw" ::: "memory");
    return true;
  }
  void delayUs(std::uint32_t us) { ::delayMicroseconds(us); }
  void delayMs(std::uint16_t ms) { ::delay(ms); }
  void service() { ::yield(); }
private:
  static bool allowed(std::uint8_t gpio) {
    return V2Profile::may_drive(gpio) || gpio == V2Profile::serial_data || gpio == V2Profile::serial_clock;
  }
};

class Esp8266UartIo final : public UartIo {
public:
  bool begin(std::uint32_t baud) override {
    if (baud != V2Profile::uart_baud) return false;
    Serial.begin(baud, SERIAL_8N1, SERIAL_FULL, V2Profile::uart_tx);
    Serial.setDebugOutput(false); // don't mix SDK debug messages into printer protocol
    return true;
  }
  std::size_t write(const std::uint8_t* bytes, std::size_t count) override { return Serial.write(bytes, count); }
  int read() override { return Serial.available() ? Serial.read() : -1; }
};
} // namespace mpsm
