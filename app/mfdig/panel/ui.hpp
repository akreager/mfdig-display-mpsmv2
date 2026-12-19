#pragma once
// Operator input policy and screen content. Shared by firmware and host tests.
// The UI renders supervisor state and sends intents; it never decides machine policy.
#include "link.hpp"
#include "view.hpp"

namespace mfdig::panel {

constexpr std::uint32_t HoldStopMs = 800;  // continuous press from any screen issues Stop once
constexpr std::uint32_t ArmDelayMs = 250;  // a press must start after its target settled
constexpr std::uint32_t NoticeMs = 4000, StopNoticeMs = 15000;
constexpr std::uint32_t SplashMs = 2500;  // longest boot splash; ends early on input or state

enum class Screen : std::uint8_t {
    Dashboard, Alert, Confirm, Menu, Movement, Jog, Machine, Job, Datasets, Messages, System, Pi, Panel,
    Power, Faults, Count
};

// One list row as the UI sees it. Built on demand, one row at a time.
struct Row {
    RowKind kind = RowKind::Info;
    char icon = 0;
    Ink iconInk = Ink::Ink;
    char label[MessageLen + 1] = {};
    char value[JobLen + 24] = {};
    Ink labelInk = Ink::Ink, valueInk = Ink::Secondary;
    Act action = Act::None;
    Screen next = Screen::Dashboard;
    std::int32_t arg = 0;  // axis index, signed jog distance or page offset
    bool enabled = true;
    char reason[9] = {};
};

class Ui {
public:
    explicit Ui(Link& link);
    void turn(int detents, std::uint32_t now);
    void press(std::uint32_t now);
    void release(std::uint32_t now);
    void poll(std::uint32_t now);
    void build(View& v, std::uint32_t now) const;

    Screen screen() const { return screen_; }
    unsigned focus() const { return focus_; }
    bool editing() const { return editing_; }
    const char* noticeText(std::uint32_t now) const { return noticeActive(now) ? notice_.text : ""; }

private:
    // What a release would act on. A click needs the same target as its press.
    struct Target {
        Screen screen = Screen::Dashboard;
        std::uint8_t slot = 0;
        Act action = Act::None;
        RowKind kind = RowKind::Info;
        std::int32_t arg = 0;
        bool enabled = false, stop = false;
        bool operator==(const Target& o) const {
            if (stop || o.stop) return stop == o.stop;
            return screen == o.screen && slot == o.slot && action == o.action && kind == o.kind &&
                   arg == o.arg && enabled == o.enabled;
        }
        bool operator!=(const Target& o) const { return !(*this == o); }
    };
    struct Notice {
        char text[ReasonLen + 40] = {};
        Ink ink = Ink::Secondary;
        std::uint32_t until = 0;
        std::uint8_t priority = 0;
        bool set = false;
    };

    bool list() const;
    unsigned rows(Screen s, unsigned want, Row* out, std::uint32_t now) const;
    unsigned rowCount(std::uint32_t now) const;
    bool row(unsigned index, Row& out, std::uint32_t now) const;
    unsigned focusCount(std::uint32_t now) const;
    Target target(std::uint32_t now) const;
    void track(std::uint32_t now);
    void settle(std::uint32_t now);
    void open(Screen s, std::uint32_t now, unsigned focus = 0);
    void back(std::uint32_t now);
    void click(std::uint32_t now);
    void activate(const Row& r, std::uint32_t now);
    void request(Act a, std::uint32_t now, char axis = 0, std::int32_t distance = 0);
    void jog(int sign, std::uint32_t now);
    void stop(std::uint32_t now);
    void say(std::uint32_t now, Ink ink, std::uint8_t priority, std::uint32_t ms, const char* a,
             const char* b = nullptr, const char* c = nullptr);
    bool noticeActive(std::uint32_t now) const { return notice_.set && std::int32_t(notice_.until - now) > 0; }
    void onSnapshot(std::uint32_t now);
    void onOutcome(std::uint32_t now);
    void onStopOutcome(std::uint32_t now);
    void openDialog(std::uint32_t now);
    void closeDialog(std::uint32_t now, const char* why);
    const Fault* alertFault() const;
    void requestPage(std::uint32_t now, std::uint16_t offset);

    void buildHeader(View& v, std::uint32_t now) const;
    void buildDashboard(View& v, std::uint32_t now) const;
    void buildTiles(View& v, std::uint32_t now, bool fault) const;
    void buildList(View& v, std::uint32_t now) const;
    void buildAlert(View& v, std::uint32_t now) const;
    void buildDialog(View& v, std::uint32_t now) const;
    void buildButtons(View& v, std::uint32_t now) const;
    const char* screenTitle(Screen s) const;

    Link& link_;
    Screen screen_ = Screen::Dashboard;
    unsigned focus_ = 0, scroll_ = 0;
    std::uint8_t memory_[std::size_t(Screen::Count)] = {};
    bool editing_ = false, dirty_ = true, wasLive_ = false;
    std::uint8_t jogAxis_ = 0, jogStep_[3] = {};
    // Press tracking
    bool down_ = false, valid_ = false, held_ = false;
    std::uint32_t downAt_ = 0, targetSince_ = 0;
    Target pressed_, last_;
    // Context
    Notice notice_;
    Screen dialogReturn_ = Screen::Dashboard;
    Act dialogAction_ = Act::None;
    Phase dialogPhase_ = Phase::Unknown;
    std::uint32_t dialogLoad_ = 0, dialogEpoch_ = 0;
    char dialogJob_[JobLen + 1] = {};
    Screen requestFrom_ = Screen::Dashboard;
    std::uint32_t alertId_ = 0;
    bool faultsFromAlert_ = false;
    Act powerAccepted_ = Act::None;  // Reboot or Shutdown accepted: link loss is expected
    std::uint32_t powerAt_ = 0;
    PageKind pageKind_ = PageKind::None;
    std::uint16_t pageOffset_ = 0;
};
// The boot splash never hides supervisor state, a version mismatch or the operator's first input.
bool splashing(const Link& link, std::uint32_t sinceBoot, bool touched);
void buildSplash(View& v, const Link& link);
}  // namespace mfdig::panel
