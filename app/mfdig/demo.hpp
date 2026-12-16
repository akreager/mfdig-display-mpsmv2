#pragma once
#include "mpsm/input.hpp"
#include <cstdint>
#include <string_view>

namespace mfdig {
enum class State { Idle, Capturing, Paused, Complete, Fault };
enum class Source { Local, Simulated, Stale };

struct Job {
    State state = State::Idle;
    char fiche[11] = "MF-0042";
    unsigned done = 0, total = 100;
    unsigned percent() const { return done * 100 / total; }
};

struct Screen {
    Job job;
    Source source = Source::Local;
    int selection = 0;
    uint32_t revision = 1;
};

class Receiver {
    char line[199]; // LF is the 200th byte at most
    unsigned used = 0;
    bool dropping = false;
    bool parse(std::string_view body, Job& incoming);
public:
    uint32_t badCrc = 0, oversized = 0;
    bool feed(char byte, Job& result);
};

class Demo {
    Screen screen;
    uint32_t lastTick = 0;
    void activate(uint32_t now);
public:
    Receiver rx;
    const Screen& view() const { return screen; }
    void receive(char byte, uint32_t now);
    void poll(uint32_t now, int rotation = 0, unsigned button = 0);
};
}
