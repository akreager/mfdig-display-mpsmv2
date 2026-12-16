#include "demo.hpp"
#include <algorithm>
#include <cstring>

namespace mfdig {
using std::string_view;

static uint16_t crc16(string_view body) {
    uint16_t crc = 0xffff;
    for (unsigned char c : body) {
        crc ^= c << 8;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}

static bool number(string_view s, unsigned limit, unsigned& value) {
    value = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        unsigned digit = c - '0';
        if (value > (limit - digit) / 10) return false;
        value = value * 10 + digit;
    }
    return !s.empty();
}

// DN-17 section 7 JOB subset. Parse into a candidate so a late error
// cannot change either the visible job or its freshness time.
bool Receiver::parse(string_view body, Job& job) {
    for (char c : body) if (c < ' ' || c > '~') return false;
    if (body.substr(0, 4) != "JOB ") return false;
    body.remove_prefix(4);
    auto space = body.find(' ');
    unsigned ignored;
    if (space == body.npos || !number(body.substr(0, space), 65535, ignored)) return false;
    unsigned seen = 0;
    while (space != body.npos) {
        body.remove_prefix(space + 1);
        space = body.find(' ');
        auto token = body.substr(0, space);
        auto eq = token.find('=');
        if (eq == token.npos) return false;
        auto key = token.substr(0, eq), value = token.substr(eq + 1);
        if (value.empty() || value.find_first_of("=*") != value.npos) return false;
        unsigned field;
        if (key == "state") {
            field = 1;
            if (value == "capturing") job.state = State::Capturing;
            else if (value == "paused") job.state = State::Paused;
            else if (value == "idle") job.state = State::Idle;
            else if (value == "complete") job.state = State::Complete;
            else if (value == "fault") job.state = State::Fault;
            else return false;
        } else if (key == "fiche") {
            field = 2;
            if (value.size() < 3 || value.size() > sizeof(job.fiche) + 1 ||
                value.front() != '"' || value.back() != '"') return false;
            value = value.substr(1, value.size() - 2);
            if (value.find('"') != value.npos) return false;
            std::memcpy(job.fiche, value.data(), value.size());
            job.fiche[value.size()] = 0;
        } else if (key == "done") {
            field = 4;
            if (!number(value, 99999, job.done)) return false;
        } else if (key == "total") {
            field = 8;
            if (!number(value, 99999, job.total) || !job.total) return false;
        } else if (key == "elapsed") {
            field = 16;
            if (!number(value, UINT32_MAX, ignored)) return false;
        } else if (key == "pause" && value.find('"') == value.npos) {
            field = 32;
        } else return false;
        if (seen & field) return false;
        seen |= field;
    }
    return (seen & 15) == 15 && job.done <= job.total;
}

bool Receiver::feed(char byte, Job& result) {
    if (byte != '\n') {
        if (!dropping) {
            if (used < sizeof(line)) line[used++] = byte;
            else { dropping = true; ++oversized; }
        }
        return false;
    }
    string_view frame(line, used);
    used = 0;
    if (dropping) { dropping = false; return false; }
    if (frame.size() < 6 || frame.substr(frame.size() - 6, 2) != " *") return false;
    auto body = frame.substr(0, frame.size() - 6);
    uint16_t crc = crc16(body);
    for (char digit : frame.substr(frame.size() - 4)) {
        if (digit != "0123456789ABCDEF"[crc >> 12]) { ++badCrc; return false; }
        crc <<= 4;
    }
    Job candidate;
    if (!parse(body, candidate)) return false;
    result = candidate;
    return true;
}

void Demo::receive(char byte, uint32_t now) {
    if (!rx.feed(byte, screen.job)) return;
    lastTick = now;
    screen.source = Source::Simulated;
    ++screen.revision;
}

void Demo::activate(uint32_t now) {
    auto& job = screen.job;
    if (screen.selection == 1) {
        job.state = State::Fault;
        screen.selection = 2;
    } else if (screen.selection == 2 || screen.source != Source::Local ||
               job.state == State::Complete || job.state == State::Fault) {
        job = Job{};
        if (screen.selection == 0 && screen.source == Source::Local)
            job.state = State::Capturing;
        screen.selection = 0;
    } else {
        job.state = job.state == State::Capturing ? State::Paused : State::Capturing;
    }
    screen.source = Source::Local;
    lastTick = now;
    ++screen.revision;
}

void Demo::poll(uint32_t now, int rotation, unsigned button) {
    auto& job = screen.job;
    uint32_t delta = now - lastTick;
    if (screen.source == Source::Simulated && delta >= 3000) {
        screen.source = Source::Stale;
        ++screen.revision;
    } else if (screen.source == Source::Local) {
        if (job.state == State::Idle && delta >= 2000) {
            job.state = State::Capturing;
            lastTick += 2000;
            ++screen.revision;
        }
        if (job.state == State::Capturing && now - lastTick >= 1000) {
            unsigned steps = std::min<unsigned>((now - lastTick) / 1000, job.total - job.done);
            lastTick += steps * 1000;
            job.done += steps;
            if (job.done == job.total) job.state = State::Complete;
            ++screen.revision;
        }
    }
    if (rotation) {
        screen.selection = (screen.selection + rotation % 3 + 3) % 3;
        ++screen.revision;
    }
    if (button & mpsm::Pressed) activate(now);
}
}
