#pragma once
#include "demo.hpp"
#include "../approved_scene.hpp"

namespace mfdig {
class Renderer {
    // Finish one immutable snapshot even if newer input arrives mid-paint.
    Screen previous, target;
    uint16_t row[854], old[854];
    unsigned y = 0;
    bool initialized = false;
    static void raster(const Screen& s, unsigned y, uint16_t* pixels);
public:
    bool hasFrame() const { return initialized; }
    // At most one scanline per poll. True when the requested revision is visible.
    bool paint(mpsm_ui::SpanSink& sink, const Screen& desired);
};
}
