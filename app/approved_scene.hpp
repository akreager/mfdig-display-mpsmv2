#pragma once
#include <cstddef>
#include <cstdint>
#include "approved_icons.hpp"
#include "mpsm/display.hpp"

namespace mpsm_ui {
enum class Theme : std::uint8_t { Light, Dark };
enum class TileStyle : std::uint8_t { Normal, Focus, Disabled, Warning };
enum class TileLayout : std::uint8_t { Text, Carousel, Character, Preview32, Header, Footer, Number, Confirmation, Blank };
// Retain semantic descriptions, NOT framebuffer pixels. A band transaction is
// immutable until finished; newer input replaces the next desired band, never
// queues another frame. All content fits the physical 3% safe inset.
struct SceneTile {
  // One bounded payload: text or packed monochrome bitmap, never RGB pixels.
  char lines[2][64]{};
  Icon icon = Icon::None;
  TileStyle style = TileStyle::Normal;
  Theme theme = Theme::Dark;
  bool focused = false;
  TileLayout layout = TileLayout::Text;
  bool printPage=false;
  std::uint8_t page=0,pages=1;
  bool same(const SceneTile& other) const;
  void label(const char* text);
  void carousel(const char* left,const char* current,const char* right);
  void preview(const std::uint8_t (&bits)[128]);
  void header(const char* title,const char* status,Icon symbol,unsigned current,unsigned total,const char* subtitle="");
  void footer(const char* hot,const char* bed,const char* filament);
  void number(const char* value,const char* unit,const char* hint,unsigned mode);
  const std::uint8_t* previewData()const{return reinterpret_cast<const std::uint8_t*>(lines);}
};
// Keep existing semantic indices:7 is the fourth menu row,5 remains footer.
struct ApprovedScene { SceneTile tiles[8]; std::uint16_t pageKey=0; };
class SpanSink {
public:
  virtual ~SpanSink() = default;
  virtual bool write(unsigned x, unsigned y, unsigned count, const std::uint16_t* pixels) = 0;
};
class PanelSpanSink final : public SpanSink {
public:
  explicit PanelSpanSink(mpsm::Display& display) : display_(display) {}
  bool write(unsigned x, unsigned y, unsigned count, const std::uint16_t* pixels) override {
    return display_.writePixels({std::uint16_t(x), std::uint16_t(y), std::uint16_t(count), 1}, pixels, count);
  }
private:
  mpsm::Display& display_;
};
class SceneRenderer {
public:
  static constexpr unsigned Width = 854, Height = 480;
  static constexpr unsigned SafeX = 26, SafeY = 15, SafeWidth = 802, SafeHeight = 450;
  // One composed scanline per cooperative call, at most 854 changed pixels.
  bool paint(SpanSink& sink, const ApprovedScene& desired, unsigned focus = 2);
  void invalidate(); // required after another painter/reinitialization uses GRAM
  void backgroundPainted(Theme theme); // only after a successful full-panel solid fill
  static void raster(const SceneTile& tile, unsigned band, unsigned y,
                     const std::uint8_t* icon, std::uint16_t (&pixels)[Width]);
  static unsigned firstRow(unsigned band,bool print=false);
  static unsigned lastRow(unsigned band,bool print=false);
private:
  SceneTile displayed_[8]{}, transaction_{};
  bool known_[8]{}, active_ = false, repairLine_ = false,printPage_=false,focusOnly_=false,confirmationOnly_=false;
  std::uint8_t oldConfirmation_=0,confirmationStage_=0;
  std::uint8_t eraseMask_=0;
  bool pageKnown_=false,erasing_=false,transactionErasing_=false;
  std::uint16_t pageKey_=0;
  unsigned band_ = 0, y_ = 0, cursor_ = 0, focusBurst_ = 0;
  alignas(4) std::uint16_t previous_[Width]{}, next_[Width]{};
  std::uint8_t oldIcon_[128]{}, newIcon_[128]{};
};
static_assert(sizeof(SceneRenderer) < 5120, "Native renderer remains two scanlines plus bounded semantic tiles");
}
