#include "ui.hpp"

namespace mfdig::panel {
namespace {
// Pending Allen's decision D: the agreed physical stop instruction.
const char* const PhysicalStop = "use the physical stop";
constexpr std::uint32_t PowerLossExpectedMs = 120000;

// Bounded text builder with integer-only formatting.
class Out {
public:
    template <std::size_t N>
    explicit Out(char (&p)[N]) : p_(p), cap_(N) { p_[0] = 0; }
    Out& s(const char* t) {
        for (; t && *t; ++t) put(*t);
        return *this;
    }
    Out& c(char ch) {
        put(ch);
        return *this;
    }
    Out& u(std::uint32_t v, unsigned width = 1) {
        char d[12];
        unsigned n = 0;
        do d[n++] = char('0' + v % 10); while (v /= 10);
        while (n < width && n < sizeof(d)) d[n++] = '0';
        while (n) put(d[--n]);
        return *this;
    }
    // A value scaled by 10^decimals: fixed(412, 1) is "41.2". Trim drops zero decimals.
    Out& fixed(std::int64_t v, unsigned decimals, bool trim = false) {
        std::uint64_t scale = 1;
        for (unsigned k = 0; k < decimals; ++k) scale *= 10;
        if (v < 0) put('-');
        const std::uint64_t m = std::uint64_t(v < 0 ? -v : v);
        u(std::uint32_t(m / scale));
        std::uint32_t frac = std::uint32_t(m % scale);
        unsigned digits = decimals;
        if (trim) {
            if (!frac) return *this;
            while (digits > 1 && frac % 10 == 0) { frac /= 10; --digits; }
        }
        if (digits) {
            put('.');
            u(frac, digits);
        }
        return *this;
    }
    Out& hex8(std::uint32_t v) {
        for (int shift = 28; shift >= 0; shift -= 4) put("0123456789ABCDEF"[(v >> shift) & 15]);
        return *this;
    }

private:
    void put(char ch) {
        if (n_ + 1 < cap_) {
            p_[n_++] = ch;
            p_[n_] = 0;
        }
    }
    char* p_;
    std::size_t cap_, n_ = 0;
};

void duration(Out& o, std::int32_t seconds) {
    const std::uint32_t t = std::uint32_t(seconds);
    const std::uint32_t h = t / 3600, m = t / 60 % 60, s = t % 60;
    if (h) o.u(h).c(':').u(m, 2).c(':').u(s, 2);
    else o.u(m, 2).c(':').u(s, 2);
}
void clock(Out& o, std::int32_t s, bool seconds = false) {
    o.u(std::uint32_t(s) / 3600, 2).c(':').u(std::uint32_t(s) / 60 % 60, 2);
    if (seconds) o.c(':').u(std::uint32_t(s) % 60, 2);
}
constexpr std::int32_t NoTemperature = -100000;
void temperature(Out& o, std::int32_t deci) {
    if (deci == NoTemperature) o.s(MFDIG_EMDASH);
    else o.fixed(deci, 1).s(" " MFDIG_DEG "C");
}
// Megabytes (10^6 bytes) as free / total with a unit that avoids clipping.
void capacity(Out& o, std::int64_t freeMb, std::int64_t totalMb) {
    if (freeMb < 0 || totalMb <= 0) {
        o.s(MFDIG_EMDASH);
        return;
    }
    if (totalMb >= 1000000) {
        o.fixed((freeMb + 50000) / 100000, 1).s(" / ").fixed((totalMb + 50000) / 100000, 1).s(" TB");
    } else if (totalMb >= 10000) {
        o.u(std::uint32_t((freeMb + 500) / 1000)).s(" / ").u(std::uint32_t((totalMb + 500) / 1000)).s(" GB");
    } else {
        o.fixed((freeMb + 50) / 100, 1).s(" / ").fixed((totalMb + 50) / 100, 1).s(" GB");
    }
}
void millimetres(Out& o, std::int32_t hundredths, bool trim) { o.fixed(hundredths, 2, trim).s(" mm"); }
void yesNo(Out& o, Tri t, const char* yes = "Yes", const char* no = "No") {
    o.s(t == Tri::Yes ? yes : t == Tri::No ? no : MFDIG_EMDASH);
}
void upper(Out& o, const char* s) {
    for (; *s; ++s) o.c(*s >= 'a' && *s <= 'z' ? char(*s - 32) : *s);
}

// Heartbeat screen code (s=), at most five characters.
const char* screenCode(Screen s) {
    static const char* const codes[] = {"dash", "alert", "conf", "menu", "move", "jog", "mach", "job",
                                        "ds", "msg", "sys", "pi", "panel", "power", "fault"};
    static_assert(sizeof(codes) / sizeof(codes[0]) == std::size_t(Screen::Count), "screen codes");
    return codes[std::size_t(s) < std::size_t(Screen::Count) ? std::size_t(s) : 0];
}

// Rows of the Jog screen: Position, Step, Move.
constexpr unsigned JogStepRow = 1, JogMoveRow = 2;

bool jobRunning(Phase p) {
    switch (p) {
        case Phase::Preparing: case Phase::Warmup: case Phase::Capturing: case Phase::Pausing:
        case Phase::Paused: case Phase::Resuming: case Phase::Finalizing: return true;
        default: return false;
    }
}
Ink phaseInk(Phase p) {
    switch (p) {
        case Phase::Fault: return Ink::Fault;
        case Phase::Unknown: case Phase::NoAgent: case Phase::Offline: case Phase::Pausing: case Phase::Paused:
        case Phase::Stopping: case Phase::Stopped: case Phase::Incomplete: return Ink::Warning;
        default: return Ink::Ink;
    }
}
char actionIcon(Act a) {
    switch (a) {
        case Act::Pause: return 'h';
        case Act::Resume: case Act::Start: return 'p';
        default: return 0;
    }
}
const char* confirmLabel(Act a) {
    switch (a) {
        case Act::Reboot: return "Reboot";
        case Act::Shutdown: return "Shut down";
        default: return actInfo(a).label;
    }
}
const char* datasetState(const char* st) {
    struct Pair { const char* code; const char* text; };
    // The node never sends datasets; the processing server collects them.
    static const Pair states[] = {{"pack", "Packaging"}, {"stage", "Staging"}, {"avail", "Available"},
                                  {"ack", "Acknowledged"}, {"fail", "Failed"}, {"hold", "Held"}};
    for (const auto& s : states)
        if (!std::strcmp(s.code, st)) return s.text;
    return st;
}

// Builds only the requested row while counting all of them.
class Rows {
public:
    Rows(unsigned want, Row* out) : want_(want), out_(out) {}
    Row* add() {
        Row* r = out_ && count_ == want_ ? out_ : nullptr;
        ++count_;
        if (r) *r = Row{};
        return r;
    }
    unsigned count() const { return count_; }

private:
    unsigned want_;
    Row* out_;
    unsigned count_ = 0;
};

void info(Rows& w, const char* label, const char* value, Ink valueInk = Ink::Secondary) {
    if (Row* r = w.add()) {
        copyText(r->label, label);
        copyText(r->value, value);
        r->valueInk = valueInk;
    }
}
Row* submenu(Rows& w, const char* label, Screen next, std::int32_t arg = 0) {
    Row* r = w.add();
    if (r) {
        r->kind = RowKind::Submenu;  // the renderer draws the chevron on the right
        copyText(r->label, label);
        r->next = next;
        r->arg = arg;
    }
    return r;
}
// An action row exists only if the supervisor offers the action.
void action(Rows& w, const Snapshot& s, bool live, Act a, const char* label = nullptr, std::int32_t arg = 0,
            bool extra = true, const char* extraReason = "") {
    const Permission& p = s.permission(a);
    if (p.state == Permit::Hidden) return;
    Row* r = w.add();
    if (!r) return;
    r->kind = RowKind::Action;
    r->action = a;
    r->arg = arg;
    copyText(r->label, label ? label : actInfo(a).label);
    const char* reason = !live ? "link" : p.state != Permit::Enabled ? p.reason : !extra ? extraReason : "";
    r->enabled = live && p.state == Permit::Enabled && extra;
    if (!r->enabled) {
        copyText(r->reason, reason);
        r->labelInk = Ink::Disabled;
        copyText(r->value, reason[0] ? reasonText(reason) : "Unavailable");
    }
}
}  // namespace

Ui::Ui(Link& link) : link_(link) {}

bool Ui::list() const {
    return screen_ != Screen::Dashboard && screen_ != Screen::Alert && screen_ != Screen::Confirm;
}

const char* Ui::screenTitle(Screen s) const {
    switch (s) {
        case Screen::Menu: return "Menu";
        case Screen::Movement: return "Movement";
        case Screen::Jog: return "Movement / Jog";
        case Screen::Machine: return "Machine";
        case Screen::Job: return "Job";
        case Screen::Datasets: return "Job / Datasets";
        case Screen::Messages: return "Messages";
        case Screen::System: return "System";
        case Screen::Pi: return "System / Pi";
        case Screen::Panel: return "System / Panel";
        case Screen::Power: return "System / Power";
        case Screen::Faults: return "Faults";
        default: return "Confirm";
    }
}

unsigned Ui::rows(Screen s, unsigned want, Row* out, std::uint32_t now) const {
    Rows w(want, out);
    const Snapshot& snap = link_.snapshot();
    const bool live = link_.stateFresh(now);
    const HostInfo& host = link_.host();
    const bool hostOk = link_.hostFresh(now) || (!live && host.rev);
    char text[JobLen + 24];
    switch (s) {
        case Screen::Menu: {
            if (snap.faultCount)
                if (Row* r = submenu(w, "Faults", Screen::Faults)) {
                    r->icon = 'f';
                    r->iconInk = Ink::Fault;
                    Out(r->value).u(snap.faultCount).s(" active");
                    r->valueInk = Ink::Fault;
                }
            submenu(w, "Movement", Screen::Movement);
            submenu(w, "Machine", Screen::Machine);
            if (Row* r = submenu(w, "Job", Screen::Job)) copyText(r->value, snap.job[0] ? snap.job : "No job");
            submenu(w, "Messages", Screen::Messages);
            submenu(w, "System", Screen::System);
            break;
        }
        case Screen::Movement: {
            Out o(text);
            if (snap.trusted != Tri::Yes || !snap.axes[0]) o.s("Unknown");
            for (unsigned i = 0; snap.trusted == Tri::Yes && snap.axes[i]; ++i) {
                const unsigned axis = unsigned(snap.axes[i] - 'X');
                if (i) o.s("  ");
                o.c(snap.axes[i]).c(' ');
                if (snap.positionKnown[axis]) o.fixed(snap.position[axis], 2);
                else o.s(MFDIG_EMDASH);
            }
            if (snap.trusted == Tri::Yes && snap.axes[0]) o.s(" mm");
            info(w, "Position", text, snap.trusted == Tri::Yes ? Ink::Ink : Ink::Warning);
            action(w, snap, live, Act::Home);
            action(w, snap, live, Act::Load);
            action(w, snap, live, Act::Unload);
            action(w, snap, live, Act::Clear);
            action(w, snap, live, Act::Return);
            const Permission& jog = snap.permission(Act::Jog);
            for (unsigned i = 0; jog.state != Permit::Hidden && snap.axes[i]; ++i) {
                char label[8] = "Jog X";
                label[4] = snap.axes[i];
                if (Row* r = submenu(w, label, Screen::Jog, std::int32_t(i)))
                    if (jog.state != Permit::Enabled) copyText(r->value, jog.reason[0] ? reasonText(jog.reason) : "Unavailable");
            }
            break;
        }
        case Screen::Jog: {
            const char axisChar = jogAxis_ < 3 ? snap.axes[jogAxis_] : 0;
            if (!axisChar) {
                info(w, "Axis", "Unavailable", Ink::Warning);
                break;
            }
            const unsigned axis = unsigned(axisChar - 'X');
            Out o(text);
            if (snap.trusted == Tri::Yes && snap.positionKnown[axis]) millimetres(o, snap.position[axis], false);
            else o.s("Unknown");
            info(w, "Position", text, snap.trusted == Tri::Yes ? Ink::Ink : Ink::Warning);
            const unsigned count = snap.stepCount[axis];
            if (!count) {
                info(w, "Step", "None offered", Ink::Warning);
                break;
            }
            const unsigned index = jogStep_[axis] < count ? jogStep_[axis] : count - 1;
            const std::int32_t step = snap.steps[axis][index];
            const bool stepEditing = editing_ && focus_ == JogStepRow;
            if (Row* r = w.add()) {
                r->kind = RowKind::Toggle;
                copyText(r->label, "Step");
                Out v(r->value);
                if (stepEditing) v.s("< ");
                millimetres(v, step, true);
                if (stepEditing) v.s(" >");
                r->valueInk = stepEditing ? Ink::Accent : Ink::Ink;
                r->arg = step;
            }
            // Press to start, then each detent requests one step (right +, left -); press again to finish.
            if (Row* r = w.add()) {
                r->kind = RowKind::Toggle;
                r->action = Act::Jog;
                r->arg = step;
                Out(r->label).s("Move ").c(axisChar);
                const Permission& p = snap.permission(Act::Jog);
                r->enabled = live && p.state == Permit::Enabled && snap.directions[axis];
                if (!r->enabled) {
                    copyText(r->reason, !live ? "link" : p.state != Permit::Enabled ? p.reason : "dir");
                    r->labelInk = Ink::Disabled;
                    copyText(r->value, r->reason[0] ? reasonText(r->reason) : "Unavailable");
                } else if (editing_ && focus_ == JogMoveRow) {
                    Out(r->value).s("< " MFDIG_DASH "  turn  + >");
                    r->valueInk = Ink::Accent;
                }
            }
            break;
        }
        case Screen::Machine: {
            // One relay row: a press asks the supervisor for the other state.
            if (Row* r = w.add()) {
                const bool known = snap.relay != Tri::Unknown;
                const Act toggle = snap.relay == Tri::Yes ? Act::RelayOff : Act::RelayOn;
                const Permission& p = snap.permission(toggle);
                r->kind = RowKind::Action;
                r->action = known ? toggle : Act::None;
                copyText(r->label, "Relay");
                r->enabled = live && known && p.state == Permit::Enabled;
                Out o(r->value);
                o.s(snap.relay == Tri::Yes ? "On" : snap.relay == Tri::No ? "Off" : MFDIG_EMDASH);
                r->valueInk = Ink::Ink;
                if (!r->enabled) {
                    copyText(r->reason, !live ? "link" : !known ? "unk" : p.reason);
                    r->labelInk = Ink::Disabled;
                    if (r->reason[0]) o.s(" " MFDIG_DOT " ").s(reasonText(r->reason));
                }
            }
            action(w, snap, live, Act::Warmup);
            action(w, snap, live, Act::Cooldown);
            {
                Out o(text);
                temperature(o, snap.th0);
                info(w, "TH0", text, Ink::Ink);
            }
            {
                Out o(text);
                temperature(o, snap.setpoint);
                info(w, "Target", text);
            }
            {
                Out o(text);
                if (snap.error == NoTemperature) o.s(MFDIG_EMDASH);
                else {
                    if (snap.error > 0) o.c('+');
                    temperature(o, snap.error);
                }
                info(w, "Settle error", text);
            }
            {
                Out o(text);
                o.s(snap.blowerMode[0] ? snap.blowerMode : MFDIG_EMDASH).s(" " MFDIG_DOT " ");
                if (snap.blower >= 0) o.u(std::uint32_t(snap.blower * 100 + 127) / 255).c('%');
                else o.s(MFDIG_EMDASH);
                info(w, "Blower", text);
            }
            {
                Out o(text);
                yesNo(o, snap.lightOn, "On", "Off");
                o.s(" " MFDIG_DOT " ");
                if (snap.light >= 0) o.u(std::uint32_t(snap.light * 100 + 127) / 255).c('%');
                else o.s(MFDIG_EMDASH);
                info(w, "Light", text);
            }
            {
                Out o(text);
                yesNo(o, snap.saturated);
                info(w, "Saturation", text);
            }
            info(w, "Cutoff", snap.cutoff[0] ? snap.cutoff : "None", snap.cutoff[0] ? Ink::Fault : Ink::Secondary);
            break;
        }
        case Screen::Job: {
            info(w, "ID", snap.job[0] ? snap.job : "No job", Ink::Ink);
            info(w, "Phase", phaseInfo(snap.phase).title, phaseInk(snap.phase));
            {
                Out o(text);
                if (snap.done >= 0) o.u(std::uint32_t(snap.done));
                else o.s(MFDIG_EMDASH);
                o.s(" / ");
                if (snap.total >= 0) o.u(std::uint32_t(snap.total));
                else o.s(MFDIG_EMDASH);
                o.s(" tiles");
                if (snap.percent >= 0) o.s(" " MFDIG_DOT " ").u(std::uint32_t(snap.percent)).c('%');
                info(w, "Progress", text);
            }
            {
                Out o(text);
                if (snap.elapsed >= 0) duration(o, snap.elapsed);
                else o.s(MFDIG_EMDASH);
                info(w, "Elapsed", text);
            }
            {
                Out o(text);
                if (snap.eta >= 0 && jobRunning(snap.phase) && snap.phase != Phase::Paused &&
                    snap.phase != Phase::Pausing) {
                    clock(o, snap.eta);
                    if (snap.etaDays) o.s(" +").u(snap.etaDays).c('d');
                } else o.s(MFDIG_EMDASH);
                info(w, "ETA", text);
            }
            {
                Out o(text);
                if (snap.queue >= 0) o.u(std::uint32_t(snap.queue));
                else o.s(MFDIG_EMDASH);
                info(w, "Background queue", text);
            }
            info(w, "Status", snap.reason[0] ? snap.reason : MFDIG_EMDASH);
            {
                Out o(text);
                if (!snap.loadKnown) o.s(MFDIG_EMDASH);
                else if (!snap.load) o.s("None");
                else o.hex8(snap.load);
                info(w, "Load", text);
            }
            submenu(w, "Datasets", Screen::Datasets);
            action(w, snap, live, Act::Abort);
            break;
        }
        case Screen::Datasets:
        case Screen::Messages: {
            const Page& page = link_.page();
            const PageKind kind = s == Screen::Messages ? PageKind::Messages : PageKind::Datasets;
            const bool have = page.valid && page.kind == kind && page.offset == pageOffset_ && pageKind_ == kind;
            if (!have) {
                if (link_.pageLoading()) info(w, "Loading" MFDIG_ELLIPSIS, "");
                else if (Row* r = w.add()) {
                    r->kind = RowKind::Action;
                    copyText(r->label, live ? "Not loaded" : "Link lost");
                    copyText(r->value, live ? "Select to retry" : "");
                    r->next = s;
                    r->arg = pageOffset_;
                    r->enabled = live;
                    if (!live) copyText(r->reason, "link");
                }
                break;
            }
            if (page.offset)
                if (Row* r = submenu(w, "Newer", s, page.offset > PageSize ? page.offset - PageSize : 0)) r->icon = 'k';
            if (!page.total) info(w, s == Screen::Messages ? "No messages" : "No datasets", "");
            for (unsigned i = 0; i < page.count; ++i) {
                Row* r = w.add();
                if (!r) continue;
                if (kind == PageKind::Messages) {
                    const Message& m = page.messages[i];
                    r->icon = m.level == 'f' ? 'f' : m.level == 'w' ? 'a' : 'i';
                    r->iconInk = m.level == 'f' ? Ink::Fault : m.level == 'w' ? Ink::Warning : Ink::Secondary;
                    copyText(r->label, m.text);
                    Out o(r->value);
                    if (m.code[0]) o.s(m.code).s(" " MFDIG_DOT " ");
                    if (m.time >= 0) clock(o, m.time, true);
                    else o.s(MFDIG_EMDASH);
                } else {
                    const DatasetEntry& d = page.datasets[i];
                    copyText(r->label, d.id);
                    Out o(r->value);
                    o.s(datasetState(d.state));
                    if (d.detail[0]) o.s(" " MFDIG_DOT " ").s(d.detail);
                    r->valueInk = !std::strcmp(d.state, "fail") ? Ink::Fault : Ink::Secondary;
                }
            }
            if (page.offset + page.count < page.total) submenu(w, "Older", s, page.offset + page.count);
            break;
        }
        case Screen::System:
            submenu(w, "Pi", Screen::Pi);
            submenu(w, "Panel", Screen::Panel);
            submenu(w, "Power", Screen::Power);
            break;
        case Screen::Pi: {
            info(w, "Hostname", link_.hostname()[0] ? link_.hostname() : MFDIG_EMDASH, Ink::Ink);
            if (!hostOk) {
                info(w, "Host data", link_.hostFresh(now) ? "" : "Not received", Ink::Warning);
                break;
            }
            {
                Out o(text);
                if (host.ipKnown) o.u(host.ip[0]).c('.').u(host.ip[1]).c('.').u(host.ip[2]).c('.').u(host.ip[3]);
                else o.s(MFDIG_EMDASH);
                if (host.iface[0]) o.s(" " MFDIG_DOT " ").s(host.iface);
                info(w, "Address", text);
            }
            {
                Out o(text);
                yesNo(o, host.peer, "Reachable", "Unreachable");
                info(w, "Server", text, host.peer == Tri::No ? Ink::Warning : Ink::Secondary);
            }
            {
                Out o(text);
                if (host.uptime < 0) o.s(MFDIG_EMDASH);
                else if (host.uptime >= 86400) {
                    o.u(std::uint32_t(host.uptime) / 86400).s(" d ");
                    clock(o, host.uptime % 86400);
                } else duration(o, host.uptime);
                info(w, "Uptime", text);
            }
            {
                Out o(text);
                if (host.cpu >= 0) o.u(std::uint32_t(host.cpu)).c('%');
                else o.s(MFDIG_EMDASH);
                o.s(" " MFDIG_DOT " load ");
                if (host.load100 >= 0) o.fixed(host.load100, 2);
                else o.s(MFDIG_EMDASH);
                info(w, "CPU", text);
            }
            {
                Out o(text);
                temperature(o, host.soc);
                info(w, "SoC temperature", text);
            }
            const std::uint32_t thr = host.throttled;
            const bool tk = host.throttledKnown;
            {
                Out o(text);
                // The header bolt shows live undervoltage; this row counts events since boot.
                const std::int32_t n = host.undervoltageCount;
                if (n < 0) o.s(MFDIG_EMDASH);
                else if (n == 0) o.s("None since boot");
                else o.u(std::uint32_t(n)).s(n == 1 ? " time since boot" : " times since boot");
                info(w, "Undervoltage", text, n > 0 ? Ink::Warning : Ink::Secondary);
            }
            {
                Out o(text);
                if (!tk) o.s(MFDIG_EMDASH);
                else o.s("Now ").s(thr & 0xEu ? "yes" : "no").s(" " MFDIG_DOT " since boot ").s(thr & 0xE0000u ? "yes" : "no");
                info(w, "Throttling", text, tk && (thr & 0xE000Eu) ? Ink::Warning : Ink::Secondary);
            }
            {
                Out o(text);
                if (host.memAvail >= 0 && host.memTotal > 0)
                    o.u(std::uint32_t(host.memAvail) / 1024).s(" / ").u(std::uint32_t(host.memTotal) / 1024).s(" MB");
                else o.s(MFDIG_EMDASH);
                info(w, "RAM available", text);
            }
            {
                Out o(text);
                if (host.cmaFree >= 0 && host.cmaTotal > 0)
                    o.u(std::uint32_t(host.cmaFree) / 1024).s(" / ").u(std::uint32_t(host.cmaTotal) / 1024).s(" MB");
                else o.s(MFDIG_EMDASH);
                info(w, "CMA free", text);
            }
            {
                Out o(text);
                capacity(o, host.rootFree, host.rootTotal);
                info(w, "Root free", text);
            }
            {
                Out o(text);
                capacity(o, host.bulkFree, host.bulkTotal);
                info(w, "Staging free", text);
            }
            {
                Out o(text);
                o.s(host.volumePath[0] ? host.volumePath : MFDIG_EMDASH);
                if (host.volumeKnown) o.s(" " MFDIG_DOT " ").hex8(host.volume);
                info(w, "Staging volume", text);
            }
            {
                Out o(text);
                if (host.tiles >= 0) o.u(std::uint32_t(host.tiles)).s(" tiles");
                else o.s(MFDIG_EMDASH);
                info(w, "Capacity", text);
            }
            info(w, "Image", host.image[0] ? host.image : MFDIG_EMDASH);
            info(w, "Supervisor", host.supervisor[0] ? host.supervisor : MFDIG_EMDASH);
            info(w, "Bridge", link_.bridgeVersion()[0] ? link_.bridgeVersion() : MFDIG_EMDASH);
            {
                Out o(text);
                yesNo(o, host.agent, "Running", "Not running");
                if (host.agentAge >= 0) o.s(" " MFDIG_DOT " ").u(std::uint32_t(host.agentAge)).s(" s ago");
                info(w, "Agent", text, host.agent == Tri::No ? Ink::Fault : Ink::Secondary);
            }
            break;
        }
        case Screen::Panel: {
            const Counters& k = link_.counters();
            info(w, "Firmware", link_.firmware());
            {
                Out o(text);
                o.s("Panel ").u(ProtocolMajor).c('.').u(ProtocolMinor).s(" " MFDIG_DOT " Pi ");
                if (link_.peerProtocol()) o.u(link_.peerProtocol());
                else o.s(MFDIG_EMDASH);
                info(w, "Protocol", text, link_.mismatch() ? Ink::Fault : Ink::Secondary);
            }
            {
                Out o(text);
                if (live) o.s("Linked " MFDIG_DOT " ").u(link_.lastStateAge(now) / 1000).s(" s");
                else if (link_.state() == LinkState::Syncing) o.s("Waiting for state");
                else if (link_.everLinked()) o.s("Lost " MFDIG_DOT " ").u(link_.lastStateAge(now) / 1000).s(" s");
                else o.s("Waiting for HELLO");
                info(w, "Link", text, live ? Ink::Secondary : Ink::Warning);
            }
            {
                Out o(text);
                o.hex8(link_.panelBoot());
                info(w, "Panel boot", text);
            }
            {
                Out o(text);
                if (link_.epoch()) o.hex8(link_.epoch());
                else o.s(MFDIG_EMDASH);
                info(w, "Link epoch", text);
            }
            const struct { const char* label; std::uint32_t value; } counters[] = {
                {"Frames received", k.frames}, {"CRC failures", k.badCrc}, {"Overlength", k.overlong},
                {"Malformed", k.malformed}, {"Rejected", k.rejected}, {"Ignored", k.ignored},
                {"Reply timeouts", k.noReply}, {"Sequence gaps", k.gaps}, {"Send drops", k.txDropped},
            };
            for (const auto& c : counters) {
                Out o(text);
                o.u(c.value);
                info(w, c.label, text);
            }
            break;
        }
        case Screen::Power:
            info(w, "Host", link_.hostname()[0] ? link_.hostname() : MFDIG_EMDASH, Ink::Ink);
            action(w, snap, live, Act::Reboot);
            action(w, snap, live, Act::Shutdown);
            break;
        case Screen::Faults:
            if (!snap.faultCount) info(w, "No active faults", "");
            for (unsigned i = 0; i < snap.faultCount; ++i) {
                const Fault& f = snap.faults[i];
                if (Row* r = w.add()) {
                    r->icon = 'f';
                    r->iconInk = Ink::Fault;
                    copyText(r->label, faultTitle(f.klass));
                    copyText(r->value, f.code);
                    r->labelInk = Ink::Fault;
                }
                {
                    Out o(text);
                    if (f.time >= 0) clock(o, f.time, true);
                    else o.s(MFDIG_EMDASH);
                    o.s(" " MFDIG_DOT " ").s(f.acked || link_.locallyAcknowledged(f.id) ? "Acknowledged" : "Not acknowledged");
                    info(w, "Time", text);
                }
                if (f.detail[0]) info(w, "Detail", f.detail, Ink::Ink);
                if (f.job[0]) info(w, "Job", f.job);
            }
            break;
        default:
            break;
    }
    return w.count();
}

unsigned Ui::rowCount(std::uint32_t now) const { return list() ? rows(screen_, 0, nullptr, now) : 0; }

bool Ui::row(unsigned index, Row& out, std::uint32_t now) const {
    return index < rows(screen_, index, &out, now);
}

unsigned Ui::focusCount(std::uint32_t now) const { return rowCount(now) + 3; }

Ui::Target Ui::target(std::uint32_t now) const {
    Target t;
    t.screen = screen_;
    t.slot = std::uint8_t(focus_);
    const unsigned n = rowCount(now);
    if (focus_ < n) {
        Row r;
        row(focus_, r, now);
        t.action = r.action;
        t.kind = r.kind;
        t.arg = r.arg;
        t.enabled = r.enabled;
        return t;
    }
    const unsigned slot = focus_ - n;
    if (slot == 1) {
        t.stop = true;
        return t;
    }
    t.arg = std::int32_t(100 + slot);
    if (screen_ == Screen::Dashboard && slot == 0) {
        t.action = link_.snapshot().context;
        t.enabled = link_.stateFresh(now) && link_.snapshot().contextPermit.state == Permit::Enabled;
    } else if (screen_ == Screen::Alert) {
        t.arg = std::int32_t(alertId_);
    } else if (screen_ == Screen::Confirm) {
        t.arg = std::int32_t(link_.ask().key);
        t.action = link_.ask().action;
    }
    return t;
}

void Ui::track(std::uint32_t now) {
    const Target t = target(now);
    if (t != last_) {
        last_ = t;
        targetSince_ = now;
    }
}

void Ui::settle(std::uint32_t now) {
    const unsigned n = focusCount(now);
    if (focus_ >= n) focus_ = n - 1;
    const unsigned rowsN = rowCount(now);
    if (focus_ < rowsN) {
        if (focus_ < scroll_) scroll_ = focus_;
        if (focus_ >= scroll_ + VisibleRows) scroll_ = focus_ + 1 - VisibleRows;
    }
    const unsigned maxScroll = rowsN > VisibleRows ? rowsN - VisibleRows : 0;
    if (scroll_ > maxScroll) scroll_ = maxScroll;
}

void Ui::say(std::uint32_t now, Ink ink, std::uint8_t priority, std::uint32_t ms, const char* a, const char* b,
             const char* c) {
    if (noticeActive(now) && priority < notice_.priority) return;
    Out(notice_.text).s(a).s(b).s(c);
    notice_.ink = ink;
    notice_.priority = priority;
    notice_.until = now + ms;
    notice_.set = true;
}

void Ui::open(Screen s, std::uint32_t now, unsigned focus) {
    memory_[std::size_t(screen_)] = std::uint8_t(focus_);
    screen_ = s;
    focus_ = focus;
    scroll_ = 0;
    editing_ = false;
    if (s == Screen::Messages || s == Screen::Datasets) {
        pageKind_ = s == Screen::Messages ? PageKind::Messages : PageKind::Datasets;
        requestPage(now, 0);
    }
    settle(now);
}

void Ui::back(std::uint32_t now) {
    Screen parent = Screen::Dashboard;
    switch (screen_) {
        case Screen::Movement: case Screen::Machine: case Screen::Job: case Screen::Messages:
        case Screen::System: parent = Screen::Menu; break;
        case Screen::Jog: parent = Screen::Movement; break;
        case Screen::Datasets: parent = Screen::Job; break;
        case Screen::Pi: case Screen::Panel: case Screen::Power: parent = Screen::System; break;
        case Screen::Faults:
            parent = faultsFromAlert_ && alertFault() ? Screen::Alert : Screen::Menu;
            break;
        default: break;
    }
    faultsFromAlert_ = false;
    const unsigned remembered = parent == Screen::Dashboard ? 2 : memory_[std::size_t(parent)];
    screen_ = parent;
    focus_ = parent == Screen::Alert ? 0 : remembered;
    scroll_ = 0;
    editing_ = false;
    settle(now);
}

void Ui::requestPage(std::uint32_t now, std::uint16_t offset) {
    pageOffset_ = offset;
    link_.requestPage(pageKind_, offset, now);
}

const Fault* Ui::alertFault() const {
    const Snapshot& s = link_.snapshot();
    for (unsigned i = 0; i < s.faultCount; ++i)
        if (!s.faults[i].acked && !link_.locallyAcknowledged(s.faults[i].id)) return &s.faults[i];
    return nullptr;
}

void Ui::turn(int detents, std::uint32_t now) {
    if (!detents || down_) return;  // a held knob never moves focus
    dirty_ = true;
    if (editing_ && screen_ == Screen::Jog && focus_ == JogMoveRow) {
        jog(detents > 0 ? 1 : -1, now);
        return;
    }
    if (editing_ && screen_ == Screen::Jog) {
        const Snapshot& s = link_.snapshot();
        const char axisChar = jogAxis_ < 3 ? s.axes[jogAxis_] : 0;
        if (axisChar) {
            const unsigned axis = unsigned(axisChar - 'X');
            const int count = s.stepCount[axis];
            int index = int(jogStep_[axis]) + detents;
            if (index >= count) index = count - 1;
            if (index < 0) index = 0;
            jogStep_[axis] = std::uint8_t(index);
        }
        last_ = target(now);
        targetSince_ = now - ArmDelayMs;
        return;
    }
    const int n = int(focusCount(now));
    int f = int(focus_) + detents;
    if (f < 0) f = 0;
    if (f >= n) f = n - 1;
    focus_ = unsigned(f);
    settle(now);
    // The operator's own move arms at once; only changes they did not make wait.
    last_ = target(now);
    targetSince_ = now - ArmDelayMs;
}

void Ui::press(std::uint32_t now) {
    if (down_) return;
    track(now);
    down_ = true;
    held_ = false;
    downAt_ = now;
    pressed_ = last_;
    valid_ = pressed_.stop || now - targetSince_ >= ArmDelayMs;
}

void Ui::release(std::uint32_t now) {
    if (!down_) return;
    down_ = false;
    dirty_ = true;
    if (held_) return;  // the Stop gesture consumed this press
    track(now);
    if (valid_ && last_ == pressed_) click(now);
    valid_ = false;
}

void Ui::stop(std::uint32_t now) {
    // Stop never waits behind a dialog: it goes first, then the dialog is cancelled.
    const bool live = link_.stateFresh(now);
    const std::uint16_t id = link_.stop(now);
    if (screen_ == Screen::Confirm) closeDialog(now, nullptr);
    editing_ = false;
    notice_.set = false;  // a new Stop replaces any notice
    if (!id || !live) say(now, Ink::Fault, 3, StopNoticeMs, "Stop unconfirmed " MFDIG_DASH " ", PhysicalStop);
    else say(now, Ink::Warning, 3, StopNoticeMs, "Stop sent " MFDIG_DOT " awaiting supervisor");
}

void Ui::request(Act a, std::uint32_t now, char axis, std::int32_t distance) {
    const char* label = actInfo(a).label;
    if (!link_.stateFresh(now)) {
        say(now, Ink::Warning, 1, NoticeMs, "Link lost " MFDIG_DOT " ", label, " not sent");
        return;
    }
    if (link_.request().active) {
        say(now, Ink::Secondary, 1, NoticeMs, "Waiting for reply to ", actInfo(link_.request().action).label);
        return;
    }
    if (!link_.press(a, now, axis, distance)) {
        say(now, Ink::Warning, 1, NoticeMs, label, " not sent");
        return;
    }
    requestFrom_ = screen_;
    say(now, Ink::Secondary, 1, ReplyMs + 500, label, " sent " MFDIG_DOT " awaiting reply");
}

void Ui::jog(int sign, std::uint32_t now) {
    Row r;
    if (!row(JogMoveRow, r, now) || r.action != Act::Jog) {
        editing_ = false;
        return;
    }
    if (!r.enabled) {
        say(now, Ink::Warning, 1, NoticeMs, "Jog unavailable " MFDIG_DOT " ",
            r.reason[0] ? reasonText(r.reason) : "not permitted");
        return;
    }
    const Snapshot& s = link_.snapshot();
    const char axisChar = s.axes[jogAxis_];
    if (!(s.directions[axisChar - 'X'] & (sign > 0 ? 1 : 2))) {
        say(now, Ink::Warning, 1, NoticeMs, sign > 0 ? "Jog + unavailable " : "Jog " MFDIG_DASH " unavailable ",
            MFDIG_DOT " ", reasonText("dir"));
        return;
    }
    // One step per request. Detents while a move is unanswered are dropped, never queued.
    request(Act::Jog, now, axisChar, sign * r.arg);
}

void Ui::activate(const Row& r, std::uint32_t now) {
    switch (r.kind) {
        case RowKind::Submenu:
            if (r.next == screen_) {  // page navigation
                requestPage(now, std::uint16_t(r.arg));
                focus_ = 0;
                settle(now);
            } else if (r.next == Screen::Jog) {
                jogAxis_ = std::uint8_t(r.arg);
                open(Screen::Jog, now);
            } else {
                faultsFromAlert_ = false;
                open(r.next, now);
            }
            return;
        case RowKind::Toggle:
            if (r.action == Act::Jog && !r.enabled && !editing_) {
                say(now, Ink::Warning, 1, NoticeMs, "Jog unavailable " MFDIG_DOT " ",
                    r.reason[0] ? reasonText(r.reason) : "not permitted");
                return;
            }
            editing_ = !editing_;
            return;
        case RowKind::Action:
            if (r.next == screen_ && r.action == Act::None) {  // retry a page
                if (r.enabled) requestPage(now, std::uint16_t(r.arg));
                return;
            }
            if (!r.enabled) {  // name the requested action, e.g. "Relay off" on the relay row
                say(now, Ink::Warning, 1, NoticeMs, r.action != Act::None ? actInfo(r.action).label : r.label,
                    " unavailable " MFDIG_DOT " ", r.reason[0] ? reasonText(r.reason) : "not permitted");
                return;
            }
            request(r.action, now);
            return;
        case RowKind::Info:
            return;
    }
}

void Ui::click(std::uint32_t now) {
    const unsigned n = rowCount(now);
    if (focus_ < n) {
        Row r;
        if (row(focus_, r, now)) activate(r, now);
        return;
    }
    const unsigned slot = focus_ - n;
    if (slot == 1) {
        stop(now);
        return;
    }
    switch (screen_) {
        case Screen::Dashboard: {
            if (slot == 2) {
                open(Screen::Menu, now);
                return;
            }
            const Snapshot& s = link_.snapshot();
            const char* label = actInfo(s.context).label;
            if (!link_.stateFresh(now)) {
                say(now, Ink::Warning, 1, NoticeMs, link_.everLinked() ? "Link lost " MFDIG_DOT " no action sent"
                                                                       : "Not connected " MFDIG_DOT " no action sent");
                return;
            }
            if (s.contextPermit.state != Permit::Enabled) {
                const char* reason = s.contextPermit.reason;
                // A relay-off refusal routes to Machine with Relay on focused.
                if (!std::strcmp(reason, "relay") && s.permission(Act::RelayOn).state != Permit::Hidden) {
                    open(Screen::Machine, now);
                    const unsigned count = rowCount(now);
                    for (unsigned i = 0; i < count; ++i) {
                        Row r;
                        if (row(i, r, now) && r.action == Act::RelayOn) focus_ = i;
                    }
                    settle(now);
                    say(now, Ink::Warning, 1, NoticeMs, label, " unavailable " MFDIG_DOT " Relay is off");
                    return;
                }
                if (s.context == Act::Lock || s.context == Act::Busy)
                    say(now, Ink::Warning, 1, NoticeMs, label, reason[0] ? " " MFDIG_DOT " " : "",
                        reason[0] ? reasonText(reason) : "");
                else
                    say(now, Ink::Warning, 1, NoticeMs, label, " unavailable " MFDIG_DOT " ",
                        reason[0] ? reasonText(reason) : "not permitted");
                return;
            }
            request(s.context, now);
            return;
        }
        case Screen::Alert: {
            if (slot == 2) {
                memory_[std::size_t(Screen::Alert)] = 0;
                screen_ = Screen::Faults;
                focus_ = 0;
                scroll_ = 0;
                faultsFromAlert_ = true;
                settle(now);
                return;
            }
            if (const Fault* f = alertFault()) link_.acknowledge(f->id, now);
            if (const Fault* next = alertFault()) {
                alertId_ = next->id;
                focus_ = 0;
            } else {
                screen_ = Screen::Dashboard;
                focus_ = 2;  // recovery is guided through Menu
            }
            return;
        }
        case Screen::Confirm: {
            if (slot == 0) {
                closeDialog(now, "Cancelled");
                return;
            }
            const Act a = link_.ask().action;
            const Screen back = dialogReturn_;
            if (!link_.answer(true, now)) {
                closeDialog(now, "Confirmation not sent");
                return;
            }
            screen_ = back;
            focus_ = memory_[std::size_t(back)];
            settle(now);
            say(now, Ink::Secondary, 1, ReplyMs + 500, confirmLabel(a), " confirmed " MFDIG_DOT " awaiting reply");
            return;
        }
        default:
            if (slot == 0) back(now);
            else {
                faultsFromAlert_ = false;
                memory_[std::size_t(screen_)] = std::uint8_t(focus_);
                screen_ = Screen::Dashboard;
                focus_ = 2;
                editing_ = false;
            }
            return;
    }
}

void Ui::openDialog(std::uint32_t now) {
    const Ask& a = link_.ask();
    if (!a.open) return;
    if (alertFault()) {  // a fault interrupts confirmations
        link_.answer(false, now);
        return;
    }
    if (screen_ != Screen::Confirm) {
        dialogReturn_ = screen_;
        memory_[std::size_t(screen_)] = std::uint8_t(focus_);
    }
    dialogPhase_ = link_.snapshot().phase;
    dialogLoad_ = a.load;
    dialogEpoch_ = a.epoch;
    copyText(dialogJob_, a.job);
    screen_ = Screen::Confirm;
    focus_ = 0;  // Cancel
    editing_ = false;
    valid_ = false;
    if (notice_.priority <= 1) notice_.set = false;  // the prompt is the reply
}

void Ui::closeDialog(std::uint32_t now, const char* why) {
    if (screen_ != Screen::Confirm) return;
    if (link_.ask().open && !link_.answer(false, now)) link_.dismissAsk();
    screen_ = dialogReturn_;
    focus_ = memory_[std::size_t(screen_)];
    valid_ = false;
    settle(now);
    if (why) say(now, Ink::Warning, 1, NoticeMs, why);
}

void Ui::onSnapshot(std::uint32_t now) {
    const Snapshot& s = link_.snapshot();
    if (const Fault* f = alertFault()) {
        const bool showing = (screen_ == Screen::Alert || (screen_ == Screen::Faults && faultsFromAlert_)) &&
                             alertId_ == f->id;
        if (!showing) {
            closeDialog(now, nullptr);
            if (screen_ != Screen::Alert) memory_[std::size_t(screen_)] = std::uint8_t(focus_);
            alertId_ = f->id;
            screen_ = Screen::Alert;
            focus_ = 0;
            editing_ = false;
            valid_ = false;  // a new fault cancels any armed press
            faultsFromAlert_ = false;
        }
    } else if (screen_ == Screen::Alert) {
        screen_ = Screen::Dashboard;
        focus_ = 2;
    }
    if (screen_ == Screen::Confirm &&
        (s.phase != dialogPhase_ || s.load != dialogLoad_ || std::strcmp(s.job, dialogJob_) ||
         link_.epoch() != dialogEpoch_))
        closeDialog(now, "Confirmation cancelled " MFDIG_DOT " state changed");
    if (screen_ == Screen::Jog && editing_) {
        const char axisChar = jogAxis_ < 3 ? s.axes[jogAxis_] : 0;
        if (!axisChar || !s.stepCount[axisChar - 'X']) editing_ = false;
    }
    settle(now);
}

void Ui::onOutcome(std::uint32_t now) {
    const Request& r = link_.request();
    const char* label = actInfo(r.action).label;
    switch (r.outcome) {
        case Outcome::Ok:
            say(now, Ink::Secondary, 1, NoticeMs, label, " accepted");
            if (r.action == Act::Reboot || r.action == Act::Shutdown) {
                powerAccepted_ = r.action;
                powerAt_ = now;
            }
            break;
        case Outcome::Pending:
            say(now, Ink::Secondary, 1, NoticeMs, label, r.text[0] ? " pending " MFDIG_DOT " " : " pending", r.text);
            break;
        case Outcome::Refused:
            say(now, Ink::Warning, 1, 2 * NoticeMs, label, " refused " MFDIG_DOT " ",
                r.text[0] ? r.text : r.code[0] ? reasonText(r.code) : "no reason given");
            break;
        case Outcome::Unknown:
            say(now, Ink::Warning, 1, 2 * NoticeMs, label, " outcome unknown " MFDIG_DOT " check status");
            break;
        case Outcome::NoReply:
            say(now, Ink::Warning, 1, 2 * NoticeMs, "No reply " MFDIG_DOT " ", label, " outcome unknown");
            break;
        default:
            break;
    }
}

void Ui::onStopOutcome(std::uint32_t now) {
    const Request& r = link_.stopRequest();
    notice_.set = false;  // the outcome replaces "Stop sent"
    switch (r.outcome) {
        case Outcome::Ok:
            say(now, Ink::Ink, 2, NoticeMs, "Stop accepted by supervisor");
            break;
        case Outcome::Pending:
            say(now, Ink::Warning, 3, StopNoticeMs, "Stop pending", r.text[0] ? " " MFDIG_DOT " " : "", r.text);
            break;
        case Outcome::Refused:
            say(now, Ink::Fault, 3, StopNoticeMs, "Stop refused " MFDIG_DOT " ",
                r.text[0] ? r.text : r.code[0] ? reasonText(r.code) : "no reason given");
            break;
        default:
            say(now, Ink::Fault, 3, StopNoticeMs, "Stop unconfirmed " MFDIG_DASH " ", PhysicalStop);
            break;
    }
}

void Ui::poll(std::uint32_t now) {
    const bool live = link_.stateFresh(now);
    if (live != wasLive_) {
        wasLive_ = live;
        dirty_ = true;
    }
    for (Event e; (e = link_.next()) != Event::None;) {
        dirty_ = true;
        switch (e) {
            case Event::Linked: powerAccepted_ = Act::None; break;
            case Event::Lost:
                closeDialog(now, "Confirmation cancelled " MFDIG_DOT " link lost");
                editing_ = false;
                break;
            case Event::Epoch: closeDialog(now, "Confirmation cancelled " MFDIG_DOT " Pi restarted"); break;
            case Event::Snapshot: onSnapshot(now); break;
            case Event::AskReady: openDialog(now); break;
            case Event::Outcome: onOutcome(now); break;
            case Event::StopOutcome: onStopOutcome(now); break;
            case Event::PageReady: settle(now); break;
            default: break;
        }
    }
    if (screen_ == Screen::Confirm) {
        const Ask& a = link_.ask();
        if (!a.open) closeDialog(now, nullptr);
        else if (now - a.received >= a.ttlMs) closeDialog(now, "Confirmation expired");
    }
    if (down_ && !held_ && now - downAt_ >= HoldStopMs) {
        held_ = true;  // once at the threshold; the release is consumed
        stop(now);
        dirty_ = true;
    }
    if (notice_.set && !noticeActive(now)) {
        notice_.set = false;
        dirty_ = true;
    }
    link_.setScreen(screenCode(screen_));
    // Targets change only with state, freshness or input; skip the work otherwise.
    if (dirty_ || screen_ == Screen::Confirm) {
        dirty_ = false;
        settle(now);
        track(now);
    }
}

// ---------------------------------------------------------------------------
// View building

void Ui::buildHeader(View& v, std::uint32_t now) const {
    const bool live = link_.stateFresh(now);
    const Snapshot& s = link_.snapshot();
    copyText(v.header.host, link_.hostname()[0] ? link_.hostname() : MFDIG_EMDASH);
    if (live && s.clock >= 0) {
        Out o(v.header.clock);
        clock(o, s.clock);
    }
    v.header.bolt = live && s.undervoltage == Tri::Yes;
    if (live && s.relay != Tri::Unknown) v.header.power = s.relay == Tri::Yes ? 'e' : 'g';
    v.header.showNet = true;
    v.header.net = live ? s.net : Net::Unknown;
    v.header.dim = !live;
}

void Ui::buildTiles(View& v, std::uint32_t now, bool fault) const {
    const bool live = link_.stateFresh(now);
    const bool metricsLive = link_.metricsFresh(now);
    const Metrics& m = link_.metrics();
    const Snapshot& s = link_.snapshot();
    const History& h = link_.history();
    const HostInfo& host = link_.host();
    // Without a host group the configured range falls back to 15-60 C.
    const std::int32_t lo = host.rev ? host.tempLow : 150, hi = host.rev ? host.tempHigh : 600;
    const bool showMetrics = metricsLive || (!live && m.any);
    static const char* const labels[SeriesCount] = {"Box", "CPU", "RAM", "Free"};
    for (unsigned i = 0; i < SeriesCount; ++i) {
        TileView& t = v.tiles[i];
        copyText(t.label, labels[i]);
        t.fault = fault;
        t.dim = !live;
        Out o(t.value);
        switch (i) {
            case Box:
                if (link_.hasState()) temperature(o, s.th0);
                else o.s(MFDIG_EMDASH);
                break;
            case Cpu:
            case Ram: {
                const std::int32_t value = i == Cpu ? m.cpu : m.ram;
                if (showMetrics && value >= 0) o.u(std::uint32_t(value)).c('%');
                else o.s(MFDIG_EMDASH);
                break;
            }
            default:
                if (showMetrics) capacity(o, m.freeMb, m.totalMb);
                else o.s(MFDIG_EMDASH);
                break;
        }
        const std::int32_t low = i == Box ? lo : 0, high = i == Box ? hi : i == Free ? 1000 : 100;
        for (unsigned x = 0; x < ChartWidth; ++x) {
            t.column[x] = NoSample;
            const std::uint32_t back = ChartWidth - 1 - x;
            if (!h.any || back > h.last) continue;
            const std::uint16_t raw = h.at(i, h.last - back);
            if (raw == Gap) continue;
            const std::int32_t value = i == Box ? std::int32_t(static_cast<std::int16_t>(raw)) : std::int32_t(raw);
            std::int32_t y = ((value - low) * ChartHeight + (high - low) / 2) / (high - low);
            if (value < low || value > high) {
                t.clipped[x / 8] = std::uint8_t(t.clipped[x / 8] | (1u << (x % 8)));
                if (value < low) t.below = true;
                else t.above = true;
            }
            if (y < 0) y = 0;
            if (y > ChartHeight) y = ChartHeight;
            t.column[x] = std::uint8_t(y);
        }
        if (i == Box && link_.hasState() && s.setpoint != NoTemperature && s.setpoint >= lo && s.setpoint <= hi) {
            t.reference = true;
            t.referenceHeight = std::uint8_t(((s.setpoint - lo) * ChartHeight + (hi - lo) / 2) / (hi - lo));
            Out r(t.referenceLabel);
            r.u(std::uint32_t((s.setpoint + 5) / 10)).s(MFDIG_DEG);
        }
    }
}

void Ui::buildDashboard(View& v, std::uint32_t now) const {
    StatusView& st = v.status;
    JobRowView& jr = v.job;
    const Snapshot& s = link_.snapshot();
    const bool live = link_.stateFresh(now);
    const bool state = link_.hasState();
    bool fault = false;
    Out title(st.title), reason(st.reason);
    st.reasonInk = Ink::Secondary;
    if (link_.mismatch()) {
        title.s("VERSION MISMATCH");
        st.titleInk = Ink::Fault;
        reason.s("Pi protocol ").u(link_.peerProtocol()).s(" " MFDIG_DOT " panel protocol ").u(ProtocolMajor);
    } else if (!state) {
        title.s("CONNECTING");
        st.titleInk = Ink::Warning;
    } else if (!live) {
        st.titleInk = Ink::Warning;
        if (powerAccepted_ != Act::None && now - powerAt_ < PowerLossExpectedMs) {
            title.s(powerAccepted_ == Act::Reboot ? "PI REBOOTING" : "PI SHUTTING DOWN");
            reason.s("Link lost " MFDIG_DOT " power state unknown");
        } else {
            title.s("LINK LOST");
            reason.s("Last state ").s(phaseInfo(s.phase).title);
            if (s.percent >= 0) reason.s(" ").u(std::uint32_t(s.percent)).c('%');
            reason.s(" " MFDIG_DOT " not current");
        }
    } else if (s.faultCount || s.phase == Phase::Fault) {
        fault = true;
        st.band = true;
        st.titleInk = Ink::Fault;
        title.s("FAULT");
        if (s.faultCount) {
            title.s(" " MFDIG_DASH " ");
            upper(title, faultTitle(s.faults[0].klass));
            if (s.faultCount > 1) title.s(" +").u(s.faultCount - 1u);
        }
        reason.s(s.reason);
    } else {
        title.s(phaseInfo(s.phase).title);
        st.titleInk = phaseInk(s.phase);
        if (s.phase == Phase::Unknown && s.phaseWire[0] && !s.reason[0]) reason.s("Phase ").s(s.phaseWire);
        const bool paused = s.phase == Phase::Paused || s.phase == Phase::Pausing;
        if (s.percent >= 0) {
            Out(st.percent).u(std::uint32_t(s.percent)).c('%');
            const bool barFirst = s.phase == Phase::Capturing || s.phase == Phase::Complete;
            if (!s.reason[0] || barFirst) {
                st.bar = true;
                st.barPercent = std::uint8_t(s.percent);
                st.barInk = paused ? Ink::Warning : Ink::Accent;
            }
        }
        // Only the supervisor's reason. A disabled context action explains itself when pressed.
        if (!st.bar) reason.s(s.reason);
    }
    // Job row: a notice, a pending operation, the job, or the background queue.
    jr.dim = state && !live;
    if (noticeActive(now)) {
        jr.notice = true;
        copyText(jr.text, notice_.text);
        jr.ink = notice_.ink;
        jr.dim = false;
    } else if (live && s.pending != Act::None) {
        jr.notice = true;
        Out(jr.text).s(actInfo(s.pending).label).s(" pending");
        jr.ink = Ink::Secondary;
    } else if (state && s.job[0]) {
        jr.job = true;
        Out(jr.id).s("Job ").s(s.job);
        Out el(jr.elapsed);
        el.s("Elapsed ");
        if (s.elapsed >= 0) duration(el, s.elapsed);
        else el.s(MFDIG_EMDASH);
        if (jobRunning(s.phase) || !live) {
            Out eta(jr.eta);
            eta.s("ETA ");
            const bool paused = s.phase == Phase::Paused || s.phase == Phase::Pausing;
            if (live && !paused && s.eta >= 0) {
                clock(eta, s.eta);
                if (s.etaDays) eta.s(" +").u(s.etaDays).c('d');
            } else eta.s(MFDIG_EMDASH);
        }
        if (s.done >= 0) {
            Out t(jr.tiles);
            t.u(std::uint32_t(s.done));
            if (s.total >= 0) t.s(" / ").u(std::uint32_t(s.total));
            t.s(" tiles");
        }
    } else if (state) {
        Out q(jr.text);
        q.s("Background queue ");
        if (s.queue >= 0) q.u(std::uint32_t(s.queue));
        else q.s(MFDIG_EMDASH);
        jr.ink = Ink::Secondary;
    }
    buildTiles(v, now, fault);
}

void Ui::buildList(View& v, std::uint32_t now) const {
    ListView& l = v.list;
    Out t(l.title);
    t.s(screenTitle(screen_));
    const Snapshot& s = link_.snapshot();
    if (screen_ == Screen::Jog && jogAxis_ < 3 && s.axes[jogAxis_]) t.c(' ').c(s.axes[jogAxis_]);
    const unsigned n = rowCount(now);
    if (noticeActive(now)) {
        copyText(l.corner, notice_.text);
        l.cornerInk = notice_.ink;
    } else if (!link_.stateFresh(now)) {
        copyText(l.corner, link_.everLinked() ? "Link lost " MFDIG_DOT " not current" : "Not connected");
        l.cornerInk = Ink::Warning;
    } else if (n > VisibleRows && focus_ < n) {
        Out(l.corner).u(focus_ + 1).s(" / ").u(n);
        l.cornerInk = Ink::Secondary;
    }
    unsigned first = scroll_;
    if (focus_ < n) {
        if (focus_ < first) first = focus_;
        if (focus_ >= first + VisibleRows) first = focus_ + 1 - VisibleRows;
    }
    if (n <= VisibleRows) first = 0;
    else if (first > n - VisibleRows) first = n - VisibleRows;
    unsigned k = 0;
    for (; k < VisibleRows && first + k < n; ++k) {
        Row r;
        row(first + k, r, now);
        RowView& out = l.rows[k];
        out.icon = r.icon;
        out.iconInk = r.iconInk;
        copyText(out.label, r.label);
        copyText(out.value, r.value);
        out.labelInk = r.labelInk;
        out.valueInk = r.valueInk;
        out.kind = r.kind;
        out.focus = focus_ == first + k;
    }
    l.count = std::uint8_t(k);
}

void Ui::buildAlert(View& v, std::uint32_t now) const {
    AlertView& a = v.alert;
    const Snapshot& s = link_.snapshot();
    const Fault* f = nullptr;
    unsigned open = 0, position = 0;
    for (unsigned i = 0; i < s.faultCount; ++i) {
        const Fault& x = s.faults[i];
        if (x.acked || link_.locallyAcknowledged(x.id)) continue;
        ++open;
        if (x.id == alertId_) {
            f = &x;
            position = open;
        }
    }
    copyText(a.head, "FAULT");
    if (!f) {
        copyText(a.title, "Fault");
        return;
    }
    copyText(a.title, faultTitle(f->klass));
    copyText(a.detail, f->detail[0] ? f->detail : f->code);
    copyText(a.job, f->job);
    Out c(a.counter);
    c.s(f->code);
    if (f->time >= 0) {
        c.s(" " MFDIG_DOT " ");
        clock(c, f->time);
    }
    if (open > 1) c.s(" " MFDIG_DOT " ").u(position).s(" of ").u(open);
    if (noticeActive(now) && notice_.priority >= 2) {
        copyText(a.instruction, notice_.text);
        a.instructionInk = notice_.ink;
    } else {
        copyText(a.instruction, "Acknowledge to view status.");
        a.instructionInk = Ink::Fault;
    }
}

void Ui::buildDialog(View& v, std::uint32_t now) const {
    DialogView& d = v.dialog;
    copyText(d.title, screenTitle(dialogReturn_));
    if (dialogReturn_ == Screen::Dashboard) copyText(d.title, "Confirm");
    const Ask& a = link_.ask();
    copyText(d.question, a.question);
    for (unsigned i = 0; i < a.lines && i < AskLines; ++i) {
        copyText(d.line[i], a.line[i].text);
        d.lineInk[i] = a.line[i].level == 'w' ? Ink::Warning : a.line[i].level == 'b' ? Ink::Ink : Ink::Secondary;
    }
    if (noticeActive(now)) {
        copyText(d.note, notice_.text);
        d.noteInk = notice_.ink;
    }
}

void Ui::buildButtons(View& v, std::uint32_t now) const {
    ButtonView* b = v.buttons;
    const auto set = [](ButtonView& x, const char* label, char icon, ButtonStyle style) {
        copyText(x.label, label);
        x.icon = icon;
        x.style = style;
    };
    set(b[1], "Stop", 's', ButtonStyle::Stop);
    switch (screen_) {
        case Screen::Dashboard: {
            const Snapshot& s = link_.snapshot();
            const bool enabled = link_.stateFresh(now) && s.contextPermit.state == Permit::Enabled;
            if (!link_.hasState()) set(b[0], actInfo(Act::Lock).label, 0, ButtonStyle::Disabled);
            else set(b[0], actInfo(s.context).label, actionIcon(s.context), enabled ? ButtonStyle::Normal : ButtonStyle::Disabled);
            set(b[2], "Menu", 'm', ButtonStyle::Normal);
            break;
        }
        case Screen::Alert:
            set(b[0], "Acknowledge", 0, ButtonStyle::Normal);
            set(b[2], "Details", 0, ButtonStyle::Normal);
            break;
        case Screen::Confirm:
            set(b[0], "Cancel", 0, ButtonStyle::Normal);
            set(b[2], confirmLabel(link_.ask().action), 0, ButtonStyle::Normal);
            break;
        default:
            set(b[0], "Back", 'k', ButtonStyle::Normal);
            set(b[2], "Status", 0, ButtonStyle::Normal);
            break;
    }
    const unsigned n = rowCount(now);
    if (focus_ >= n && focus_ - n < 3) b[focus_ - n].focus = true;
}

void Ui::build(View& v, std::uint32_t now) const {
    std::memset(&v, 0, sizeof(v));
    buildHeader(v, now);
    switch (screen_) {
        case Screen::Dashboard:
            v.body = Body::Dashboard;
            buildDashboard(v, now);
            break;
        case Screen::Alert:
            v.body = Body::Alert;
            buildAlert(v, now);
            break;
        case Screen::Confirm:
            v.body = Body::Dialog;
            buildDialog(v, now);
            break;
        default:
            v.body = Body::List;
            buildList(v, now);
            break;
    }
    buildButtons(v, now);
}

bool splashing(const Link& link, std::uint32_t sinceBoot, bool touched) {
    return !touched && !link.hasState() && !link.mismatch() && sinceBoot < SplashMs;
}

void buildSplash(View& v, const Link& link) {
    std::memset(&v, 0, sizeof(v));
    v.body = Body::Splash;
    Out(v.splash.title).s("MICROFICHE DIGITIZER");
    Out(v.splash.subtitle).s("Select Mini V2 operator panel");
    Out f(v.splash.footer);
    f.s("Firmware ").s(link.firmware()).s(" " MFDIG_DOT " protocol ").u(ProtocolMajor).s(" " MFDIG_DOT " panel boot ");
    f.hex8(link.panelBoot());
}
}  // namespace mfdig::panel

