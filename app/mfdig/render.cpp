#include "render.hpp"
#include "../native_text.hpp"
#include <cstdio>

namespace mfdig {
using namespace mpsm_ui;
using namespace mpsm_ui::native_text;
using mpsm::Display;

constexpr auto bg = Display::rgb565(32, 40, 56);
constexpr auto card = Display::rgb565(51, 64, 85);
constexpr auto ink = Display::rgb565(245, 245, 255);
constexpr auto muted = Display::rgb565(193, 202, 223);
constexpr auto violet = Display::rgb565(184, 96, 255);
constexpr auto amber = Display::rgb565(255, 188, 85);
constexpr auto coral = Display::rgb565(255, 113, 96);

void Renderer::raster(const Screen& s, unsigned y, uint16_t* p) {
    std::fill_n(p, 854, bg);
    const auto& j = s.job;
    const bool fault = j.state == State::Fault;
    const bool lit = j.state == State::Capturing || j.state == State::Paused;
    const auto accent = fault ? coral : j.state == State::Paused ? amber : violet;
    char buf[40];
    if (y < 80) {
        // Fiche grid with one exposed frame.
        if (y >= 25 && y < 61 && (y - 25) % 13 < 10)
            for (int i = 0; i < 3; ++i)
                std::fill_n(p + 28 + i*13, 10, i == 2 && y < 38 ? ink : violet);
        text(p,y,"MFDIG / DEMO",82,55,NativeFont::Small,ink,bg,390);
        const bool stale = s.source == Source::Stale;
        const char* source = stale ? "STALE  /  UART SIM" :
            s.source == Source::Simulated ? "UART SIM" : "LOCAL SIM";
        text(p,y,source,826-width(source,NativeFont::Small),55,NativeFont::Small,
             stale ? amber : muted,bg,828);
        if (y == 76) std::fill_n(p+26,802,card);
    } else if (y < 152) {
        const char* states[] = {"IDLE","CAPTURING","PAUSED","COMPLETE","SIMULATED FAULT"};
        text(p,y,states[int(j.state)],26,132,NativeFont::Heading,accent,bg,630);
        std::snprintf(buf,sizeof(buf),"%u%%",j.percent());
        text(p,y,buf,826-width(buf,NativeFont::Heading),132,NativeFont::Heading,ink,bg,828);
    } else if (y < 182) {
        if (y >= 154 && y < 174) {
            std::fill_n(p+26,802,card);
            std::fill_n(p+26,802*j.done/j.total,accent);
        }
    } else if (y < 240) {
        std::snprintf(buf,sizeof(buf),"Fiche  %s",j.fiche);
        unsigned scale = width(buf,NativeFont::Small) > 420 ? 1 : 2;
        text(p,y,buf,26,218,NativeFont::Small,ink,bg,450,scale);
        std::snprintf(buf,sizeof(buf),"%u / %u tiles",j.done,j.total);
        text(p,y,buf,826-width(buf,NativeFont::Small),218,NativeFont::Small,ink,bg,828);
    } else if (y < 348) {
        const char* labels[] = {"TH0", "TARGET", "BLOWER", "LIGHT"};
        const char* values[] = {fault ? "48.5 \260C" : lit ? "39.8 \260C" : "24.0 \260C",
                                "40.0 \260C", fault ? "100%" : lit ? "44%" : "0%",
                                lit ? "ON" : "OFF"};
        if (y < 334) for (int i = 0; i < 4; ++i) {
            int x = 26 + i*203;
            std::fill_n(p+x,193,card);
            text(p,y,labels[i],x+16,270,NativeFont::Body,muted,card,x+190,1);
            text(p,y,values[i],x+16,316,NativeFont::Small,
                 fault && !i ? coral : ink,card,x+190);
        }
    } else if (y < 414) {
        const char* first = s.source != Source::Local ? "Local demo" :
            j.state == State::Idle ? "Start" : j.state == State::Capturing ? "Pause" :
            j.state == State::Paused ? "Resume" : "Run again";
        const char* actions[] = {first,"Show fault","Restart demo"};
        for (int i = 0; i < 3; ++i) {
            int x = 26 + i*271;
            bool focus = i == s.selection;
            std::fill_n(p+x,260,focus ? violet : card);
            if (y >= 350 && y < 412) std::fill_n(p+x+2,256,bg);
            centered(p,y,actions[i],x+130,392,NativeFont::Small,focus ? violet : ink,bg,250);
        }
    } else {
        centered(p,y,"Turn to select    /    Press to activate",427,455,
                 NativeFont::Body,muted,bg,800,1);
    }
}

bool Renderer::paint(SpanSink& sink, const Screen& desired) {
    if (!y) {
        if (initialized && previous.revision == desired.revision) return true;
        target = desired;
    }
    // Skip static bands. Compare two scanlines elsewhere so even a shrinking
    // number or progress bar erases its old pixels without a screen clear.
    if (initialized) {
        const bool sameState = previous.job.state == target.job.state;
        const bool sameSource = previous.source == target.source;
        if (y == 0 && sameSource) y = 80;
        if (y == 240 && sameState) y = 348;
        if (y == 348 && sameState && sameSource && previous.selection == target.selection) y = 414;
        if (y == 414) y = 480;
    }
    if (y < 480) {
        raster(target,y,row);
        unsigned left = 0, end = 854;
        if (initialized) {
            raster(previous,y,old);
            while (left < end && row[left] == old[left]) ++left;
            while (left < end && row[end-1] == old[end-1]) --end;
        }
        if (end > left && !sink.write(left,y,end-left,row+left)) return false;
        ++y;
    }
    if (y < 480) return false;
    previous = target;
    initialized = true;
    y = 0;
    return previous.revision == desired.revision;
}
}
