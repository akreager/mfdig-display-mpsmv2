#pragma once
// Panel copy of supervisor state. The panel renders it and never infers
// machine policy, readiness, position or progress from it.
#include <cstddef>
#include <cstdint>
#include <cstring>

// Panel-only glyphs in string literals (single CP1252/Latin-1 bytes).
#define MFDIG_DASH "\x96"
#define MFDIG_DOT "\xB7"
#define MFDIG_EMDASH "\x97"
#define MFDIG_DEG "\xB0"
#define MFDIG_ELLIPSIS "\x85"

namespace mfdig::panel {

constexpr unsigned HostLen = 32, JobLen = 48, ReasonLen = 60, CodeLen = 20, FaultTextLen = 48;
constexpr unsigned MaxFaults = 4, AskLines = 4, AskTextLen = 60, MessageLen = 64, PageSize = 5;
constexpr unsigned HistoryLength = 181;  // 15 min at 5 s: 180 intervals, 181 endpoints
constexpr std::uint32_t BucketSeconds = 5;
constexpr std::uint16_t Gap = 0x8000;  // history sentinel for a missing sample

enum class Tri : std::uint8_t { Unknown, No, Yes };
enum class Net : std::uint8_t { Unknown, Server, Lan, Off };

// Supervisor phases (wire token in parentheses in the protocol note).
enum class Phase : std::uint8_t {
    Unknown, NoAgent, NotHomed, Homing, Presenting, Returning, Ready, Presented, Waiting, Offline,
    Preparing, Warmup, Capturing, Pausing, Paused, Resuming, Finalizing, Complete, Unloaded,
    Stopping, Stopped, Incomplete, Fault, Count
};

// Operator intents. Lock and Busy are context labels that never send.
enum class Act : std::uint8_t {
    None, Stop, Home, Load, Start, Cancel, Pause, Resume, Unload, Clear, Return, Jog,
    RelayOn, RelayOff, Warmup, Cooldown, Abort, Reboot, Shutdown, Lock, Busy, Count
};

struct PhaseInfo { const char* wire; const char* title; };
struct ActInfo { const char* wire; const char* label; };

const PhaseInfo& phaseInfo(Phase p);
const ActInfo& actInfo(Act a);
Phase phaseFromWire(const char* token);
Act actFromWire(const char* token);
// Operator text for a disabled-reason code; unknown codes keep their code.
const char* reasonText(const char* code);
const char* faultTitle(const char* klass);

enum class Permit : std::uint8_t { Hidden, Enabled, Disabled };
struct Permission {
    Permit state = Permit::Hidden;
    char reason[9] = {};
};

struct Fault {
    std::uint32_t id = 0;
    char klass[9] = {}, code[CodeLen + 1] = {};
    std::int32_t time = -1;  // seconds after local midnight
    bool acked = false;
    char detail[FaultTextLen + 1] = {}, job[FaultTextLen + 1] = {};
};

// One atomic state group (ST JB AC1 AC2 MV MC FL* END).
struct Snapshot {
    std::uint32_t rev = 0;
    // ST
    Phase phase = Phase::Unknown;
    char phaseWire[12] = {};
    std::int8_t percent = -1;
    char reason[ReasonLen + 1] = {};
    Net net = Net::Unknown;
    Tri undervoltage = Tri::Unknown;
    std::int32_t clock = -1;  // seconds after local midnight
    Tri agent = Tri::Unknown;
    std::uint32_t load = 0;   // 0 = no load
    bool loadKnown = false;
    Act pending = Act::None;  // supervisor-confirmed pending operation
    // JB
    char job[JobLen + 1] = {};  // empty = no job
    std::int32_t elapsed = -1, eta = -1, done = -1, total = -1, queue = -1;
    std::uint8_t etaDays = 0;
    // AC1 / AC2
    Act context = Act::Lock;
    Permission contextPermit;
    Permission permit[std::size_t(Act::Count)];
    // MV
    Tri trusted = Tri::Unknown;
    std::int32_t position[3] = {0, 0, 0};
    bool positionKnown[3] = {false, false, false};
    char axes[4] = {};
    std::uint16_t steps[3][3] = {};
    std::uint8_t stepCount[3] = {};
    std::uint8_t directions[3] = {};  // bit 1 positive, bit 2 negative
    // MC
    Tri relay = Tri::Unknown;
    std::int32_t th0 = -100000, setpoint = -100000, error = -100000;  // deci-C, -100000 unknown
    char blowerMode[10] = {};
    std::int32_t blower = -1, light = -1;
    Tri saturated = Tri::Unknown, lightOn = Tri::Unknown;
    char cutoff[CodeLen + 1] = {};
    // FL
    Fault faults[MaxFaults];
    std::uint8_t faultCount = 0;

    const Permission& permission(Act a) const { return permit[std::size_t(a)]; }
};

// Slow host group (H1 H2 H3 CF HEND), every 5 s.
struct HostInfo {
    std::uint32_t rev = 0;
    std::uint8_t ip[4] = {};
    bool ipKnown = false;
    char iface[9] = {};
    Tri peer = Tri::Unknown;
    std::int32_t uptime = -1, cpu = -1, load100 = -1, soc = -100000;
    std::uint32_t throttled = 0;
    bool throttledKnown = false;
    std::int32_t undervoltageCount = -1;  // events since boot, counted by the supervisor
    std::int32_t memAvail = -1, memTotal = -1, cmaFree = -1, cmaTotal = -1;
    std::int32_t rootFree = -1, rootTotal = -1, bulkFree = -1, bulkTotal = -1, tiles = -1;
    char image[33] = {}, supervisor[17] = {};
    Tri agent = Tri::Unknown;
    std::int32_t agentAge = -1;
    std::int32_t tempLow = 150, tempHigh = 600;  // deci-C chart range
    std::uint32_t volume = 0;
    bool volumeKnown = false;
    char volumePath[25] = {};
};

enum Series : std::uint8_t { Box = 0, Cpu = 1, Ram = 2, Free = 3, SeriesCount = 4 };

// Fixed-size rings keyed by supervisor 5 s buckets; a missing sample holds Gap.
struct History {
    std::uint16_t value[SeriesCount][HistoryLength];
    std::uint32_t last = 0;  // newest bucket written
    bool any = false;
    History() { clear(); }
    void clear();
    void clearSeries(unsigned s);
    // Move the window so that bucket b is newest. Returns false for a
    // discontinuity (b before the window), which clears everything.
    void advance(std::uint32_t b);
    bool inWindow(std::uint32_t b) const { return any && b <= last && last - b < HistoryLength; }
    std::uint16_t at(unsigned s, std::uint32_t b) const { return value[s][b % HistoryLength]; }
    void set(unsigned s, std::uint32_t b, std::uint16_t v) { value[s][b % HistoryLength] = v; }
};

// Current metric values from the newest MET. The supervisor sends "-" for a
// metric whose own source is stale; MET silence makes every metric stale.
struct Metrics {
    std::int32_t th0 = -100000, setpoint = -100000, cpu = -1, ram = -1;
    std::int64_t freeMb = -1, totalMb = -1;
    std::uint32_t received = 0;  // panel millis of the newest MET
    bool any = false;
};

struct Message {
    std::uint32_t id = 0;
    std::int32_t time = -1;
    char level = 'i';
    char code[CodeLen + 1] = {};
    char text[MessageLen + 1] = {};
};
struct DatasetEntry {
    char id[41] = {};
    char state[6] = {};
    char detail[41] = {};
};
enum class PageKind : std::uint8_t { None, Messages, Datasets };
struct Page {
    PageKind kind = PageKind::None;
    std::uint16_t offset = 0, total = 0;
    std::uint8_t count = 0;
    bool valid = false;
    Message messages[PageSize];
    DatasetEntry datasets[PageSize];
};

struct AskLine { char level = 'n'; char text[AskTextLen + 1] = {}; };
struct Ask {
    bool open = false, complete = false;
    std::uint32_t key = 0;
    std::uint16_t ref = 0;
    Act action = Act::None;
    std::uint32_t ttlMs = 0, received = 0;
    std::uint8_t lines = 0, have = 0;
    char question[AskTextLen + 1] = {};
    AskLine line[AskLines];
    // Binding captured when the dialog opens.
    std::uint32_t epoch = 0, load = 0;
    char job[JobLen + 1] = {};
};

template <std::size_t N>
inline void copyText(char (&out)[N], const char* in) {
    std::size_t i = 0;
    for (; in && in[i] && i + 1 < N; ++i) out[i] = in[i];
    out[i] = 0;
}
}  // namespace mfdig::panel
