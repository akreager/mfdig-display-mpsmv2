#include "link.hpp"

#include <cstring>

namespace mfdig::panel {
namespace {
enum : std::uint8_t { ST = 1, JB = 2, AC1 = 4, AC2 = 8, MV = 16, MC = 32, StateRequired = 63 };
enum : std::uint8_t { H1 = 1, H2 = 2, H3 = 4, CF = 8, HostRequired = 15 };

bool ok(Got g) { return g == Got::Ok; }
bool known(Got g) { return g == Got::Ok || g == Got::Unknown; }
// A field that may be "-" or absent. Bad stays bad.
bool optional(Got g) { return g != Got::Bad; }

Got tri(const Frame& f, string_view key, Tri& out) {
    std::uint32_t v = 0;
    const Got g = readU32(f, key, 1, v);
    if (g == Got::Ok) out = v ? Tri::Yes : Tri::No;
    else if (g == Got::Unknown || g == Got::Missing) out = Tri::Unknown;
    return g;
}
Got number(const Frame& f, string_view key, std::uint32_t max, std::int32_t& out) {
    std::uint32_t v = 0;
    const Got g = readU32(f, key, max, v);
    out = g == Got::Ok ? std::int32_t(v) : -1;
    return g;
}
Got temperature(const Frame& f, string_view key, std::int32_t& out) {
    const Got g = readI32(f, key, -500, 2000, out);
    if (g != Got::Ok) out = -100000;
    return g;
}
Got text(const Frame& f, string_view key, char* out, std::size_t cap) {
    const Got g = readText(f, key, out, cap);
    if (g != Got::Ok) out[0] = 0;
    return g;
}
bool lowerToken(const char* s) {
    if (!*s) return false;
    for (; *s; ++s)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_')) return false;
    return true;
}
bool permission(const Frame& f, string_view key, Permission& out) {
    char value[9];
    const Got g = readToken(f, key, value, sizeof(value));
    if (g == Got::Missing) { out = Permission{}; return true; }
    if (g != Got::Ok) return false;
    out = Permission{};
    if (value[0] == '1' && !value[1]) out.state = Permit::Enabled;
    else if (value[0] == '0' && !value[1]) out.state = Permit::Disabled;
    else if (lowerToken(value)) { out.state = Permit::Disabled; copyText(out.reason, value); }
    else return false;
    return true;
}
bool steps(const Frame& f, string_view key, std::uint16_t (&out)[3], std::uint8_t& count) {
    count = 0;
    char value[24];
    const Got g = readToken(f, key, value, sizeof(value));
    if (g == Got::Missing || g == Got::Unknown) return true;
    if (g != Got::Ok) return false;
    std::uint32_t v = 0;
    bool digit = false;
    for (const char* p = value;; ++p) {
        if (*p >= '0' && *p <= '9') {
            v = v * 10 + unsigned(*p - '0');
            if (v > 65535) return false;
            digit = true;
        } else if (*p == ',' || !*p) {
            if (!digit || !v || count == 3) return false;
            out[count++] = std::uint16_t(v);
            v = 0;
            digit = false;
            if (!*p) return true;
        } else return false;
    }
}
bool direction(const Frame& f, string_view key, std::uint8_t& out) {
    char value[3];
    const Got g = readToken(f, key, value, sizeof(value));
    out = 0;
    if (g == Got::Missing) return true;
    if (g != Got::Ok || value[1]) return false;
    switch (value[0]) {
        case 'b': out = 3; return true;
        case 'p': out = 1; return true;
        case 'n': out = 2; return true;
        case '0': out = 0; return true;
        default: return false;
    }
}
bool parseST(const Frame& f, Snapshot& s) {
    if (!ok(readToken(f, "ph", s.phaseWire, sizeof(s.phaseWire)))) return false;
    s.phase = phaseFromWire(s.phaseWire);
    std::int32_t pct;
    if (!optional(number(f, "pct", 100, pct))) return false;
    s.percent = std::int8_t(pct);
    if (!optional(text(f, "rs", s.reason, sizeof(s.reason)))) return false;
    char net[4];
    const Got n = readToken(f, "net", net, sizeof(net));
    if (n == Got::Bad) return false;
    s.net = Net::Unknown;
    if (n == Got::Ok) {
        if (!std::strcmp(net, "srv")) s.net = Net::Server;
        else if (!std::strcmp(net, "lan")) s.net = Net::Lan;
        else if (!std::strcmp(net, "off")) s.net = Net::Off;
        else if (std::strcmp(net, "unk")) return false;
    }
    if (!optional(tri(f, "uv", s.undervoltage))) return false;
    const Got clk = readClock(f, "clk", false, s.clock);
    if (!optional(clk)) return false;
    if (clk != Got::Ok) s.clock = -1;
    if (!optional(tri(f, "ag", s.agent))) return false;
    std::uint32_t load = 0;
    const Got l = readHex(f, "ld", load);
    if (!optional(l)) return false;
    s.loadKnown = l == Got::Ok;
    s.load = s.loadKnown ? load : 0;
    char pa[8];
    const Got p = readToken(f, "pa", pa, sizeof(pa));
    if (!optional(p)) return false;
    s.pending = p == Got::Ok ? actFromWire(pa) : Act::None;
    return true;
}
bool parseJB(const Frame& f, Snapshot& s) {
    const Got id = text(f, "id", s.job, sizeof(s.job));
    if (!known(id)) return false;
    if (!optional(number(f, "el", 0x7fffffff, s.elapsed))) return false;
    const Got eta = readClock(f, "eta", false, s.eta);
    if (!optional(eta)) return false;
    if (eta != Got::Ok) s.eta = -1;
    std::int32_t days = 0;
    if (!optional(number(f, "etd", 9, days))) return false;
    s.etaDays = std::uint8_t(days > 0 ? days : 0);
    if (!optional(number(f, "dn", 99999, s.done)) || !optional(number(f, "tt", 99999, s.total)))
        return false;
    if (s.done >= 0 && s.total >= 0 && s.done > s.total) return false;
    return optional(number(f, "q", 9999, s.queue));
}
bool parseAC1(const Frame& f, Snapshot& s) {
    char ctx[8];
    if (!ok(readToken(f, "ctx", ctx, sizeof(ctx)))) return false;
    s.context = actFromWire(ctx);
    switch (s.context) {
        case Act::Home: case Act::Load: case Act::Start: case Act::Cancel: case Act::Pause:
        case Act::Resume: case Act::Unload: case Act::Clear: case Act::Return:
        case Act::Lock: case Act::Busy: break;
        default: return false;
    }
    if (!permission(f, "ce", s.contextPermit) || s.contextPermit.state == Permit::Hidden) return false;
    if (s.context == Act::Lock || s.context == Act::Busy) s.contextPermit.state = Permit::Disabled;
    return permission(f, "home", s.permit[std::size_t(Act::Home)]) &&
           permission(f, "load", s.permit[std::size_t(Act::Load)]) &&
           permission(f, "unload", s.permit[std::size_t(Act::Unload)]) &&
           permission(f, "clear", s.permit[std::size_t(Act::Clear)]) &&
           permission(f, "ret", s.permit[std::size_t(Act::Return)]) &&
           permission(f, "jog", s.permit[std::size_t(Act::Jog)]);
}
bool parseAC2(const Frame& f, Snapshot& s) {
    return permission(f, "ron", s.permit[std::size_t(Act::RelayOn)]) &&
           permission(f, "rof", s.permit[std::size_t(Act::RelayOff)]) &&
           permission(f, "warm", s.permit[std::size_t(Act::Warmup)]) &&
           permission(f, "cool", s.permit[std::size_t(Act::Cooldown)]) &&
           permission(f, "abt", s.permit[std::size_t(Act::Abort)]) &&
           permission(f, "rbt", s.permit[std::size_t(Act::Reboot)]) &&
           permission(f, "sdn", s.permit[std::size_t(Act::Shutdown)]);
}
bool parseMV(const Frame& f, Snapshot& s) {
    if (!optional(tri(f, "pt", s.trusted))) return false;
    const char* keys[3] = {"px", "py", "pz"};
    for (int i = 0; i < 3; ++i) {
        const Got g = readI32(f, keys[i], -10000000, 10000000, s.position[i]);
        if (!optional(g)) return false;
        s.positionKnown[i] = g == Got::Ok;
        if (!s.positionKnown[i]) s.position[i] = 0;
    }
    char axes[4];
    const Got a = readToken(f, "ax", axes, sizeof(axes));
    if (!optional(a)) return false;
    s.axes[0] = 0;
    if (a == Got::Ok) {
        unsigned n = 0;
        for (const char* p = axes; *p; ++p) {
            if ((*p != 'X' && *p != 'Y' && *p != 'Z') || std::strchr(s.axes, *p)) return false;
            s.axes[n++] = *p;
            s.axes[n] = 0;
        }
    }
    return steps(f, "sx", s.steps[0], s.stepCount[0]) && steps(f, "sy", s.steps[1], s.stepCount[1]) &&
           steps(f, "sz", s.steps[2], s.stepCount[2]) && direction(f, "jx", s.directions[0]) &&
           direction(f, "jy", s.directions[1]) && direction(f, "jz", s.directions[2]);
}
bool parseMC(const Frame& f, Snapshot& s) {
    if (!optional(tri(f, "rly", s.relay))) return false;
    if (!optional(temperature(f, "th", s.th0)) || !optional(temperature(f, "sp", s.setpoint)) ||
        !optional(temperature(f, "er", s.error)))
        return false;
    if (!optional(readToken(f, "bm", s.blowerMode, sizeof(s.blowerMode)))) return false;
    if (!f.find("bm") || f.find("bm")->value == "-") s.blowerMode[0] = 0;
    if (!optional(number(f, "bl", 255, s.blower)) || !optional(number(f, "li", 255, s.light))) return false;
    if (!optional(tri(f, "sat", s.saturated)) || !optional(tri(f, "lit", s.lightOn))) return false;
    const Got cut = readToken(f, "cut", s.cutoff, sizeof(s.cutoff));
    if (!optional(cut)) return false;
    if (cut != Got::Ok) s.cutoff[0] = 0;
    return true;
}
bool parseFL(const Frame& f, Snapshot& s) {
    if (s.faultCount == MaxFaults) return false;
    Fault& fault = s.faults[s.faultCount];
    fault = Fault{};
    std::uint32_t id = 0, acked = 0;
    if (!ok(readU32(f, "id", 0xffffffffu, id)) || !id) return false;
    fault.id = id;
    if (!ok(readToken(f, "k", fault.klass, sizeof(fault.klass))) ||
        !ok(readToken(f, "c", fault.code, sizeof(fault.code))))
        return false;
    const Got t = readClock(f, "t", true, fault.time);
    if (!optional(t)) return false;
    if (t != Got::Ok) fault.time = -1;
    if (!ok(readU32(f, "ak", 1, acked))) return false;
    fault.acked = acked;
    if (!optional(text(f, "a", fault.detail, sizeof(fault.detail))) ||
        !optional(text(f, "b", fault.job, sizeof(fault.job))))
        return false;
    for (unsigned i = 0; i < s.faultCount; ++i)
        if (s.faults[i].id == fault.id) return false;
    ++s.faultCount;
    return true;
}
bool parseH1(const Frame& f, HostInfo& h) {
    char ip[16];
    const Got g = readToken(f, "ip", ip, sizeof(ip));
    if (!optional(g)) return false;
    h.ipKnown = false;
    if (g == Got::Ok) {
        unsigned part = 0, value = 0, digitsInPart = 0;
        for (const char* p = ip;; ++p) {
            if (*p >= '0' && *p <= '9') {
                value = value * 10 + unsigned(*p - '0');
                if (++digitsInPart > 3 || value > 255) return false;
            } else if ((*p == '.' || !*p) && digitsInPart && part < 4) {
                h.ip[part++] = std::uint8_t(value);
                value = digitsInPart = 0;
                if (!*p) break;
            } else return false;
        }
        if (part != 4) return false;
        h.ipKnown = true;
    }
    const Got i = readToken(f, "if", h.iface, sizeof(h.iface));
    if (!optional(i)) return false;
    if (i != Got::Ok) h.iface[0] = 0;
    if (!optional(tri(f, "pr", h.peer)) || !optional(number(f, "up", 0x7fffffff, h.uptime)) ||
        !optional(number(f, "cpu", 100, h.cpu)) || !optional(number(f, "ld", 100000, h.load100)) ||
        !optional(temperature(f, "soc", h.soc)))
        return false;
    const Got t = readHex(f, "thr", h.throttled);
    if (!optional(t)) return false;
    h.throttledKnown = t == Got::Ok;
    return optional(number(f, "uvn", 65535, h.undervoltageCount));
}
bool parseH2(const Frame& f, HostInfo& h) {
    const std::uint32_t max = 0x7fffffff;
    return optional(number(f, "ma", max, h.memAvail)) && optional(number(f, "mt", max, h.memTotal)) &&
           optional(number(f, "ca", max, h.cmaFree)) && optional(number(f, "ct", max, h.cmaTotal)) &&
           optional(number(f, "rf", max, h.rootFree)) && optional(number(f, "rt", max, h.rootTotal)) &&
           optional(number(f, "bf", max, h.bulkFree)) && optional(number(f, "bt", max, h.bulkTotal)) &&
           optional(number(f, "tf", max, h.tiles));
}
bool parseH3(const Frame& f, HostInfo& h) {
    return optional(text(f, "img", h.image, sizeof(h.image))) &&
           optional(text(f, "sv", h.supervisor, sizeof(h.supervisor))) &&
           optional(tri(f, "agt", h.agent)) && optional(number(f, "aa", 0x7fffffff, h.agentAge));
}
bool parseCF(const Frame& f, HostInfo& h) {
    if (!ok(readI32(f, "tlo", -500, 2000, h.tempLow)) || !ok(readI32(f, "thi", -500, 2000, h.tempHigh)) ||
        h.tempLow >= h.tempHigh)
        return false;
    const Got v = readHex(f, "vid", h.volume);
    if (!optional(v)) return false;
    h.volumeKnown = v == Got::Ok;
    return optional(text(f, "vp", h.volumePath, sizeof(h.volumePath)));
}
}  // namespace

template <unsigned N>
bool TxQueue::Ring<N>::push(string_view line) {
    if (count == N || line.size() > MaxLine) return false;
    Slot& s = slot[(head + count) % N];
    s.length = std::uint8_t(line.size());
    std::memcpy(s.bytes, line.data(), line.size());
    ++count;
    return true;
}

bool TxQueue::push(string_view line, bool priority) {
    return priority ? urgent_.push(line) : normal_.push(line);
}

std::size_t TxQueue::take(char* out, std::size_t max) {
    std::size_t n = 0;
    while (n < max) {
        if (!current_) {
            if (urgent_.count) { current_ = &urgent_.slot[urgent_.head]; currentUrgent_ = true; }
            else if (normal_.count) { current_ = &normal_.slot[normal_.head]; currentUrgent_ = false; }
            else break;
            sent_ = 0;
        }
        while (n < max && sent_ < current_->length) out[n++] = current_->bytes[sent_++];
        if (sent_ == current_->length) {
            if (currentUrgent_) { urgent_.head = std::uint8_t((urgent_.head + 1) % 2); --urgent_.count; }
            else { normal_.head = std::uint8_t((normal_.head + 1) % 6); --normal_.count; }
            current_ = nullptr;
        }
    }
    return n;
}

Link::Link(std::uint32_t panelBoot, const char* firmware) : panelBoot_(panelBoot) {
    copyText(firmware_, firmware);
}

void Link::emit(Event e) {
    if (eventCount_ == sizeof(events_) / sizeof(events_[0])) {  // drop the oldest
        eventHead_ = std::uint8_t((eventHead_ + 1) % 16);
        --eventCount_;
    }
    events_[(eventHead_ + eventCount_) % 16] = e;
    ++eventCount_;
}

Event Link::next() {
    if (!eventCount_) return Event::None;
    const Event e = events_[eventHead_];
    eventHead_ = std::uint8_t((eventHead_ + 1) % 16);
    --eventCount_;
    return e;
}

std::uint16_t Link::nextId() {
    if (++nextId_ == 0) nextId_ = 1;
    return nextId_;
}

void Link::beginWriter(Writer& w, const char* type) { w.begin(type, txSeq_); }

bool Link::send(Writer& w, bool urgent) {
    if (!w.finish() || !tx_.push(w.line(), urgent)) {
        ++counters_.txDropped;
        return false;
    }
    ++txSeq_;
    return true;
}

void Link::sendHello() {
    Writer w;
    beginWriter(w, "HELLO");
    w.number("pv", ProtocolMajor);
    w.number("pm", ProtocolMinor);
    w.hex("pb", panelBoot_);
    w.text("fw", firmware_);
    w.hex("cap", Capabilities);
    send(w);
}

void Link::sendHeartbeat() {
    Writer w;
    beginWriter(w, "HB");
    w.hex("pb", panelBoot_);
    w.hex("ep", epoch_);
    if (hasState_) w.number("r", committed_.rev); else w.token("r", "-");
    if (hostValid_) w.number("h", host_.rev); else w.token("h", "-");
    w.token("s", screen_);
    send(w);
}

void Link::receive(char byte, std::uint32_t now) {
    switch (reader_.feed(byte)) {
        case LineReader::Event::None: return;
        case LineReader::Event::Overlong: ++counters_.overlong; return;
        case LineReader::Event::BadCrc: ++counters_.badCrc; return;
        case LineReader::Event::Malformed: ++counters_.malformed; return;
        case LineReader::Event::Line: break;
    }
    if (!frame_.parse(reader_.body())) {
        ++counters_.malformed;
        return;
    }
    ++counters_.frames;
    if (rxSeqKnown_ && frame_.seq != std::uint16_t(rxSeq_ + 1)) ++counters_.gaps;
    rxSeq_ = frame_.seq;
    rxSeqKnown_ = true;
    frame(frame_, now);
}

void Link::frame(const Frame& f, std::uint32_t now) {
    if (f.is("HELLO")) return hello(f, now);
    if (f.is("LDR")) return loaderFrame(f);  // needs no session: the loader tool runs without a supervisor
    if (state_ == LinkState::Hello) { ++counters_.ignored; return; }
    if (f.is("ST") || f.is("JB") || f.is("AC1") || f.is("AC2") || f.is("MV") || f.is("MC") ||
        f.is("FL") || f.is("END"))
        return stateFrame(f, now);
    if (f.is("H1") || f.is("H2") || f.is("H3") || f.is("CF") || f.is("HEND")) return hostFrame(f, now);
    if (f.is("MET")) return metricFrame(f, now);
    if (f.is("HIS")) return historyFrame(f);
    if (f.is("MSG") || f.is("DS") || f.is("PEND")) return pageFrame(f);
    if (f.is("ASK") || f.is("ASL")) return askFrame(f, now);
    if (f.is("RES")) return resultFrame(f);
    ++counters_.ignored;
}

// Loader-test branch only. "LDR seq pb=<this boot> k=FLASH" asks the panel to
// reboot into the ESP8266 ROM serial loader. The panel answers
// "LDR seq pb=... r=ok" or "r=err e=<pb|key|busy>" and, after ok, stops normal
// work. It refuses while supervisor state shows motion, a job or a pending
// dispatch. The supervisor stays authoritative; this guard is advisory.
bool Link::loaderAllowed() const {
    if (!hasState_) return true;
    switch (committed_.phase) {
        case Phase::NoAgent: case Phase::NotHomed: case Phase::Ready:
        case Phase::Offline: case Phase::Complete: case Phase::Unloaded: case Phase::Stopped:
        case Phase::Incomplete: case Phase::Fault:
            return true;
        default:
            return false;
    }
}

void Link::loaderFrame(const Frame& f) {
    if (loader_) return;  // already answered; the reboot is pending
    std::uint32_t pb = 0;
    char key[8];
    if (!ok(readHex(f, "pb", pb)) || !ok(readToken(f, "k", key, sizeof(key)))) { ++counters_.rejected; return; }
    const char* error = pb != panelBoot_ ? "pb" : std::strcmp(key, "FLASH") ? "key" : !loaderAllowed() ? "busy" : nullptr;
    Writer w;
    beginWriter(w, "LDR");
    w.hex("pb", panelBoot_);
    w.token("r", error ? "err" : "ok");
    if (error) w.token("e", error);
    if (send(w, true) && !error) loader_ = true;
}

void Link::hello(const Frame& f, std::uint32_t now) {
    std::uint32_t pv = 0, pb = 0, ep = 0, hb = 0;
    if (!ok(readU32(f, "pv", 65535, pv))) { ++counters_.rejected; return; }
    peerProtocol_ = std::uint16_t(pv);
    if (pv != ProtocolMajor) {
        if (!mismatch_) emit(Event::Mismatch);
        mismatch_ = true;
        if (state_ != LinkState::Hello) lose(now);
        return;
    }
    char host[HostLen + 1], bridge[17];
    if (!ok(readHex(f, "pb", pb)) || !ok(readHex(f, "ep", ep)) || !ep || !ok(readHex(f, "hb", hb)) ||
        !ok(readText(f, "hn", host, sizeof(host))) || !optional(text(f, "bv", bridge, sizeof(bridge)))) {
        ++counters_.rejected;
        return;
    }
    if (pb != panelBoot_) { ++counters_.ignored; return; }  // for an earlier panel boot
    mismatch_ = false;
    const bool newEpoch = ep != epoch_;
    if (!newEpoch && state_ != LinkState::Hello) return;  // duplicate HELLO
    if (!hostBootKnown_ || hb != hostBoot_) {  // another Pi boot: separate histories
        history_.clear();
        metrics_ = Metrics{};
        volumeSeen_ = false;
    }
    hostBoot_ = hb;
    hostBootKnown_ = true;
    epoch_ = ep;
    copyText(hostname_, host);
    copyText(bridge_, bridge);
    // A new binding needs a complete fresh snapshot. Nothing is replayed.
    state_ = LinkState::Syncing;
    syncedAt_ = now;
    hasState_ = false;
    hostValid_ = false;
    stateGroup_ = Group{};
    hostGroup_ = Group{};
    committed_ = Snapshot{};
    host_ = HostInfo{};
    page_ = Page{};
    ask_ = Ask{};
    pageRequest_.active = false;
    lastBeat_ = now - HeartbeatEveryMs;
    if (newEpoch) emit(Event::Epoch);
}

void Link::stateFrame(const Frame& f, std::uint32_t now) {
    std::uint32_t rev = 0;
    if (!ok(readU32(f, "r", 0xffffffffu, rev))) { ++counters_.rejected; return; }
    Group& g = stateGroup_;
    if (f.is("END")) {
        std::uint32_t n = 0;
        const bool counted = ok(readU32(f, "n", 32, n));
        const bool stale = hasState_ && rev < committed_.rev;
        if (g.active && g.rev == rev && !g.bad && counted && n == g.frames &&
            (g.seen & StateRequired) == StateRequired && !stale) {
            staged_.rev = rev;
            committed_ = staged_;
            committedAt_ = now;
            hasState_ = true;
            if (state_ != LinkState::Linked) {
                state_ = LinkState::Linked;
                everLinked_ = true;
                emit(Event::Linked);
            }
            emit(Event::Snapshot);
        } else {
            ++counters_.rejected;
        }
        g = Group{};
        return;
    }
    if (!g.active || g.rev != rev) {  // a newer group replaces a partial one
        if (g.active) ++counters_.rejected;
        g = Group{};
        g.active = true;
        g.rev = rev;
        staged_ = Snapshot{};
    }
    ++g.frames;
    std::uint8_t bit = 0;
    bool parsed = false;
    if (f.is("ST")) { bit = ST; parsed = parseST(f, staged_); }
    else if (f.is("JB")) { bit = JB; parsed = parseJB(f, staged_); }
    else if (f.is("AC1")) { bit = AC1; parsed = parseAC1(f, staged_); }
    else if (f.is("AC2")) { bit = AC2; parsed = parseAC2(f, staged_); }
    else if (f.is("MV")) { bit = MV; parsed = parseMV(f, staged_); }
    else if (f.is("MC")) { bit = MC; parsed = parseMC(f, staged_); }
    else parsed = parseFL(f, staged_);
    if (!parsed || (bit && (g.seen & bit))) g.bad = true;
    g.seen |= bit;
}

void Link::hostFrame(const Frame& f, std::uint32_t now) {
    std::uint32_t rev = 0;
    if (!ok(readU32(f, "h", 0xffffffffu, rev))) { ++counters_.rejected; return; }
    Group& g = hostGroup_;
    if (f.is("HEND")) {
        std::uint32_t n = 0;
        const bool counted = ok(readU32(f, "n", 8, n));
        if (g.active && g.rev == rev && !g.bad && counted && n == g.frames &&
            (g.seen & HostRequired) == HostRequired && !(hostValid_ && rev < host_.rev)) {
            hostStaged_.rev = rev;
            // A different staging volume starts a separate free-space history.
            if (volumeSeen_ && (volumeKnown_ != hostStaged_.volumeKnown || volume_ != hostStaged_.volume))
                history_.clearSeries(Free);
            volumeSeen_ = true;
            volumeKnown_ = hostStaged_.volumeKnown;
            volume_ = hostStaged_.volume;
            host_ = hostStaged_;
            hostValid_ = true;
            hostAt_ = now;
            emit(Event::Host);
        } else {
            ++counters_.rejected;
        }
        g = Group{};
        return;
    }
    if (!g.active || g.rev != rev) {
        if (g.active) ++counters_.rejected;
        g = Group{};
        g.active = true;
        g.rev = rev;
        hostStaged_ = HostInfo{};
    }
    ++g.frames;
    std::uint8_t bit = 0;
    bool parsed = false;
    if (f.is("H1")) { bit = H1; parsed = parseH1(f, hostStaged_); }
    else if (f.is("H2")) { bit = H2; parsed = parseH2(f, hostStaged_); }
    else if (f.is("H3")) { bit = H3; parsed = parseH3(f, hostStaged_); }
    else { bit = CF; parsed = parseCF(f, hostStaged_); }
    if (!parsed || (g.seen & bit)) g.bad = true;
    g.seen |= bit;
}

void Link::metricFrame(const Frame& f, std::uint32_t now) {
    std::uint32_t b = 0, freeMb = 0, totalMb = 0;
    Metrics m;
    if (!ok(readU32(f, "b", 0xffffffffu, b)) || !optional(temperature(f, "th", m.th0)) ||
        !optional(temperature(f, "sp", m.setpoint)) || !optional(number(f, "cpu", 100, m.cpu)) ||
        !optional(number(f, "ram", 100, m.ram))) {
        ++counters_.rejected;
        return;
    }
    const Got fg = readU32(f, "sf", 0xffffffffu, freeMb), tg = readU32(f, "st", 0xffffffffu, totalMb);
    if (!optional(fg) || !optional(tg) || (ok(fg) && ok(tg) && freeMb > totalMb)) {
        ++counters_.rejected;
        return;
    }
    m.freeMb = ok(fg) ? std::int64_t(freeMb) : -1;
    m.totalMb = ok(tg) && totalMb ? std::int64_t(totalMb) : -1;
    if (metrics_.totalMb > 0 && m.totalMb > 0 && metrics_.totalMb != m.totalMb) history_.clearSeries(Free);
    history_.advance(b);
    history_.set(Box, b, m.th0 > -100000 ? std::uint16_t(std::int16_t(m.th0)) : Gap);
    history_.set(Cpu, b, m.cpu >= 0 ? std::uint16_t(m.cpu) : Gap);
    history_.set(Ram, b, m.ram >= 0 ? std::uint16_t(m.ram) : Gap);
    history_.set(Free, b, m.freeMb >= 0 && m.totalMb > 0
                              ? std::uint16_t(std::uint64_t(m.freeMb) * 1000 / std::uint64_t(m.totalMb))
                              : Gap);
    m.received = now;
    m.any = true;
    metrics_ = m;
}

void Link::historyFrame(const Frame& f) {
    std::uint32_t b = 0;
    char series[2];
    if (!ok(readU32(f, "b", 0xffffffffu, b)) || !ok(readToken(f, "s", series, sizeof(series)))) {
        ++counters_.rejected;
        return;
    }
    const char* order = "tcrf";
    const char* at = std::strchr(order, series[0]);
    const Field* values = f.find("v");
    if (!at || !series[0] || !values || values->quoted) { ++counters_.rejected; return; }
    const unsigned s = unsigned(at - order);
    // Validate the whole frame before writing any bucket.
    std::uint16_t decoded[40];
    unsigned count = 0;
    string_view v = values->value;
    while (true) {
        const auto comma = v.find(',');
        const string_view item = v.substr(0, comma);
        if (count == 40 || item.empty()) { ++counters_.rejected; return; }
        if (item == "-") decoded[count++] = Gap;
        else {
            bool negative = item.front() == '-';
            string_view digitsPart = negative ? item.substr(1) : item;
            if (digitsPart.empty() || digitsPart.size() > 5 || (negative && s != Box)) { ++counters_.rejected; return; }
            std::int32_t x = 0;
            for (char c : digitsPart) {
                if (c < '0' || c > '9') { ++counters_.rejected; return; }
                x = x * 10 + (c - '0');
            }
            if (negative) x = -x;
            const std::int32_t lo = s == Box ? -500 : 0, hi = s == Box ? 2000 : s == Free ? 1000 : 100;
            if (x < lo || x > hi) { ++counters_.rejected; return; }
            decoded[count++] = std::uint16_t(std::int16_t(x));
        }
        if (comma == v.npos) break;
        v.remove_prefix(comma + 1);
    }
    for (unsigned i = 0; i < count; ++i) {
        const std::uint32_t bucket = b + i;
        if (bucket >= b && history_.inWindow(bucket)) history_.set(s, bucket, decoded[i]);
    }
}

void Link::pageFrame(const Frame& f) {
    std::uint32_t g = 0;
    if (!ok(readU32(f, "g", 65535, g)) || !pageRequest_.active || g != pageRequest_.id) {
        ++counters_.ignored;
        return;
    }
    if (f.is("PEND")) {
        std::uint32_t offset = 0, n = 0, total = 0;
        char what[4];
        const bool good = ok(readToken(f, "w", what, sizeof(what))) && ok(readU32(f, "o", 999, offset)) &&
                          ok(readU32(f, "n", PageSize, n)) && ok(readU32(f, "tn", 999, total)) &&
                          offset == pageOffset_ && n == pageStaged_.count &&
                          ((pageKind_ == PageKind::Messages && !std::strcmp(what, "msg")) ||
                           (pageKind_ == PageKind::Datasets && !std::strcmp(what, "ds")));
        pageRequest_.active = false;
        if (good) {
            pageStaged_.kind = pageKind_;
            pageStaged_.offset = std::uint16_t(offset);
            pageStaged_.total = std::uint16_t(total);
            pageStaged_.valid = true;
            page_ = pageStaged_;
        } else {
            ++counters_.rejected;
        }
        emit(Event::PageReady);
        return;
    }
    std::uint32_t offset = 0, total = 0;
    if (!ok(readU32(f, "o", 999, offset)) || !ok(readU32(f, "tn", 999, total)) ||
        offset != pageOffset_ + pageStaged_.count || pageStaged_.count == PageSize) {
        ++counters_.rejected;
        return;
    }
    if (f.is("MSG") && pageKind_ == PageKind::Messages) {
        Message& m = pageStaged_.messages[pageStaged_.count];
        m = Message{};
        char level[2];
        const Got t = readClock(f, "t", true, m.time);
        if (!ok(readU32(f, "i", 0xffffffffu, m.id)) || !optional(t) ||
            !ok(readToken(f, "lv", level, sizeof(level))) || !std::strchr("iwf", level[0]) ||
            !optional(readToken(f, "c", m.code, sizeof(m.code))) || !ok(text(f, "x", m.text, sizeof(m.text)))) {
            ++counters_.rejected;
            return;
        }
        if (t != Got::Ok) m.time = -1;
        if (!f.find("c") || f.find("c")->value == "-") m.code[0] = 0;
        m.level = level[0];
    } else if (f.is("DS") && pageKind_ == PageKind::Datasets) {
        DatasetEntry& d = pageStaged_.datasets[pageStaged_.count];
        d = DatasetEntry{};
        if (!ok(text(f, "i", d.id, sizeof(d.id))) || !ok(readToken(f, "st", d.state, sizeof(d.state))) ||
            !optional(text(f, "x", d.detail, sizeof(d.detail)))) {
            ++counters_.rejected;
            return;
        }
    } else {
        ++counters_.rejected;
        return;
    }
    ++pageStaged_.count;
}

void Link::askFrame(const Frame& f, std::uint32_t now) {
    if (f.is("ASK")) {
        std::uint32_t ref = 0, key = 0, ttl = 0, n = 0;
        char action[8];
        Ask a;
        if (!ok(readU32(f, "ref", 65535, ref)) || !ok(readHex(f, "k", key)) || !key ||
            !ok(readToken(f, "a", action, sizeof(action))) || !ok(readU32(f, "ttl", 300, ttl)) || !ttl ||
            !ok(readU32(f, "n", AskLines, n)) || !ok(readText(f, "q", a.question, sizeof(a.question)))) {
            ++counters_.rejected;
            return;
        }
        a.action = actFromWire(action);
        if (!request_.active || ref != request_.id || a.action != request_.action) {
            ++counters_.ignored;  // not for the press awaiting a reply
            return;
        }
        a.key = key;
        a.ref = std::uint16_t(ref);
        a.ttlMs = ttl * 1000;
        a.lines = std::uint8_t(n);
        a.epoch = epoch_;
        a.load = committed_.load;
        copyText(a.job, committed_.job);
        ask_ = a;
    } else {
        std::uint32_t key = 0, index = 0;
        char level[2];
        AskLine line;
        if (!ok(readHex(f, "k", key)) || !ok(readU32(f, "i", AskLines, index)) ||
            !ok(readToken(f, "lv", level, sizeof(level))) || !std::strchr("nwb", level[0]) ||
            !ok(readText(f, "x", line.text, sizeof(line.text)))) {
            ++counters_.rejected;
            return;
        }
        if (!ask_.key || ask_.complete || key != ask_.key || index != unsigned(ask_.have) + 1u) {
            ++counters_.ignored;
            return;
        }
        line.level = level[0];
        ask_.line[ask_.have++] = line;
    }
    if (ask_.key && !ask_.complete && ask_.have == ask_.lines) {
        ask_.complete = true;
        ask_.open = true;
        ask_.received = now;  // the time to live runs from the complete prompt
        resolve(request_, Outcome::Asked, "", "", Event::AskReady);
    }
}

void Link::resolve(Request& r, Outcome o, const char* code, const char* text, Event e) {
    r.active = false;
    r.outcome = o;
    copyText(r.code, code);
    copyText(r.text, text);
    emit(e);
}

void Link::resultFrame(const Frame& f) {
    std::uint32_t ref = 0;
    char result[5], code[CodeLen + 1] = {}, message[ReasonLen + 1] = {};
    if (!ok(readU32(f, "ref", 65535, ref)) || !ok(readToken(f, "r", result, sizeof(result))) ||
        !optional(readToken(f, "c", code, sizeof(code))) || !optional(text(f, "x", message, sizeof(message)))) {
        ++counters_.rejected;
        return;
    }
    if (!f.find("c") || f.find("c")->value == "-") code[0] = 0;
    Outcome o;
    if (!std::strcmp(result, "ok")) o = Outcome::Ok;
    else if (!std::strcmp(result, "pend")) o = Outcome::Pending;
    else if (!std::strcmp(result, "err")) o = Outcome::Refused;
    else if (!std::strcmp(result, "unk")) o = Outcome::Unknown;
    else { ++counters_.rejected; return; }
    if (stop_.active && ref == stop_.id) return resolve(stop_, o, code, message, Event::StopOutcome);
    if (request_.active && ref == request_.id) {
        ask_ = Ask{};  // a result ends any partial confirmation
        return resolve(request_, o, code, message, Event::Outcome);
    }
    if (pageRequest_.active && ref == pageRequest_.id) {
        pageRequest_.active = false;
        emit(Event::PageReady);
        return;
    }
    ++counters_.ignored;
}

void Link::lose(std::uint32_t) {
    state_ = LinkState::Hello;
    stateGroup_ = Group{};
    hostGroup_ = Group{};
    ask_ = Ask{};
    pageRequest_.active = false;
    emit(Event::Lost);
}

void Link::poll(std::uint32_t now) {
    if (!started_) {
        started_ = true;
        lastHello_ = now - HelloEveryMs;
        committedAt_ = now;
    }
    if (state_ == LinkState::Linked && now - committedAt_ >= StaleMs) lose(now);
    else if (state_ == LinkState::Syncing && now - syncedAt_ >= StaleMs) lose(now);
    if (state_ == LinkState::Hello) {
        if (now - lastHello_ >= HelloEveryMs) {
            lastHello_ = now;
            sendHello();
        }
    } else if (now - lastBeat_ >= HeartbeatEveryMs) {
        lastBeat_ = now;
        sendHeartbeat();
    }
    if (request_.active && now - request_.sent >= ReplyMs) {
        ++counters_.noReply;
        ask_ = Ask{};
        resolve(request_, Outcome::NoReply, "", "", Event::Outcome);
    }
    if (stop_.active && now - stop_.sent >= ReplyMs) {
        ++counters_.noReply;
        resolve(stop_, Outcome::NoReply, "", "", Event::StopOutcome);
    }
    if (pageRequest_.active && now - pageRequest_.sent >= ReplyMs) {
        pageRequest_.active = false;
        emit(Event::PageReady);
    }
    // Repeat an acknowledgement the supervisor has not recorded. It has no machine effect.
    if (state_ == LinkState::Linked && now - lastAckRepeat_ >= AckRepeatMs) {
        for (unsigned i = 0; i < committed_.faultCount; ++i) {
            const Fault& fault = committed_.faults[i];
            if (!fault.acked && locallyAcknowledged(fault.id)) {
                lastAckRepeat_ = now;
                Writer w;
                beginWriter(w, "ACK");
                w.hex("pb", panelBoot_);
                w.hex("ep", epoch_);
                w.number("id", nextId());
                w.number("f", fault.id);
                send(w);
                break;
            }
        }
    }
}

std::uint16_t Link::press(Act action, std::uint32_t now, char axis, std::int32_t distance) {
    if (!canRequest() || action == Act::None || action == Act::Stop || action == Act::Lock ||
        action == Act::Busy)
        return 0;
    const std::uint16_t id = nextId();
    Writer w;
    beginWriter(w, "PR");
    w.hex("pb", panelBoot_);
    w.hex("ep", epoch_);
    w.number("id", id);
    w.token("a", actInfo(action).wire);
    w.number("r", committed_.rev);
    if (action == Act::Jog) {
        const char a[2] = {axis, 0};
        w.token("ax", a);
        w.signedNumber("d", distance);
    }
    if (!send(w)) return 0;
    request_ = Request{};
    request_.active = true;
    request_.id = id;
    request_.action = action;
    request_.sent = now;
    request_.outcome = Outcome::Waiting;
    return id;
}

std::uint16_t Link::stop(std::uint32_t now) {
    const std::uint16_t id = nextId();
    Writer w;
    beginWriter(w, "PR");
    w.hex("pb", panelBoot_);
    if (epoch_) w.hex("ep", epoch_); else w.token("ep", "-");
    w.number("id", id);
    w.token("a", "stop");
    if (hasState_) w.number("r", committed_.rev); else w.token("r", "-");
    stop_ = Request{};
    stop_.id = id;
    stop_.action = Act::Stop;
    stop_.sent = now;
    if (!send(w, true)) {
        stop_.outcome = Outcome::NoReply;
        emit(Event::StopOutcome);
        return 0;
    }
    stop_.active = true;
    stop_.outcome = Outcome::Waiting;
    return id;
}

bool Link::answer(bool yes, std::uint32_t now) {
    if (!ask_.open || state_ != LinkState::Linked || (yes && request_.active)) return false;
    const std::uint16_t id = nextId();
    Writer w;
    beginWriter(w, "ANS");
    w.hex("pb", panelBoot_);
    w.hex("ep", epoch_);
    w.number("id", id);
    w.hex("k", ask_.key);
    w.number("y", yes ? 1 : 0);
    w.number("r", committed_.rev);
    const Act action = ask_.action;
    ask_ = Ask{};
    if (!send(w)) return false;
    if (yes) {
        request_ = Request{};
        request_.active = true;
        request_.id = id;
        request_.action = action;
        request_.sent = now;
        request_.outcome = Outcome::Waiting;
    }
    return true;
}

bool Link::locallyAcknowledged(std::uint32_t fault) const {
    for (auto id : acked_)
        if (id == fault) return true;
    return false;
}

void Link::acknowledge(std::uint32_t fault, std::uint32_t now) {
    if (!locallyAcknowledged(fault)) {
        acked_[ackedNext_] = fault;
        ackedNext_ = std::uint8_t((ackedNext_ + 1) % 8);
    }
    if (state_ != LinkState::Linked) return;
    Writer w;
    beginWriter(w, "ACK");
    w.hex("pb", panelBoot_);
    w.hex("ep", epoch_);
    w.number("id", nextId());
    w.number("f", fault);
    send(w);
    lastAckRepeat_ = now;
}

bool Link::requestPage(PageKind kind, std::uint16_t offset, std::uint32_t now) {
    if (state_ != LinkState::Linked || pageRequest_.active || kind == PageKind::None) return false;
    const std::uint16_t id = nextId();
    Writer w;
    beginWriter(w, "GET");
    w.hex("pb", panelBoot_);
    w.hex("ep", epoch_);
    w.number("id", id);
    w.token("w", kind == PageKind::Messages ? "msg" : "ds");
    w.number("o", offset);
    w.number("n", PageSize);
    if (!send(w)) return false;
    pageRequest_ = Request{};
    pageRequest_.active = true;
    pageRequest_.id = id;
    pageRequest_.sent = now;
    pageKind_ = kind;
    pageOffset_ = offset;
    pageStaged_ = Page{};
    pageStaged_.kind = kind;
    return true;
}
}  // namespace mfdig::panel
