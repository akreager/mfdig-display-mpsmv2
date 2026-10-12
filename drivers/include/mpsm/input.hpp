#pragma once
#include <cstdint>

namespace mpsm {
// Equivalent to stock 30-sample +/-21 phase score; direction is firmware-relative.
constexpr std::int8_t classifyEncoderVotes(std::uint8_t high_votes) {
  return high_votes > 30 ? 0 : high_votes >= 26 ? 1 : high_votes <= 4 ? -1 : 0;
}
enum ButtonEvent : std::uint8_t { NoButtonEvent = 0, Pressed = 1, Released = 2, Click = 4, LongPress = 8 };

// Reusable policy, not the vendor UI state machine. Feed GPIO0 HIGH=released.
// Unsigned deltas handle millis rollover. Low at startup is not a synthetic click.
class ButtonDebouncer {
public:
  explicit ButtonDebouncer(std::uint16_t debounce_ms = 20, std::uint16_t hold_ms = 1500)
    : debounce_ms_(debounce_ms), hold_ms_(hold_ms) {}
  void reset(bool high, std::uint32_t now) {
    stable_high_ = raw_high_ = high; changed_at_ = pressed_at_ = now;
    initialized_ = true; long_sent_ = false; armed_ = high;
  }
  std::uint8_t update(bool high, std::uint32_t now) {
    if (!initialized_) { reset(high, now); return NoButtonEvent; }
    if (high != raw_high_) { raw_high_ = high; changed_at_ = now; }
    std::uint8_t events = NoButtonEvent;
    if (stable_high_ != raw_high_ && std::uint32_t(now - changed_at_) >= debounce_ms_) {
      stable_high_ = raw_high_;
      if (!stable_high_) {
        pressed_at_ = now; long_sent_ = false;
        if (armed_) events |= Pressed;
      } else {
        if (armed_) {
          events |= Released;
          // A sparse poll after the hold deadline must not misclassify as click.
          if (!long_sent_ && std::uint32_t(now - pressed_at_) >= hold_ms_) events |= LongPress;
          else if (!long_sent_) events |= Click;
        }
        armed_ = true;
      }
    }
    if (!stable_high_ && raw_high_ == false && armed_ && !long_sent_ &&
        std::uint32_t(now - pressed_at_) >= hold_ms_) {
      long_sent_ = true; events |= LongPress;
    }
    return events;
  }
private:
  std::uint16_t debounce_ms_, hold_ms_;
  std::uint32_t changed_at_ = 0, pressed_at_ = 0;
  bool initialized_ = false, stable_high_ = true, raw_high_ = true, long_sent_ = false, armed_ = true;
};
} // namespace mpsm
