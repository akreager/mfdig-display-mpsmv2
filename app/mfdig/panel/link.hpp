#pragma once
// Panel side of protocol 2. Owns framing, the HELLO binding, atomic state and
// host groups, freshness, history rings, request tracking and transmission.
#include "model.hpp"
#include "wire.hpp"

namespace mfdig::panel {

constexpr std::uint16_t ProtocolMajor = 2, ProtocolMinor = 0;
constexpr std::uint32_t HelloEveryMs = 1000, HeartbeatEveryMs = 1000, StaleMs = 3000,
                        ReplyMs = 2000, MetricStaleMs = 15000, HostStaleMs = 15000, AckRepeatMs = 1000;
// Panel capabilities in HELLO: hold-to-stop gesture, paged messages and datasets, jog.
constexpr std::uint32_t Capabilities = 0x1 | 0x4 | 0x8 | 0x10;

struct Counters {
    std::uint32_t frames = 0, badCrc = 0, overlong = 0, malformed = 0, ignored = 0, rejected = 0,
                  noReply = 0, txDropped = 0, gaps = 0;
};

enum class LinkState : std::uint8_t { Hello, Syncing, Linked };
enum class Outcome : std::uint8_t { None, Waiting, Ok, Pending, Refused, Unknown, NoReply, Asked };
enum class Event : std::uint8_t {
    None, Linked, Lost, Epoch, Snapshot, Host, AskReady, Outcome, StopOutcome, PageReady, Mismatch
};

struct Request {
    bool active = false;
    std::uint16_t id = 0;
    Act action = Act::None;
    std::uint32_t sent = 0;
    Outcome outcome = Outcome::None;
    char code[CodeLen + 1] = {};
    char text[ReasonLen + 1] = {};
};

// Two bounded queues of whole frames. Stop goes first at the next frame boundary.
class TxQueue {
public:
    bool push(string_view line, bool priority);
    std::size_t take(char* out, std::size_t max);
    bool idle() const { return !current_ && !normal_.count && !urgent_.count; }

private:
    struct Slot { std::uint8_t length; char bytes[MaxLine]; };
    template <unsigned N> struct Ring {
        Slot slot[N];
        std::uint8_t head = 0, count = 0;
        bool push(string_view line);
    };
    Ring<6> normal_;
    Ring<2> urgent_;
    const Slot* current_ = nullptr;
    bool currentUrgent_ = false;
    std::uint8_t sent_ = 0;
};

class Link {
public:
    Link(std::uint32_t panelBoot, const char* firmware);
    void receive(char byte, std::uint32_t now);
    void poll(std::uint32_t now);
    Event next();  // drain one UI event

    // Link status
    LinkState state() const { return state_; }
    bool everLinked() const { return everLinked_; }
    bool mismatch() const { return mismatch_; }
    std::uint16_t peerProtocol() const { return peerProtocol_; }
    bool stateFresh(std::uint32_t now) const { return state_ == LinkState::Linked && now - committedAt_ < StaleMs; }
    bool hostFresh(std::uint32_t now) const { return hostValid_ && stateFresh(now) && now - hostAt_ < HostStaleMs; }
    bool metricsFresh(std::uint32_t now) const { return metrics_.any && stateFresh(now) && now - metrics_.received < MetricStaleMs; }
    std::uint32_t lastStateAge(std::uint32_t now) const { return now - committedAt_; }
    bool hasState() const { return hasState_; }
    std::uint32_t epoch() const { return epoch_; }
    std::uint32_t panelBoot() const { return panelBoot_; }
    std::uint32_t hostBoot() const { return hostBoot_; }
    const char* hostname() const { return hostname_; }
    const char* bridgeVersion() const { return bridge_; }
    const char* firmware() const { return firmware_; }
    const Counters& counters() const { return counters_; }
    // Loader-test branch only: set once an accepted LDR has been answered.
    bool loaderRequested() const { return loader_; }
    void setScreen(const char* code) { copyText(screen_, code); }

    // Supervisor data (last committed; check freshness before trusting it)
    const Snapshot& snapshot() const { return committed_; }
    const HostInfo& host() const { return host_; }
    const History& history() const { return history_; }
    const Metrics& metrics() const { return metrics_; }
    const Page& page() const { return page_; }
    const Ask& ask() const { return ask_; }

    // Requests. Only one action or answer awaits a reply at a time; Stop never waits.
    bool canRequest() const { return state_ == LinkState::Linked && !request_.active; }
    std::uint16_t press(Act action, std::uint32_t now, char axis = 0, std::int32_t distance = 0);
    std::uint16_t stop(std::uint32_t now);
    bool answer(bool yes, std::uint32_t now);
    void dismissAsk() { ask_ = Ask{}; }
    void acknowledge(std::uint32_t fault, std::uint32_t now);
    bool locallyAcknowledged(std::uint32_t fault) const;
    bool requestPage(PageKind kind, std::uint16_t offset, std::uint32_t now);
    bool pageLoading() const { return pageRequest_.active; }
    const Request& request() const { return request_; }
    const Request& stopRequest() const { return stop_; }

    TxQueue& tx() { return tx_; }

private:
    struct Group {
        bool active = false, bad = false;
        std::uint32_t rev = 0;
        std::uint8_t frames = 0, seen = 0;
    };
    void frame(const Frame& f, std::uint32_t now);
    void hello(const Frame& f, std::uint32_t now);
    void stateFrame(const Frame& f, std::uint32_t now);
    void hostFrame(const Frame& f, std::uint32_t now);
    void metricFrame(const Frame& f, std::uint32_t now);
    void historyFrame(const Frame& f);
    void pageFrame(const Frame& f);
    void askFrame(const Frame& f, std::uint32_t now);
    void resultFrame(const Frame& f);
    void loaderFrame(const Frame& f);
    bool loaderAllowed() const;
    void lose(std::uint32_t now);
    void emit(Event e);
    std::uint16_t nextId();
    void sendHello();
    void sendHeartbeat();
    bool send(Writer& w, bool urgent = false);
    void resolve(Request& r, Outcome o, const char* code, const char* text, Event e);
    void beginWriter(Writer& w, const char* type);

    LineReader reader_;
    Frame frame_;
    TxQueue tx_;
    Counters counters_;
    LinkState state_ = LinkState::Hello;
    bool everLinked_ = false, mismatch_ = false, hasState_ = false, hostValid_ = false;
    std::uint16_t peerProtocol_ = 0, txSeq_ = 0, rxSeq_ = 0, nextId_ = 0;
    bool rxSeqKnown_ = false;
    std::uint32_t panelBoot_, epoch_ = 0, hostBoot_ = 0;
    bool hostBootKnown_ = false, volumeSeen_ = false, volumeKnown_ = false;
    std::uint32_t volume_ = 0;
    std::uint32_t lastHello_ = 0, lastBeat_ = 0, committedAt_ = 0, hostAt_ = 0, syncedAt_ = 0;
    bool started_ = false, loader_ = false;
    char hostname_[HostLen + 1] = {}, bridge_[17] = {}, firmware_[13] = {}, screen_[6] = "dash";

    Group stateGroup_, hostGroup_;
    Snapshot staged_, committed_;
    HostInfo hostStaged_, host_;
    History history_;
    Metrics metrics_;
    Page page_, pageStaged_;
    Ask ask_;
    Request request_, stop_, pageRequest_;
    PageKind pageKind_ = PageKind::None;
    std::uint16_t pageOffset_ = 0;
    std::uint32_t acked_[8] = {};
    std::uint8_t ackedNext_ = 0;
    std::uint32_t lastAckRepeat_ = 0;

    Event events_[16];
    std::uint8_t eventHead_ = 0, eventCount_ = 0;
};
}  // namespace mfdig::panel
