#pragma once
#include <cstdint>
#include "mpsm/display.hpp"

namespace mpsm_ui {
enum class RowStyle : std::uint8_t { Normal, Selected, Disabled, Warning, Title };
// Shared fixed glyphs for the native composed renderer; no system fonts/heap.
std::uint8_t fontColumn(char character, unsigned column);

// Fifteen 30-pixel rows, no framebuffer. clear()/row() return I/O success.
// UiController schedules one row per paint() call; do not batch rows here.
// Initial clear may block, but it is separate from all incremental row writes.
class Painter {
public:
  virtual ~Painter() = default;
  virtual bool clear() = 0;
  virtual bool row(std::uint8_t index, const char* text, RowStyle style) = 0;
};

class DisplayPainter final : public Painter {
public:
  explicit DisplayPainter(mpsm::Display& display) : display_(display) {}
  bool clear() override;
  bool row(std::uint8_t index, const char* text, RowStyle style) override;
  // All drawing clips to the logical 854x480 panel; signed coordinates are safe.
  bool fill(int x, int y, int width, int height, std::uint16_t color);
  bool text(int x, int y, const char* text, std::uint16_t foreground,
            std::uint16_t background, unsigned scale = 2);
private:
  mpsm::Display& display_;
  alignas(4) std::uint16_t span_[854]{};
};
} // namespace mpsm_ui
