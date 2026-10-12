#pragma once
#include "board_profile.hpp"
#include <cstddef>
#include <cstdint>

namespace mpsm {
// Offline, allocation-free framing. No command dispatch or automatic UART changes.
// Limits are safe capacities inferred from the stock 0x50-byte parser structure,
// NOT enforced limits in the vendor firmware (which has unchecked writes).
struct LegacyFrame {
  static constexpr std::size_t max_key = 9;
  static constexpr std::size_t max_value = 63;
  char key[max_key + 1]{};
  char value[max_value + 1]{};
  std::uint8_t key_size = 0, value_size = 0;
};

enum class LegacyByteEvent { None, PlainByte, Frame, Malformed, Overflow };

class LegacyCodec {
public:
  // Literal 4020d6b4, loaded at startup 4020e183; upstream Marlin's 500000
  // default does not describe this verified ESP image.
  static constexpr std::uint32_t stock_baud = 512000;
  static constexpr std::size_t max_wire_frame = LegacyFrame::max_key + LegacyFrame::max_value + 3;
  const LegacyFrame& frame() const { return frame_; }
  void reset() { state_ = State::Idle; frame_ = LegacyFrame{}; }

  // Low-bit bytes are a separate plain-text/Wi-Fi channel. They do not change
  // the high-bit parser state. Caller owns delivery of the original plain byte.
  LegacyByteEvent feed(std::uint8_t wire) {
    if (!(wire & 0x80u)) return LegacyByteEvent::PlainByte;
    const char c = static_cast<char>(wire & 0x7fu);
    if (c == '{') {
      reset(); state_ = State::Key; return LegacyByteEvent::None;
    }
    if (c == ':') {
      if (state_ == State::Key && frame_.key_size) {
        state_ = State::Value; return LegacyByteEvent::None;
      }
      return reject(LegacyByteEvent::Malformed);
    }
    // Stock dispatches on comma OR closing brace, then waits for a new '{'.
    if (c == ',' || c == '}') {
      if (state_ == State::Value) {
        state_ = State::Complete; return LegacyByteEvent::Frame;
      }
      if (state_ == State::Key) return reject(LegacyByteEvent::Malformed);
      return LegacyByteEvent::None;
    }
    if (c < 0x20 || c > 0x7e) return reject(LegacyByteEvent::Malformed);
    if (state_ == State::Key) {
      if (frame_.key_size == LegacyFrame::max_key) return reject(LegacyByteEvent::Overflow);
      frame_.key[frame_.key_size++] = c;
      frame_.key[frame_.key_size] = '\0';
    }
    else if (state_ == State::Value) {
      if (frame_.value_size == LegacyFrame::max_value) return reject(LegacyByteEvent::Overflow);
      frame_.value[frame_.value_size++] = c;
      frame_.value[frame_.value_size] = '\0';
    }
    return LegacyByteEvent::None;
  }

  // Validate the entire request before changing output; no truncation.
  // Returns zero on invalid input/capacity. Encoding alone never sends anything.
  static std::size_t encodeAscii(const char* text, std::size_t size,
                                 std::uint8_t* out, std::size_t capacity) {
    if (!text || !out || !size || size > capacity) return 0;
    for (std::size_t i = 0; i < size; ++i) {
      const auto c = static_cast<std::uint8_t>(text[i]);
      if (c < 0x20 || c > 0x7e) return 0;
    }
    for (std::size_t i = 0; i < size; ++i) out[i] = static_cast<std::uint8_t>(text[i]) | 0x80u;
    return size;
  }
  static std::size_t encodeFrame(const char* key, std::size_t key_size,
                                 const char* value, std::size_t value_size,
                                 std::uint8_t* out, std::size_t capacity) {
    const auto size = key_size + value_size + 3;
    if (!key || !key_size || key_size > LegacyFrame::max_key ||
        value_size > LegacyFrame::max_value || (!value && value_size) || !out ||
        capacity < size || !validField(key, key_size) || !validField(value, value_size)) return 0;
    char text[max_wire_frame];
    text[0] = '{';
    for (std::size_t i = 0; i < key_size; ++i) text[1 + i] = key[i];
    text[key_size + 1] = ':';
    for (std::size_t i = 0; i < value_size; ++i) text[key_size + 2 + i] = value[i];
    text[size - 1] = '}';
    return encodeAscii(text, size, out, capacity);
  }

private:
  enum class State { Idle, Key, Value, Complete };
  State state_ = State::Idle;
  LegacyFrame frame_{};
  LegacyByteEvent reject(LegacyByteEvent event) { reset(); return event; }
  static bool validField(const char* text, std::size_t size) {
    for (std::size_t i = 0; i < size; ++i) {
      const auto c = static_cast<std::uint8_t>(text[i]);
      if (c < 0x20 || c > 0x7e || c == '{' || c == '}' || c == ':' || c == ',') return false;
    }
    return true;
  }
};

class UartIo {
public:
  virtual ~UartIo() = default;
  virtual bool begin(std::uint32_t baud) = 0; // UART0, GPIO1 TX / GPIO3 RX, 8N1; no swap
  virtual std::size_t write(const std::uint8_t* bytes, std::size_t count) = 0;
  virtual int read() = 0; // -1 if no byte available
};
// Transport ONLY. No heater/motion/file commands, retries, reconnect replay or boot requests.
class PrinterUart {
public:
  explicit PrinterUart(UartIo& io) : io_(io) {}
  bool begin() { return ready_ = io_.begin(V2Profile::uart_baud); }
  bool writeRaw(const std::uint8_t* bytes, std::size_t count) {
    if (!ready_ || (count && bytes == nullptr)) return false;
    if (!count) return true;
    if (io_.write(bytes, count) != count) { ready_ = false; return false; }
    return true;
  }
  // Stock output sets bit7 on protocol ASCII; don't use this on an ordinary G-code UART.
  bool writeLegacyAscii(const char* text, std::size_t count) {
    if (!ready_ || text == nullptr || count == 0 || count > 127) return false;
    std::uint8_t encoded[127];
    if (!LegacyCodec::encodeAscii(text, count, encoded, sizeof(encoded))) return false;
    return writeRaw(encoded, count); // never retries a partially accepted buffer
  }
  bool writeLegacyFrame(const char* key, std::size_t key_size,
                        const char* value, std::size_t value_size) {
    if (!ready_) return false;
    std::uint8_t encoded[LegacyCodec::max_wire_frame];
    const auto count = LegacyCodec::encodeFrame(key, key_size, value, value_size, encoded, sizeof(encoded));
    return count && writeRaw(encoded, count);
  }
  bool ready() const { return ready_; }
  int readRaw() { return ready_ ? io_.read() : -1; }
private:
  UartIo& io_; bool ready_ = false;
};
} // namespace mpsm
