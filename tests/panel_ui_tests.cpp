// Input policy and screen checks: one step per detent, one action per click,
// hold-to-Stop, press identity, prompt invalidation, alerts and Stop everywhere.
#include "mfdig/panel/ui.hpp"
#include "panel_support.hpp"

#include <initializer_list>
#include <string>
#include <vector>

using namespace mfdig::panel;
using namespace mfdig::panel::test;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Bench {
    Link link{0x0000BEEF, "test"};
    Ui ui{link};
    Pi pi;
    View view;
    std::uint32_t now = 1000, rev = 0, stateAt = 0;
    bool live = true;  // the supervisor refreshes state every second
    std::vector<std::string> tx;
    SnapshotScript s;

    Bench() {
        linkUp(link, pi, now);
        state();
        tick(400);
    }
    void collect() {
        const std::string out = drain(link);
        std::size_t start = 0;
        for (std::size_t i = 0; i < out.size(); ++i)
            if (out[i] == '\n') {
                tx.push_back(out.substr(start, i + 1 - start));
                start = i + 1;
            }
    }
    void tick(std::uint32_t ms = 10) {
        const std::uint32_t end = now + ms;
        while (now < end) {
            now += std::min<std::uint32_t>(10, end - now);
            if (live && now - stateAt >= 1000) state();
            link.poll(now);
            ui.poll(now);
            collect();
        }
    }
    void state() {
        stateAt = now;
        feed(link, s.render(pi, ++rev), now);
        ui.poll(now);
        collect();
    }
    void send(const std::string& typeAndFields) {
        feed(link, pi.line(typeAndFields), now);
        ui.poll(now);
        collect();
    }
    // Keep the link fresh across long waits.
    void wait(std::uint32_t ms) {
        for (std::uint32_t t = 0; t < ms; t += 500) {
            tick(500);
            state();
        }
    }
    void click() {
        ui.press(now);
        tick(60);
        ui.release(now);
        tick(10);
    }
    void focus(unsigned index) {
        ui.turn(-100, now);
        ui.turn(int(index), now);
        tick(10);
    }
    void select(unsigned index) {
        focus(index);
        click();
        tick(300);
    }
    void hold() {
        ui.press(now);
        tick(HoldStopMs + 100);
        ui.release(now);
        tick(10);
    }
    int count(const std::string& part) const {
        int n = 0;
        for (const auto& line : tx)
            if (has(line, part)) ++n;
        return n;
    }
    std::string last(const std::string& part) const {
        for (auto it = tx.rbegin(); it != tx.rend(); ++it)
            if (has(*it, part)) return *it;
        return {};
    }
    std::string id(const std::string& line) const {
        const auto at = line.find(" id=");
        if (at == std::string::npos) return "0";
        return line.substr(at + 4, line.find(' ', at + 4) - at - 4);
    }
    void back() {  // footer Back: two left of the last focus position
        ui.turn(100, now);
        ui.turn(-2, now);
        tick(300);
        click();
        tick(300);
    }
    void status() {
        ui.turn(100, now);
        tick(300);
        click();
        tick(300);
    }
    const View& build() {
        ui.build(view, now);
        return view;
    }
    std::string notice() const { return ui.noticeText(now); }
};

void detentsAndClicks() {
    Bench b;
    CHECK(b.ui.screen() == Screen::Dashboard && b.ui.focus() == 0);
    b.ui.turn(1, b.now);
    CHECK(b.ui.focus() == 1);
    b.ui.turn(1, b.now);
    CHECK(b.ui.focus() == 2);
    b.ui.turn(1, b.now);
    CHECK(b.ui.focus() == 2);  // clamped, never wraps onto another control
    b.ui.turn(-1, b.now);
    CHECK(b.ui.focus() == 1);
    b.ui.turn(-7, b.now);
    CHECK(b.ui.focus() == 0);
    // One click, one request. A second click while awaiting a reply sends nothing.
    b.tick(20);
    b.click();
    CHECK(b.count(" a=load ") == 1);
    b.click();
    CHECK(b.count(" a=load ") == 1 && has(b.notice(), "Waiting for reply"));
    // No reply in 2 s: outcome unknown, never retransmitted.
    b.wait(2500);
    CHECK(b.count(" a=load ") == 1 && has(b.notice(), "outcome unknown"));
    // Turning never sends anything.
    const auto before = b.count("PR ");
    for (int i = 0; i < 20; ++i) b.ui.turn(i % 2 ? 1 : -1, b.now);
    b.tick(20);
    CHECK(b.count("PR ") == before);
    // A held knob does not move focus.
    b.focus(0);
    b.ui.press(b.now);
    b.ui.turn(2, b.now);
    CHECK(b.ui.focus() == 0);
    b.ui.release(b.now);
}

void holdToStop() {
    Bench b;
    b.ui.press(b.now);
    b.tick(HoldStopMs - 10);
    CHECK(b.count(" a=stop ") == 0);
    b.tick(10);
    CHECK(b.count(" a=stop ") == 1 && has(b.notice(), "Stop sent"));
    // The supervisor's reply settles the notice.
    b.send("RES ref=" + b.id(b.last(" a=stop ")) + " r=ok");
    CHECK(has(b.notice(), "Stop accepted"));
    b.wait(2000);
    CHECK(b.count(" a=stop ") == 1);  // once per press
    b.ui.release(b.now);
    b.tick(10);
    CHECK(b.count(" a=load ") == 0);  // the release is consumed
    // A short press is an ordinary click.
    b.tick(300);
    b.click();
    CHECK(b.count(" a=load ") == 1 && b.count(" a=stop ") == 1);
    // A Stop without any reply is reported unconfirmed.
    b.hold();
    b.wait(2500);
    CHECK(b.count(" a=stop ") == 2 && has(b.notice(), "Stop unconfirmed"));
}

void pressIdentity() {
    Bench b;
    // The supervisor changes the context action under a held knob.
    b.ui.press(b.now);
    b.tick(50);
    b.s.st = "ph=presented pct=- rs=\"Load fiche and clear bed ^d Start allows automatic motion\" net=srv uv=0 clk=1423 ag=1 ld=1A pa=-";
    b.s.ac1 = "ctx=start ce=1 home=0 load=0 unload=1 clear=0 ret=0 jog=0";
    b.state();
    b.tick(50);
    b.ui.release(b.now);
    b.tick(10);
    CHECK(b.count("PR ") == 0);
    // A new press right after the change is void until the target has settled.
    b.click();
    CHECK(b.count("PR ") == 0);
    b.tick(ArmDelayMs);
    b.click();
    CHECK(b.count(" a=start ") == 1);
    const View& v = b.build();
    CHECK(std::string(v.status.title) == "IDLE " MFDIG_DASH " READY");
    CHECK(has(v.status.reason, "Start allows automatic motion"));
}

void disabledReasons() {
    Bench b;
    b.s.st = "ph=nothomed pct=- rs=- net=srv uv=0 clk=1423 ag=1 ld=- pa=-";
    b.s.ac1 = "ctx=home ce=relay home=relay load=home unload=home clear=0 ret=home jog=home";
    b.s.ac2 = "ron=1 rof=relon warm=relay cool=0 abt=nojob rbt=1 sdn=1";
    b.s.mc = "rly=0 th=228 sp=- er=- bm=off bl=0 li=0 sat=0 lit=0 cut=-";
    b.state();
    b.tick(300);
    const View& v = b.build();
    CHECK(v.buttons[0].style == ButtonStyle::Disabled && std::string(v.buttons[0].label) == "Home");
    // The header shows main board power; the status line carries only the supervisor's reason.
    CHECK(v.header.power == 'g' && !v.status.reason[0]);
    b.click();  // explains, then routes to Machine with the relay row focused; sends nothing
    CHECK(b.count("PR ") == 0 && b.ui.screen() == Screen::Machine && b.ui.focus() == 0);
    CHECK(has(b.notice(), "Home unavailable") && has(b.notice(), "Relay is off"));
    const View& off = b.build();
    CHECK(std::string(off.list.rows[0].label) == "Relay" && std::string(off.list.rows[0].value) == "Off");
    b.tick(300);
    b.click();  // the relay row toggles: off asks for on
    CHECK(b.count(" a=ron ") == 1 && b.count(" a=rof ") == 0);
    b.send("RES ref=" + b.id(b.last(" a=ron ")) + " r=ok");
    b.s.mc = "rly=1 th=412 sp=450 er=- bm=auto bl=0 li=0 sat=0 lit=0 cut=-";
    b.s.ac2 = "ron=relon rof=job warm=relay cool=0 abt=nojob rbt=1 sdn=1";
    b.state();
    b.tick(300);
    const View& on = b.build();
    CHECK(on.header.power == 'e' && std::string(on.list.rows[0].value) == "On " MFDIG_DOT " Job active");
    b.click();  // on asks for off, which the supervisor does not permit now
    CHECK(b.count(" a=rof ") == 0 && has(b.notice(), "Relay off unavailable") && has(b.notice(), "Job active"));
    // Disabled list actions explain themselves and send nothing.
    b.focus(1);  // Warmup (disabled: relay)
    b.tick(300);
    b.click();
    CHECK(b.count(" a=warm ") == 0 && has(b.notice(), "Warmup unavailable") && has(b.notice(), "Relay is off"));
    const View& m = b.build();
    CHECK(std::string(m.list.rows[1].label) == "Warmup" && std::string(m.list.rows[1].value) == "Relay is off");
    CHECK(std::string(m.list.rows[2].label) == "Cooldown" && std::string(m.list.rows[2].value) == "Unavailable");
    // A locked context reports why.
    b.s.ac1 = "ctx=lock ce=fault home=fault load=fault unload=fault clear=fault ret=fault jog=fault";
    b.state();
    b.status();
    CHECK(b.ui.screen() == Screen::Dashboard);
    b.focus(0);
    b.tick(300);
    b.click();
    CHECK(b.count("PR ") == 1 && has(b.notice(), "Locked " MFDIG_DOT " Fault active"));
}

void navigateToPower(Bench& b) {
    b.select(2);  // Menu
    CHECK(b.ui.screen() == Screen::Menu);
    b.select(4);  // System
    CHECK(b.ui.screen() == Screen::System);
    b.select(2);  // Power
    CHECK(b.ui.screen() == Screen::Power);
}

std::string ask(Bench& b, const std::string& key, unsigned ttl = 20) {
    const std::string ref = b.id(b.last(" a=rbt "));
    b.send("ASK ref=" + ref + " k=" + key + " a=rbt ttl=" + std::to_string(ttl) + " n=2 q=\"Reboot mfdig-t01?\"");
    b.send("ASL k=" + key + " i=1 lv=n x=\"No active job or movement\"");
    b.send("ASL k=" + key + " i=2 lv=w x=\"The panel will lose contact with the Pi.\"");
    return ref;
}

void confirmations() {
    Bench b;
    navigateToPower(b);
    b.select(1);  // Reboot Pi
    CHECK(b.count(" a=rbt ") == 1);
    ask(b, "A1");
    CHECK(b.ui.screen() == Screen::Confirm && b.ui.focus() == 0);  // defaults to Cancel
    const View& v = b.build();
    CHECK(v.body == Body::Dialog && std::string(v.dialog.title) == "System / Power");
    CHECK(std::string(v.dialog.question) == "Reboot mfdig-t01?" && v.dialog.lineInk[1] == Ink::Warning);
    CHECK(std::string(v.buttons[0].label) == "Cancel" && std::string(v.buttons[2].label) == "Reboot");
    b.tick(300);
    b.click();
    CHECK(b.ui.screen() == Screen::Power && b.count(" k=000000A1 y=0 ") == 1);

    // A phase change invalidates the prompt.
    b.select(1);
    ask(b, "A2");
    CHECK(b.ui.screen() == Screen::Confirm);
    b.s.st = "ph=homing pct=- rs=- net=srv uv=0 clk=1424 ag=1 ld=- pa=-";
    b.state();
    CHECK(b.ui.screen() == Screen::Power && b.count(" k=000000A2 y=0 ") == 1 && has(b.notice(), "state changed"));
    b.s = SnapshotScript();
    b.state();

    // Expiry.
    b.tick(300);
    b.select(1);
    ask(b, "A3", 2);
    b.wait(2000);
    CHECK(b.ui.screen() == Screen::Power && has(b.notice(), "expired"));

    // A press that began before the prompt opened never confirms it.
    b.tick(300);
    b.select(1);
    b.focus(4);  // footer Status: a press on it must not land on the dialog
    b.ui.press(b.now);
    ask(b, "A4");
    b.tick(60);
    b.ui.release(b.now);
    b.tick(10);
    CHECK(b.ui.screen() == Screen::Confirm && b.count(" k=000000A4 ") == 0);
    // A fault takes over and cancels the prompt.
    b.s.faults = {"id=31 k=mem c=RAM_LOW t=142400 ak=0 a=\"RAM available 41 MB\""};
    b.state();
    CHECK(b.ui.screen() == Screen::Alert && b.count(" k=000000A4 y=0 ") == 1);
    b.tick(300);
    b.click();  // acknowledge
    CHECK(b.count(" f=31 ") >= 1 && b.ui.screen() == Screen::Dashboard && b.ui.focus() == 2);
    b.s.faults.clear();
    b.state();

    // Link loss cancels a prompt; a confirmed reboot makes the loss expected.
    navigateToPower(b);
    b.select(1);
    ask(b, "A5");
    b.live = false;
    b.tick(3000);
    CHECK(b.link.state() == LinkState::Hello && b.ui.screen() == Screen::Power);
    feed(b.link, b.pi.hello(0x0000BEEF, 0xE0000001, 0xB0000001), b.now);
    b.live = true;
    b.state();
    b.tick(300);
    b.select(1);
    ask(b, "A6");
    b.focus(2);
    b.tick(300);
    b.click();  // Confirm
    CHECK(b.count(" k=000000A6 y=1 ") == 1 && b.ui.screen() == Screen::Power);
    b.send("RES ref=" + b.id(b.last(" k=000000A6 y=1 ")) + " r=ok");
    CHECK(has(b.notice(), "Reboot Pi accepted"));
    b.status();
    b.live = false;
    b.tick(3100);
    const View& lost = b.build();
    CHECK(std::string(lost.status.title) == "PI REBOOTING" && lost.header.dim);
}

// The supervisor refuses unsafe power actions (here a mock host). The panel shows the
// reason, never retransmits, and a Pi restart closes an open prompt without answering it.
void powerRefusals() {
    Bench b;
    b.s.st = "ph=capturing pct=37 rs=- net=srv uv=0 clk=1424 ag=1 ld=1A pa=-";
    b.s.jb = "id=\"scan-0042\" el=400 eta=1530 dn=37 tt=100 q=0";
    b.s.ac1 = "ctx=pause ce=1 home=job load=job unload=job clear=job ret=job jog=job";
    b.s.ac2 = "ron=job rof=job warm=job cool=job abt=1 rbt=job sdn=job";
    b.state();
    navigateToPower(b);
    const int before = b.count("PR ");
    b.select(1);  // Reboot Pi, not permitted during a job: explained, nothing sent
    CHECK(b.count("PR ") == before && has(b.notice(), "Job active"));
    // Permitted in the snapshot but refused when asked: a job arrived meanwhile.
    b.s.ac2 = "ron=0 rof=1 warm=1 cool=0 abt=nojob rbt=1 sdn=1";
    b.state();
    b.tick(300);
    b.select(2);  // Shut down Pi
    CHECK(b.count(" a=sdn ") == 1);
    b.send("RES ref=" + b.id(b.last(" a=sdn ")) + " r=err c=job x=\"Job scan-0043 accepted\"");
    CHECK(b.ui.screen() == Screen::Power && has(b.notice(), "Shut down Pi refused") &&
          has(b.notice(), "Job scan-0043 accepted"));
    // Refused after confirmation: the prompt is gone and nothing else happens.
    b.tick(300);
    b.select(1);
    ask(b, "B1");
    b.focus(2);
    b.tick(300);
    b.click();  // Confirm
    CHECK(b.count(" k=000000B1 y=1 ") == 1);
    b.send("RES ref=" + b.id(b.last(" k=000000B1 y=1 ")) + " r=err c=helper");
    CHECK(b.ui.screen() == Screen::Power && has(b.notice(), "Reboot Pi refused"));
    b.wait(3000);
    CHECK(b.count(" a=rbt ") == 1 && b.count(" a=sdn ") == 1 && b.count(" y=1 ") == 1);
    // A Pi restart while a prompt is open closes it without answering into the new session.
    b.tick(300);
    b.select(1);
    ask(b, "B2");
    CHECK(b.ui.screen() == Screen::Confirm);
    Pi fresh;
    feed(b.link, fresh.hello(0x0000BEEF, 0xE0000002, 0xB0000002), b.now);
    b.pi = fresh;
    b.tick(10);
    CHECK(b.ui.screen() != Screen::Confirm && b.count(" k=000000B2 ") == 0);
    b.state();
    b.tick(300);
    CHECK(b.link.state() == LinkState::Linked && b.ui.screen() != Screen::Confirm);
}

// The boot splash ends on time, on the first input, on supervisor state or on a version mismatch.
void bootSplash() {
    Link fresh{0x0000BEEF, "test"};
    CHECK(splashing(fresh, 0, false) && splashing(fresh, SplashMs - 1, false));
    CHECK(!splashing(fresh, SplashMs, false) && !splashing(fresh, 10, true));
    View v;
    buildSplash(v, fresh);
    CHECK(v.body == Body::Splash && has(v.splash.footer, "test") && has(v.splash.footer, "0000BEEF"));
    Bench b;  // bound and holding state
    CHECK(!splashing(b.link, 0, false));
    Link old{0x0000BEEF, "test"};
    Pi pi;
    feed(old, pi.line("HELLO pv=1 pm=0 pb=0000BEEF ep=00000001 hb=0 hn=pi bv=1"), 10);
    old.poll(10);
    CHECK(old.mismatch() && !splashing(old, 10, false));
}

void alerts() {
    Bench b;
    b.select(2);  // Menu
    // A press that began before a fault never acknowledges it.
    b.ui.press(b.now);
    b.s.st = "ph=fault pct=- rs=\"Light off ^d Cooling active\" net=srv uv=0 clk=1424 ag=1 ld=- pa=-";
    b.s.ac1 = "ctx=lock ce=fault home=fault load=fault unload=fault clear=fault ret=fault jog=fault";
    b.s.faults = {"id=41 k=temp c=TH0_HIGH t=142310 ak=0 a=\"Box 52.3^oC ^d Light off ^d Cooling active\" b=\"Job scan-0042 ^d Capture interrupted\""};
    b.state();
    CHECK(b.ui.screen() == Screen::Alert && b.ui.focus() == 0);
    b.tick(60);
    b.ui.release(b.now);
    b.tick(10);
    CHECK(b.count("ACK ") == 0 && b.ui.screen() == Screen::Alert);
    const View& v = b.build();
    CHECK(v.body == Body::Alert && std::string(v.alert.title) == "Over temperature");
    CHECK(has(v.alert.counter, "TH0_HIGH") && std::string(v.buttons[0].label) == "Acknowledge");
    // Details and back.
    b.focus(2);
    b.tick(300);
    b.click();
    CHECK(b.ui.screen() == Screen::Faults);
    b.back();
    CHECK(b.ui.screen() == Screen::Alert);
    b.focus(0);
    b.tick(300);
    b.click();
    CHECK(b.count(" f=41 ") == 1 && b.ui.screen() == Screen::Dashboard && b.ui.focus() == 2);
    const View& d = b.build();
    CHECK(d.status.band && has(d.status.title, "FAULT " MFDIG_DASH " OVER TEMPERATURE") && d.tiles[0].fault);
    // The supervisor records the acknowledgement; the red dashboard stays.
    b.s.faults = {"id=41 k=temp c=TH0_HIGH t=142310 ak=1"};
    b.state();
    CHECK(b.ui.screen() == Screen::Dashboard);
    // Another occurrence alerts again, even of the same class.
    b.s.faults.push_back("id=42 k=temp c=TH0_HIGH t=142500 ak=0");
    b.state();
    CHECK(b.ui.screen() == Screen::Alert);
    CHECK(has(b.build().status.title, "") && std::string(b.build().alert.counter).find("1 of") == std::string::npos);
    // Stop from the alert.
    b.focus(1);
    b.tick(300);
    b.click();
    CHECK(b.count(" a=stop ") == 1 && b.ui.screen() == Screen::Alert);
}

void stopEverywhere() {
    // Hold-to-Stop from every screen, once each.
    Bench b;
    int expected = 0;
    const auto holdHere = [&](Screen s) {
        CHECK(b.ui.screen() == s);
        b.hold();
        ++expected;
        CHECK(b.count(" a=stop ") == expected && has(b.notice(), "Stop sent"));
        CHECK(b.ui.screen() == s || s == Screen::Confirm);
        b.send("RES ref=" + b.id(b.last(" a=stop ")) + " r=ok");
        b.tick(300);
    };
    holdHere(Screen::Dashboard);
    b.select(2);
    holdHere(Screen::Menu);
    for (const auto& path : std::vector<std::pair<unsigned, Screen>>{
             {0, Screen::Movement}, {1, Screen::Machine}, {2, Screen::Job}, {3, Screen::Messages}, {4, Screen::System}}) {
        b.select(path.first);
        holdHere(path.second);
        if (path.second == Screen::Movement) {
            b.select(6);  // Jog X
            holdHere(Screen::Jog);
            b.back();
        }
        if (path.second == Screen::Job) {
            b.select(8);  // Datasets
            holdHere(Screen::Datasets);
            b.back();
        }
        if (path.second == Screen::System) {
            for (unsigned i = 0; i < 3; ++i) {
                b.select(i);
                holdHere(i == 0 ? Screen::Pi : i == 1 ? Screen::Panel : Screen::Power);
                b.back();
            }
        }
        b.back();
        CHECK(b.ui.screen() == Screen::Menu);
    }
    // Stop from a confirmation: sent first, the prompt is cancelled.
    b.select(4);
    b.select(2);
    b.select(1);
    ask(b, "B1");
    CHECK(b.ui.screen() == Screen::Confirm);
    b.focus(1);
    b.tick(300);
    b.click();
    ++expected;
    CHECK(b.count(" a=stop ") == expected && b.ui.screen() == Screen::Power);
    // The Stop frame precedes the cancellation on the wire.
    std::size_t stopAt = 0, cancelAt = 0;
    for (std::size_t i = 0; i < b.tx.size(); ++i) {
        if (has(b.tx[i], " a=stop ")) stopAt = i;
        if (has(b.tx[i], " k=000000B1 y=0 ")) cancelAt = i;
    }
    CHECK(stopAt && cancelAt && stopAt < cancelAt);

    // Without a link, Stop still goes out and the panel says it is unconfirmed.
    Bench c;
    c.live = false;
    c.tick(3100);
    CHECK(c.link.state() == LinkState::Hello);
    c.click();  // context action: refused locally
    CHECK(c.count(" a=load ") == 0 && has(c.notice(), "Link lost"));
    c.focus(1);
    c.tick(300);
    c.click();
    CHECK(c.count(" a=stop ") == 1 && has(c.notice(), "Stop unconfirmed"));
    CHECK(has(c.build().job.text, "Stop unconfirmed"));
}

void jogging() {
    Bench b;
    b.select(2);  // Menu
    b.select(0);  // Movement
    const View& m = b.build();
    CHECK(std::string(m.list.rows[0].value) == "X 0.00  Z 0.00 mm");
    b.select(7);  // Jog Z
    CHECK(b.ui.screen() == Screen::Jog);
    // The heartbeat names the open screen.
    b.tick(1100);
    CHECK(has(b.last("HB "), " s=jog *"));
    // Step editing: click to edit, one detent per step, click to finish.
    b.select(1);
    CHECK(b.ui.editing());
    b.ui.turn(1, b.now);
    b.ui.turn(5, b.now);  // clamps at the largest offered step
    b.tick(20);
    b.click();
    CHECK(!b.ui.editing());
    const View& j = b.build();
    CHECK(std::string(j.list.rows[1].value) == "1 mm");
    CHECK(std::string(j.list.rows[2].label) == "Move Z" && !j.list.rows[2].value[0] && j.list.count == 3);
    // Rotation alone never moves: over the Move row it only changes focus.
    b.ui.turn(1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 0 && b.ui.focus() == 2);
    b.ui.turn(1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 0 && b.ui.focus() == 3);
    b.select(2);  // Move Z: press to start jogging
    CHECK(b.ui.editing() && b.count(" a=jog ") == 0);
    CHECK(has(b.build().list.rows[2].value, "turn"));
    // Left is minus, right is plus; one step per request, whatever the detent count.
    b.ui.turn(-3, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog r=") == 1 && has(b.last(" a=jog "), " ax=Z d=-100 *"));
    // Detents while the move is unanswered are dropped, never queued.
    b.ui.turn(1, b.now);
    b.ui.turn(1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 1 && has(b.notice(), "Waiting for reply"));
    b.send("RES ref=" + b.id(b.last(" a=jog ")) + " r=ok");
    b.ui.turn(1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 2 && has(b.last(" a=jog "), " ax=Z d=100 *"));
    b.send("RES ref=" + b.id(b.last(" a=jog ")) + " r=ok");
    // A direction the supervisor does not offer is refused locally.
    b.s.mv = "pt=1 px=0 py=0 pz=-100 ax=XZ sx=10,100,1000 sz=10,100 jx=b jz=p";
    b.state();
    b.ui.turn(-1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 2 && has(b.notice(), "Direction unavailable"));
    // Press to finish: rotation moves focus again.
    b.click();
    CHECK(!b.ui.editing());
    b.ui.turn(1, b.now);
    b.tick(20);
    CHECK(b.count(" a=jog ") == 2 && b.ui.focus() == 3);
    // Holding the knob while jogging sends Stop and ends jogging.
    b.select(2);
    CHECK(b.ui.editing());
    b.hold();
    CHECK(b.count(" a=stop ") == 1 && !b.ui.editing());
    // Untrusted position reads Unknown.
    b.s.mv = "pt=0 px=- py=- pz=- ax=XZ sx=10,100,1000 sz=10,100 jx=0 jz=0";
    b.state();
    CHECK(std::string(b.build().list.rows[0].value) == "Unknown");
}

void dashboards() {
    Bench b;
    View v = b.build();
    CHECK(std::string(v.status.title) == "IDLE " MFDIG_DASH " READY" && !v.status.bar);
    CHECK(std::string(v.job.text) == "Background queue 0" && !v.job.job);
    CHECK(std::string(v.header.host) == "mfdig-t01" && std::string(v.header.clock) == "14:23");
    b.s.jb = "id=- q=-";
    b.state();
    v = b.build();
    CHECK(std::string(v.job.text) == "Background queue " MFDIG_EMDASH);
    b.s.st = "ph=capturing pct=37 rs=- net=lan uv=1 clk=1424 ag=1 ld=1A pa=-";
    b.s.jb = "id=\"scan-2026-12-18-0042\" el=4004 eta=1530 etd=1 dn=1300 tt=3510 q=2";
    b.s.ac1 = "ctx=pause ce=1 home=job load=job unload=job clear=job ret=job jog=job";
    b.state();
    v = b.build();
    CHECK(std::string(v.status.title) == "CAPTURING" && std::string(v.status.percent) == "37%" && v.status.bar);
    CHECK(std::string(v.job.id) == "Job scan-2026-12-18-0042" && std::string(v.job.elapsed) == "Elapsed 1:06:44");
    CHECK(std::string(v.job.eta) == "ETA 15:30 +1d" && std::string(v.job.tiles) == "1300 / 3510 tiles");
    CHECK(v.header.bolt && v.header.net == Net::Lan && std::string(v.buttons[0].label) == "Pause");
    b.s.st = "ph=paused pct=37 rs=\"Paused by operator\" net=srv uv=0 clk=1425 ag=1 ld=1A pa=-";
    b.state();
    v = b.build();
    CHECK(!v.status.bar && std::string(v.status.reason) == "Paused by operator" && std::string(v.job.eta) == "ETA " MFDIG_EMDASH);
    b.s.st = "ph=complete pct=100 rs=- net=srv uv=0 clk=1530 ag=1 ld=1A pa=-";
    b.state();
    v = b.build();
    CHECK(std::string(v.status.percent) == "100%" && v.status.barPercent == 100 && !v.job.eta[0]);
    // Metrics feed the tiles; stale metrics show unknown rather than old values.
    b.send("MET b=500 th=412 sp=450 cpu=62 ram=48 sf=38000 st=64000");
    v = b.build();
    CHECK(std::string(v.tiles[1].value) == "62%" && std::string(v.tiles[3].value) == "38 / 64 GB");
    CHECK(v.tiles[1].column[ChartWidth - 1] == (62 * ChartHeight + 50) / 100 && v.tiles[1].column[0] == NoSample);
    CHECK(std::string(v.tiles[0].value) == "41.2 " MFDIG_DEG "C" && v.tiles[0].reference);
    b.wait(MetricStaleMs);
    v = b.build();
    CHECK(std::string(v.tiles[1].value) == MFDIG_EMDASH);
    // Server offline is not a panel link loss.
    b.s.st = "ph=offline pct=- rs=\"Server offline\" net=off uv=0 clk=1531 ag=1 ld=- pa=-";
    b.s.jb = "id=- q=3";
    b.state();
    v = b.build();
    CHECK(std::string(v.status.title) == "IDLE " MFDIG_DASH " SERVER OFFLINE" && v.header.net == Net::Off && !v.header.dim);
    b.live = false;
    b.tick(3000);
    v = b.build();
    CHECK(std::string(v.status.title) == "LINK LOST" && v.header.net == Net::Unknown && v.job.dim && v.tiles[0].dim);
    CHECK(v.buttons[0].style == ButtonStyle::Disabled);
}
}  // namespace

void uiTests() {
    detentsAndClicks();
    holdToStop();
    pressIdentity();
    disabledReasons();
    confirmations();
    alerts();
    stopEverywhere();
    jogging();
    dashboards();
    powerRefusals();
    bootSplash();
}
