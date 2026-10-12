// Main-loop operation ownership, including early returns/nested scopes. MIT.
#pragma once
namespace mpsm {
class ScopedBusy {
public:
  explicit ScopedBusy(bool& flag) : flag_(flag), previous_(flag) { flag_ = true; }
  ~ScopedBusy() { flag_ = previous_; }
  ScopedBusy(const ScopedBusy&) = delete;
  ScopedBusy& operator=(const ScopedBusy&) = delete;
private:
  bool& flag_;
  bool previous_;
};
template <typename T> class ScopedValue {
public:
  ScopedValue(T& value, T replacement) : value_(value), previous_(value) { value_ = replacement; }
  ~ScopedValue() { value_ = previous_; }
  ScopedValue(const ScopedValue&) = delete;
  ScopedValue& operator=(const ScopedValue&) = delete;
private:
  T& value_;
  T previous_;
};
}
