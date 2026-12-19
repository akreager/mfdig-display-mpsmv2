#pragma once
// Native renderer for the HW1.5 panel: no framebuffer. A layout pass turns a
// View into fitted text and boxes; the painter composes one scanline per call
// and writes only the pixels that differ from what is on the glass.
#include "text.hpp"
#include "view.hpp"

namespace mfdig::panel {

constexpr unsigned Width = 854, Height = 480;
constexpr unsigned SafeLeft = 26, SafeRight = 828, SafeTop = 15, SafeBottom = 465;

constexpr std::uint16_t rgb565(unsigned r, unsigned g, unsigned b) {
    return std::uint16_t(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
namespace color {
constexpr std::uint16_t Background = rgb565(0x20, 0x28, 0x38), Tile = rgb565(0x33, 0x40, 0x55),
                        Accent = rgb565(0xB8, 0x60, 0xFF), Ink = rgb565(0xF5, 0xF5, 0xFF),
                        Secondary = rgb565(0xC1, 0xCA, 0xDF), Warning = rgb565(0xFF, 0xBC, 0x55),
                        Fault = rgb565(0xFF, 0x71, 0x60), Outline = rgb565(0x51, 0x61, 0x7D),
                        Focus = rgb565(0x42, 0x2F, 0x5B), FaultBand = rgb565(0x41, 0x2B, 0x39),
                        Disabled = rgb565(0x96, 0xA5, 0xBE), Grid = rgb565(0x39, 0x46, 0x5D),
                        GridOverFill = rgb565(0x4B, 0x5B, 0x75), Fill = rgb565(0x45, 0x44, 0x6C),
                        FaultFill = rgb565(0x4F, 0x46, 0x56), DimLine = rgb565(0x7D, 0x8A, 0xA3),
                        DimFill = rgb565(0x3B, 0x47, 0x60);
}
std::uint16_t inkColor(Ink ink);

enum class ItemKind : std::uint8_t { Fill, Frame, Text, Chart, Logo };
struct Item {
    ItemKind kind;
    std::int16_t x0, y0, x1, y1;  // bounding box [x0, x1) x [y0, y1)
    std::uint16_t color;
    const char* s;  // text, pointing into the view or a constant
    Fit fit;
    Face face;
    std::int16_t baseline;
    std::uint8_t extra;  // frame thickness or tile index
};
constexpr unsigned MaxItems = 96;
struct Layout {
    Item item[MaxItems];
    std::uint8_t count = 0;
    bool overflow = false;
};

void layout(const View& v, Layout& out);
void raster(const View& v, const Layout& l, unsigned y, std::uint16_t* row);

class Sink {
public:
    virtual bool write(unsigned x, unsigned y, unsigned count, const std::uint16_t* pixels) = 0;

protected:
    ~Sink() = default;
};

class Renderer {
public:
    // At most one scanline per call. True when the desired view is fully on the glass.
    bool paint(Sink& sink, const View& desired);
    bool hasFrame() const { return initialized_; }
    bool busy() const { return active_; }
    void invalidate() { initialized_ = active_ = false; }

private:
    View previous_, target_;
    Layout before_, after_;
    std::uint16_t row_[Width], old_[Width];
    std::uint16_t y_ = 0;
    bool initialized_ = false, active_ = false;
    bool band_[5] = {};
};
}  // namespace mfdig::panel
