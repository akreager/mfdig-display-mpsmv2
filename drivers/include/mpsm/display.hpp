#pragma once
#include "board_profile.hpp"
#include "io.hpp"
#include "stock_init.hpp"
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace mpsm {
struct Rect { std::uint16_t x, y, width, height; };

// Specimen-specific indexed-register panel; no invented controller identity.
// No framebuffer, Wi-Fi, printer commands or hidden initialization in constructor.
class Display {
public:
  explicit Display(DisplayIo& io) : io_(io) {}
  Display(const Display&) = delete;
  Display& operator=(const Display&) = delete;
  bool ready() const { return ready_; }

  bool begin(std::uint32_t hz = V2Profile::conservative_spi_hz) {
    if (hz == 0 || hz > V2Profile::stock_spi_hz) return false;
    Lease lease(io_);
    if (!lease.valid()) return false;
    ready_ = false;
    if (!io_.configureSpi(hz)) return fault();
    for (auto gpio : {V2Profile::pixel_strobe, V2Profile::register_select, V2Profile::panel_reset}) {
      if (!io_.writePin(gpio, true) || !io_.pinMode(gpio, PinMode::Output)) return fault();
    }
    if (!io_.setWordBits(8) || !io_.writePin(V2Profile::panel_reset, false)) return fault();
    io_.delayMs(100);
    if (!io_.writePin(V2Profile::panel_reset, true)) return fault();
    io_.delayMs(100);
    for (const auto& step : stock_init) {
      bool ok = true;
      if (step.kind == InitKind::Pair) {
        const std::uint8_t bytes[] = {step.first, step.second};
        ok = frame(bytes, sizeof(bytes));
      } else if (step.kind == InitKind::Command) {
        ok = commandUnlocked(step.first);
      } else {
        io_.delayMs(step.delay);
      }
      if (!ok) return fault();
    }
    // Stock init ends display-OFF (28). Explicit setEnabled(true) is separate.
    ready_ = true;
    return true;
  }

  bool setEnabled(bool enabled) {
    if (!ready_) return false;
    Lease lease(io_); if (!lease.valid()) return false;
    if (!commandUnlocked(enabled ? 0x29 : 0x28)) return fault();
    if (!enabled) io_.delayMs(100);
    return true;
  }

  bool fill(Rect rect, std::uint16_t rgb565) {
    if (!ready_ || !valid(rect)) return false;
    Lease lease(io_); if (!lease.valid()) return false;
    if (!window(rect) || !io_.setWordBits(16) || !pixel(rgb565)) return fault();
    const std::size_t count = area(rect);
    for (std::size_t i = 1; i < count; ++i) {
      // HC164 outputs retain the color; don't shift it again for a solid fill.
      if (!strobe()) return fault();
      if ((i & 1023u) == 0) io_.service();
    }
    if (!io_.setWordBits(8)) return fault();
    return true;
  }

  bool writePixels(Rect rect, const std::uint16_t* rgb565, std::size_t count) {
    if (!ready_ || !valid(rect) || rgb565 == nullptr || count != area(rect)) return false;
    return writeSpan(rect, count, [rgb565](std::size_t i) { return rgb565[i]; });
  }

  // Stock assets are little-endian RGB565 (4020eb50: l16ui, no swap).
  // Accept unaligned byte buffers without aliasing/alignment-dependent casts.
  // RAM-readable buffers only: this method does not perform flash/asset I/O.
  bool writePixelsLE(Rect rect, const std::uint8_t* bytes, std::size_t byteCount) {
    if (!ready_ || !valid(rect) || bytes == nullptr || byteCount != area(rect) * 2) return false;
    return writeSpan(rect, area(rect), [bytes](std::size_t i) {
      return static_cast<std::uint16_t>(bytes[i * 2] | (std::uint16_t(bytes[i * 2 + 1]) << 8));
    });
  }

  // Narrow raw register access for experiments, not a backlight/rotation guess.
  bool writeRegister(std::uint8_t command, std::uint8_t index, std::uint8_t value) {
    if (!ready_) return false;
    Lease lease(io_); if (!lease.valid()) return false;
    if (!registerUnlocked(command, index, value)) return fault();
    return true;
  }

  static constexpr std::uint16_t rgb565(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    return static_cast<std::uint16_t>(((r & 0xf8u) << 8) | ((g & 0xfcu) << 3) | (b >> 3));
  }

private:
  template <typename PixelAt>
  bool writeSpan(Rect rect, std::size_t count, PixelAt pixelAt) {
    Lease lease(io_); if (!lease.valid()) return false;
    if (!window(rect) || !io_.setWordBits(16)) return fault();
    std::uint16_t previous=0;
    for (std::size_t i = 0; i < count; ++i) {
      const std::uint16_t color=pixelAt(i);
      // HC164 retains the previous color. Same-color pixels still get their
      // acceptance strobes, but don't start another HSPI transfer.
      if (!(i&&color==previous?strobe():pixel(color))) return fault();
      previous=color;
      if ((i & 1023u) == 1023u) io_.service();
    }
    if (!io_.setWordBits(8)) return fault();
    return true;
  }

  class Lease {
  public:
    explicit Lease(DisplayIo& io) : io_(io), held_(io.claim()) {}
    ~Lease() { if (held_) io_.release(); }
    bool valid() const { return held_; }
    Lease(const Lease&) = delete;
    Lease& operator=(const Lease&) = delete;
  private:
    DisplayIo& io_; bool held_;
  };
  DisplayIo& io_;
  bool ready_ = false;
  static bool valid(Rect r) {
    return r.width != 0 && r.height != 0 && r.x < V2Profile::width && r.y < V2Profile::height &&
      r.width <= V2Profile::width - r.x && r.height <= V2Profile::height - r.y;
  }
  static std::size_t area(Rect r) { return std::size_t(r.width) * r.height; }
  bool fault() {
    ready_ = false; // explicit begin() required; never replay a partial operation
    io_.writePin(V2Profile::register_select, true);
    io_.writePin(V2Profile::pixel_strobe, true);
    io_.setWordBits(8);
    return false;
  }
  bool frame(const std::uint8_t* bytes, std::size_t size) {
    if (!io_.writePin(V2Profile::register_select, false)) return false;
    for (std::size_t i = 0; i < size; ++i) if (!io_.transferWord(bytes[i])) return false;
    return io_.writePin(V2Profile::register_select, true);
  }
  bool commandUnlocked(std::uint8_t cmd) {
    const std::uint8_t bytes[] = {0x20, cmd, 0, 0};
    return frame(bytes, sizeof(bytes));
  }
  bool registerUnlocked(std::uint8_t cmd, std::uint8_t index, std::uint8_t value) {
    const std::uint8_t bytes[] = {0x20, cmd, 0, index, 0x40, value};
    return frame(bytes, sizeof(bytes));
  }
  bool window(Rect r) {
    const std::uint16_t x1 = r.x + r.width - 1, y1 = r.y + r.height - 1;
    const std::uint16_t coordinates[] = {r.x, x1, r.y, y1};
    for (std::uint8_t i = 0; i < 4; ++i) {
      const std::uint8_t command = i < 2 ? 0x2a : 0x2b;
      const std::uint8_t index = (i & 1u) * 2;
      if (!registerUnlocked(command, index, coordinates[i] >> 8) ||
          !registerUnlocked(command, index + 1, coordinates[i] & 0xffu)) return false;
    }
    return commandUnlocked(0x2c);
  }
  bool strobe() {
    return io_.writePin(V2Profile::pixel_strobe, false) && io_.writePin(V2Profile::pixel_strobe, true);
  }
  bool pixel(std::uint16_t raw) { return io_.transferWord(raw) && strobe(); }
};
} // namespace mpsm
