#include "model.hpp"

namespace mfdig::panel {
namespace {
const PhaseInfo phases[] = {
    {"", "UNKNOWN STATE"},
    {"noagent", "NO AGENT"},
    {"nothomed", "IDLE " MFDIG_DASH " NOT HOMED"},
    {"homing", "HOMING"},
    {"present", "PRESENTING BED"},
    {"return", "RETURNING BED"},
    {"ready", "IDLE " MFDIG_DASH " READY"},
    {"presented", "IDLE " MFDIG_DASH " READY"},
    {"waiting", "IDLE " MFDIG_DASH " WAITING"},
    {"offline", "IDLE " MFDIG_DASH " SERVER OFFLINE"},
    {"preparing", "PREPARING"},
    {"warmup", "WARMING UP"},
    {"capturing", "CAPTURING"},
    {"pausing", "PAUSING"},
    {"paused", "PAUSED"},
    {"resuming", "RESUMING"},
    {"finalizing", "FINALIZING"},
    {"complete", "COMPLETE"},
    {"unloaded", "IDLE " MFDIG_DASH " READY"},
    {"stopping", "STOPPING"},
    {"stopped", "STOPPED"},
    {"incomplete", "INCOMPLETE"},
    {"fault", "FAULT"},
};
static_assert(sizeof(phases) / sizeof(phases[0]) == std::size_t(Phase::Count), "phase table");

const ActInfo acts[] = {
    {"", ""},
    {"stop", "Stop"},
    {"home", "Home"},
    {"load", "Load"},
    {"start", "Start"},
    {"cancel", "Cancel"},
    {"pause", "Pause"},
    {"resume", "Resume"},
    {"unload", "Unload"},
    {"clear", "Bed clear"},
    {"ret", "Return bed"},
    {"jog", "Jog"},
    {"ron", "Relay on"},
    {"rof", "Relay off"},
    {"warm", "Warmup"},
    {"cool", "Cooldown"},
    {"abt", "Abort job"},
    {"rbt", "Reboot Pi"},
    {"sdn", "Shut down Pi"},
    {"lock", "Locked"},
    {"busy", "Busy"},
};
static_assert(sizeof(acts) / sizeof(acts[0]) == std::size_t(Act::Count), "action table");

struct Pair { const char* code; const char* text; };
const Pair reasons[] = {
    {"relay", "Relay is off"},
    {"relon", "Relay is on"},
    {"home", "Not homed"},
    {"job", "Job active"},
    {"disp", "Dispatch pending"},
    {"move", "Machine moving"},
    {"fault", "Fault active"},
    {"srv", "Server offline"},
    {"pres", "Bed presented"},
    {"npres", "Bed not presented"},
    {"light", "Light is on"},
    {"cool", "Cooling not finished"},
    {"stage", "Packaging or staging"},
    {"xfer", "Transfer in progress"},
    {"write", "Writes in progress"},
    {"nojob", "No job"},
    {"npause", "Job not paused"},
    {"ncal", "Not calibrated"},
    {"busy", "Busy"},
    {"hot", "Box too hot"},
    {"unsafe", "Unsafe state"},
    {"unk", "State unknown"},
    {"link", "Link lost"},
    {"pol", "Not permitted"},
    {"nsup", "Not supported"},
    {"pend", "Request pending"},
    {"helper", "Host helper not verified"},
    {"agent", "No agent"},
    {"limit", "At travel limit"},
    {"dir", "Direction unavailable"},
};
const Pair faultTitles[] = {
    {"temp", "Over temperature"},
    {"sens", "Thermal sensor"},
    {"mem", "Memory"},
    {"hb", "Heartbeat lost"},
    {"stor", "Storage"},
    {"cam", "Camera"},
    {"mot", "Motion"},
    {"rly", "Relay cutoff"},
    {"light", "Light off timeout"},
    {"link", "Server link lost"},
    {"power", "Power"},
};

bool same(const char* a, const char* b) { return std::strcmp(a, b) == 0; }
}  // namespace

const PhaseInfo& phaseInfo(Phase p) {
    return phases[std::size_t(p) < std::size_t(Phase::Count) ? std::size_t(p) : 0];
}
const ActInfo& actInfo(Act a) {
    return acts[std::size_t(a) < std::size_t(Act::Count) ? std::size_t(a) : 0];
}
Phase phaseFromWire(const char* token) {
    for (std::size_t i = 1; i < std::size_t(Phase::Count); ++i)
        if (same(phases[i].wire, token)) return Phase(i);
    return Phase::Unknown;
}
Act actFromWire(const char* token) {
    for (std::size_t i = 1; i < std::size_t(Act::Count); ++i)
        if (same(acts[i].wire, token)) return Act(i);
    return Act::None;
}
const char* reasonText(const char* code) {
    for (const auto& r : reasons)
        if (same(r.code, code)) return r.text;
    return code;
}
const char* faultTitle(const char* klass) {
    for (const auto& f : faultTitles)
        if (same(f.code, klass)) return f.text;
    return "Fault";
}

void History::clear() {
    for (auto& series : value)
        for (auto& v : series) v = Gap;
    any = false;
    last = 0;
}
void History::clearSeries(unsigned s) {
    for (auto& v : value[s]) v = Gap;
}
void History::advance(std::uint32_t b) {
    if (!any) {
        any = true;
        last = b;
        return;
    }
    if (b == last) return;
    if (b < last) {  // time discontinuity: separate histories
        clear();
        any = true;
        last = b;
        return;
    }
    if (b - last >= HistoryLength) {
        for (unsigned s = 0; s < SeriesCount; ++s) clearSeries(s);
    } else {
        for (std::uint32_t x = last + 1; x != b; ++x)
            for (unsigned s = 0; s < SeriesCount; ++s) set(s, x, Gap);
    }
    for (unsigned s = 0; s < SeriesCount; ++s) set(s, b, Gap);
    last = b;
}
}  // namespace mfdig::panel
