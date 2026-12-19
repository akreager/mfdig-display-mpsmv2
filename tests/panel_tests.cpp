// Host checks for the HW1.5 operator panel: framing, link binding, snapshot
// atomicity, freshness, requests, history, and (below) the UI input policy.
#include "mfdig/panel/link.hpp"
#include "panel_support.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace mfdig::panel;
using namespace mfdig::panel::test;

int failures = 0, checks = 0;

namespace {
std::vector<std::string> split(const std::string& stream) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (std::size_t i = 0; i < stream.size(); ++i)
        if (stream[i] == '\n') { out.push_back(stream.substr(start, i + 1 - start)); start = i + 1; }
    return out;
}
bool has(const std::string& line, const std::string& part) { return line.find(part) != std::string::npos; }
std::vector<Event> events(Link& link) {
    std::vector<Event> out;
    for (Event e; (e = link.next()) != Event::None;) out.push_back(e);
    return out;
}
bool saw(const std::vector<Event>& list, Event e) {
    for (Event x : list) if (x == e) return true;
    return false;
}

void wireBasics() {
    CHECK(crc16("123456789") == 0x29B1);  // CRC-16/CCITT-FALSE check value
    Writer w;
    w.begin("PR", 65535);
    w.hex("pb", 0x1234ABCD);
    w.number("id", 7);
    w.token("a", "start");
    w.signedNumber("d", -2500);
    w.text("x", "Bed clear");
    CHECK(w.finish());
    const std::string line(w.line());
    CHECK(line.rfind("PR 65535 pb=1234ABCD id=7 a=start d=-2500 x=\"Bed clear\" *", 0) == 0);
    CHECK(line.back() == '\n' && line.size() <= MaxLine);

    LineReader reader;
    LineReader::Event e = LineReader::Event::None;
    for (char c : line) e = reader.feed(c);
    CHECK(e == LineReader::Event::Line);
    Frame f;
    CHECK(f.parse(reader.body()));
    CHECK(f.is("PR") && f.seq == 65535 && f.count == 5);
    std::uint32_t pb = 0;
    std::int32_t d = 0;
    char text[16];
    CHECK(readHex(f, "pb", pb) == Got::Ok && pb == 0x1234ABCD);
    CHECK(readI32(f, "d", -10000, 10000, d) == Got::Ok && d == -2500);
    CHECK(readText(f, "x", text, sizeof(text)) == Got::Ok && std::string(text) == "Bed clear");
    CHECK(readText(f, "a", text, sizeof(text)) == Got::Bad);  // token where text expected
    CHECK(readToken(f, "x", text, sizeof(text)) == Got::Bad);  // text where token expected
    CHECK(readU32(f, "zz", 5, pb) == Got::Missing);

    // Writer refuses bodies over the limit and characters outside the alphabet.
    Writer big;
    big.begin("HB", 1);
    big.text("x", std::string(200, 'a'));
    CHECK(!big.finish());
    Writer quote;
    quote.begin("HB", 1);
    quote.text("x", "a\"b");
    CHECK(!quote.finish());
    Writer space;
    space.begin("HB", 1);
    space.token("x", "a b");
    CHECK(!space.finish());
}

LineReader::Event feedLine(LineReader& r, const std::string& bytes) {
    LineReader::Event last = LineReader::Event::None;
    for (char c : bytes) {
        const auto e = r.feed(c);
        if (e != LineReader::Event::None) last = e;
    }
    return last;
}

void readerLimits() {
    LineReader r;
    // 193-byte body: exactly 200 bytes with trailer and LF.
    std::string body = "HB 1 x=";
    body += std::string(MaxBody - body.size(), 'a');
    CHECK(body.size() == MaxBody);
    const std::string exact = framed(body);
    CHECK(exact.size() == MaxLine);
    CHECK(feedLine(r, exact) == LineReader::Event::Line);
    CHECK(r.body().size() == MaxBody);
    // One more byte is overlong; the reader recovers at the next LF.
    CHECK(feedLine(r, framed(body + "a")) == LineReader::Event::Overlong);
    CHECK(feedLine(r, framed("HB 2 s=dash")) == LineReader::Event::Line);
    // A long run of noise without LF is dropped, then the next line parses.
    for (int i = 0; i < 5000; ++i) r.feed('z');
    CHECK(r.feed('\n') == LineReader::Event::Overlong);
    CHECK(feedLine(r, framed("HB 3 s=dash")) == LineReader::Event::Line);
    // Bad CRC, lower-case hex, CRLF and a control byte are rejected.
    std::string bad = framed("HB 4 s=dash");
    bad[bad.size() - 2] = bad[bad.size() - 2] == '0' ? '1' : '0';
    CHECK(feedLine(r, bad) == LineReader::Event::BadCrc);
    std::string lower = framed("HB 5 s=dash");
    bool lowered = false;
    for (std::size_t i = lower.size() - 5; i < lower.size() - 1; ++i)
        if (lower[i] >= 'A' && lower[i] <= 'F') { lower[i] = char(lower[i] + 32); lowered = true; }
    if (lowered) CHECK(feedLine(r, lower) == LineReader::Event::Malformed);
    std::string crlf = framed("HB 6 s=dash");
    crlf.insert(crlf.size() - 1, "\r");
    CHECK(feedLine(r, crlf) == LineReader::Event::Malformed);
    CHECK(feedLine(r, framed(std::string("HB 7 x=\"a") + char(1) + "\"")) == LineReader::Event::Malformed);
    CHECK(feedLine(r, framed(std::string("HB 7 x=\"a") + char(0xB0) + "\"")) == LineReader::Event::Malformed);
    CHECK(feedLine(r, "\n") == LineReader::Event::Malformed);
    CHECK(feedLine(r, framed("HB 8 s=dash")) == LineReader::Event::Line);
}

void frameGrammar() {
    Frame f;
    CHECK(f.parse("HB 1"));
    CHECK(f.parse("HB 1 a=1 b=\"x y\" c=-"));
    CHECK(f.count == 3 && f.fields[1].quoted && f.fields[1].value == "x y");
    CHECK(f.parse("HB 1 x=\"\""));                  // empty text is allowed
    CHECK(!f.parse("HB"));                          // no sequence
    CHECK(!f.parse("HB 65536"));                    // sequence out of range
    CHECK(!f.parse("HB -1"));
    CHECK(!f.parse("hb 1"));                        // type is upper case
    CHECK(!f.parse("TOOLONG 1"));
    CHECK(!f.parse("HB 1 a=1 a=2"));                // duplicate key
    CHECK(!f.parse("HB 1 A=1"));                    // key is lower case
    CHECK(!f.parse("HB 1 abcdefg=1"));              // key too long
    CHECK(!f.parse("HB 1 a="));                     // empty token
    CHECK(!f.parse("HB 1 a=1 "));                   // trailing space
    CHECK(!f.parse("HB 1 a=1  b=2"));               // double space
    CHECK(!f.parse("HB 1 a=\"x"));                  // unterminated text
    CHECK(!f.parse("HB 1 a=\"x\"b"));               // text glued to the next field
    CHECK(!f.parse("HB 1 a=x;y"));                  // token alphabet
    std::string many = "HB 1";
    for (int i = 0; i < 25; ++i) many += " k" + std::to_string(i) + "=1";
    CHECK(!f.parse(many));                          // more than 24 fields

    CHECK(f.parse("HB 1 x=\"20^o ^d ^n ^m ^e ^^\" y=\"^q\" z=\"abc^\""));
    char out[32];
    CHECK(readText(f, "x", out, sizeof(out)) == Got::Ok);
    CHECK(std::string(out) == "20\xB0 \xB7 \x96 \x97 \x85 ^");
    CHECK(readText(f, "y", out, sizeof(out)) == Got::Bad);
    CHECK(readText(f, "z", out, sizeof(out)) == Got::Bad);
    char tiny[4];
    CHECK(readText(f, "x", tiny, sizeof(tiny)) == Got::Bad);  // never truncates silently

    std::int32_t clock = 0;
    CHECK(f.parse("HB 1 a=2359 b=235960 c=0000 d=123"));
    CHECK(readClock(f, "a", false, clock) == Got::Ok && clock == 23 * 3600 + 59 * 60);
    CHECK(readClock(f, "b", true, clock) == Got::Bad);
    CHECK(readClock(f, "c", false, clock) == Got::Ok && clock == 0);
    CHECK(readClock(f, "d", false, clock) == Got::Bad);
    std::uint32_t big = 0;
    CHECK(f.parse("HB 1 a=4294967295 b=4294967296 c=00012 d=0x1"));
    CHECK(readU32(f, "a", 0xffffffffu, big) == Got::Ok && big == 0xffffffffu);
    CHECK(readU32(f, "b", 0xffffffffu, big) == Got::Bad);
    CHECK(readU32(f, "c", 100, big) == Got::Ok && big == 12);
    CHECK(readU32(f, "d", 100, big) == Got::Bad);
}

void helloAndSync() {
    Link link(0xA1B2C3D4, "panel-test");
    Pi pi;
    link.poll(1000);
    auto out = split(drain(link));
    CHECK(out.size() == 1 && has(out[0], "HELLO 0 pv=2 pm=0 pb=A1B2C3D4 fw=\"panel-test\" cap="));
    CHECK(link.state() == LinkState::Hello && !link.canRequest());
    link.poll(1500);
    CHECK(drain(link).empty());
    link.poll(2000);
    CHECK(has(drain(link), "HELLO 1 "));

    // State before HELLO and a HELLO for another panel boot are ignored.
    feed(link, SnapshotScript().render(pi, 1), 2010);
    CHECK(!link.hasState());
    feed(link, pi.hello(0x11111111, 0xFFFF0001, 0xB00B0001), 2020);
    CHECK(link.state() == LinkState::Hello);
    feed(link, pi.hello(0xA1B2C3D4, 0xFFFF0001, 0xB00B0001), 2030);
    CHECK(link.state() == LinkState::Syncing);
    CHECK(std::string(link.hostname()) == "mfdig-t01");
    auto ev = events(link);
    CHECK(saw(ev, Event::Epoch));
    link.poll(2040);  // the first heartbeat goes out immediately
    out = split(drain(link));
    CHECK(out.size() == 1 && has(out[0], "HB 2 pb=A1B2C3D4 ep=FFFF0001 r=- h=- s=dash"));

    feed(link, SnapshotScript().render(pi, 7), 2100);
    CHECK(link.state() == LinkState::Linked && link.hasState() && link.snapshot().rev == 7);
    CHECK(link.snapshot().phase == Phase::Ready && link.snapshot().context == Act::Load);
    CHECK(link.snapshot().contextPermit.state == Permit::Enabled);
    CHECK(link.snapshot().permission(Act::Unload).state == Permit::Disabled);
    CHECK(std::string(link.snapshot().permission(Act::Unload).reason) == "npres");
    CHECK(link.snapshot().permission(Act::Clear).state == Permit::Disabled);
    CHECK(link.snapshot().permission(Act::Clear).reason[0] == 0);
    CHECK(link.snapshot().permission(Act::Reboot).state == Permit::Enabled);
    CHECK(std::string(link.snapshot().axes) == "XZ" && link.snapshot().stepCount[0] == 3);
    CHECK(link.snapshot().steps[2][1] == 100 && link.snapshot().directions[1] == 0);
    CHECK(link.snapshot().th0 == 412 && link.snapshot().clock == 14 * 3600 + 23 * 60);
    ev = events(link);
    CHECK(saw(ev, Event::Linked) && saw(ev, Event::Snapshot));
    CHECK(link.canRequest() && link.stateFresh(2100));

    // A repeated HELLO for the same epoch changes nothing.
    feed(link, pi.hello(0xA1B2C3D4, 0xFFFF0001, 0xB00B0001), 2200);
    CHECK(link.state() == LinkState::Linked && link.hasState());

    // A new epoch drops the binding: nothing is trusted until a fresh snapshot.
    feed(link, pi.hello(0xA1B2C3D4, 0xFFFF0002, 0xB00B0001), 2300);
    CHECK(link.state() == LinkState::Syncing && !link.hasState() && !link.canRequest());
    CHECK(saw(events(link), Event::Epoch));
    // Without a snapshot the panel returns to HELLO after 3 s.
    link.poll(5299);
    CHECK(link.state() == LinkState::Syncing);
    link.poll(5300);
    CHECK(link.state() == LinkState::Hello && saw(events(link), Event::Lost));

    // An incompatible protocol version is reported, never bound.
    Link other(0x00000001, "panel-test");
    other.poll(0);
    drain(other);
    feed(other, framed("HELLO 0 pv=3 pm=0 pb=00000001 ep=00000009 hb=00000001 hn=\"x\""), 10);
    CHECK(other.state() == LinkState::Hello && other.mismatch() && other.peerProtocol() == 3);
    CHECK(saw(events(other), Event::Mismatch));
    // Epoch zero is invalid.
    feed(other, framed("HELLO 1 pv=2 pm=0 pb=00000001 ep=00000000 hb=00000001 hn=\"x\""), 20);
    CHECK(other.state() == LinkState::Hello && other.counters().rejected == 1);
}

void snapshotAtomicity() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    SnapshotScript s;
    feed(link, s.render(pi, 10), 1100);
    CHECK(link.snapshot().rev == 10);
    const auto rejected = link.counters().rejected;

    // Mixed revisions: the partial group is dropped, the new one lacks frames.
    SnapshotScript mixed;
    mixed.st = "ph=capturing pct=37 net=srv uv=0 clk=1424 ag=1 ld=1A";
    std::string stream = pi.line("ST r=11 " + mixed.st) + pi.line("JB r=12 " + mixed.jb) +
                         pi.line("AC1 r=12 " + mixed.ac1) + pi.line("AC2 r=12 " + mixed.ac2) +
                         pi.line("MV r=12 " + mixed.mv) + pi.line("MC r=12 " + mixed.mc) + pi.line("END r=12 n=5");
    feed(link, stream, 1200);
    CHECK(link.snapshot().rev == 10 && link.snapshot().phase == Phase::Ready);
    CHECK(link.counters().rejected == rejected + 2);

    // Missing frame, duplicate frame, wrong count, bad field: all rejected whole.
    std::string missing = s.render(pi, 13);
    missing.erase(missing.find("MV "), missing.find('\n', missing.find("MV ")) + 1 - missing.find("MV "));
    feed(link, missing, 1300);
    CHECK(link.snapshot().rev == 10);
    SnapshotScript dup;
    dup.faults = {"id=5 k=temp c=TH0_HIGH t=142300 ak=0 a=\"TH0 61.2^oC\"",
                  "id=5 k=temp c=TH0_HIGH t=142300 ak=0"};
    feed(link, dup.render(pi, 14), 1310);
    CHECK(link.snapshot().rev == 10);
    feed(link, s.render(pi, 15, 1), 1320);  // END n off by one
    CHECK(link.snapshot().rev == 10);
    SnapshotScript badField;
    badField.st = "ph=ready pct=101 net=srv";
    feed(link, badField.render(pi, 16), 1330);
    CHECK(link.snapshot().rev == 10);
    SnapshotScript badContext;
    badContext.ac1 = "ctx=stop ce=1";  // Stop is never a context action
    feed(link, badContext.render(pi, 17), 1340);
    CHECK(link.snapshot().rev == 10);
    SnapshotScript inverted;
    inverted.jb = "id=\"scan-1\" dn=12 tt=10 q=0";
    feed(link, inverted.render(pi, 18), 1350);
    CHECK(link.snapshot().rev == 10);

    // A stale revision is rejected, an equal or newer one is accepted.
    feed(link, s.render(pi, 9), 1400);
    CHECK(link.snapshot().rev == 10);
    SnapshotScript capture;
    capture.st = "ph=capturing pct=37 rs=\"Capturing tile 130\" net=srv uv=0 clk=1424 ag=1 ld=1A pa=-";
    capture.jb = "id=\"scan-2026-12-18-0042\" el=1234 eta=1530 dn=130 tt=351 q=2";
    capture.ac1 = "ctx=pause ce=1 home=job load=job unload=job clear=job ret=job jog=job";
    capture.faults = {"id=77 k=temp c=TH0_HIGH t=142300 ak=1 a=\"TH0 61.2^oC limit 60.0^oC\" b=\"Paused at tile 130\""};
    feed(link, capture.render(pi, 11), 1500);
    const Snapshot& snap = link.snapshot();
    CHECK(snap.rev == 11 && snap.phase == Phase::Capturing && snap.percent == 37);
    CHECK(snap.load == 0x1A && snap.loadKnown && std::string(snap.job) == "scan-2026-12-18-0042");
    CHECK(snap.done == 130 && snap.total == 351 && snap.queue == 2 && snap.eta == 15 * 3600 + 30 * 60);
    CHECK(snap.faultCount == 1 && snap.faults[0].acked && snap.faults[0].time == 14 * 3600 + 23 * 60);
    CHECK(std::string(snap.faults[0].detail) == "TH0 61.2\xB0" "C limit 60.0\xB0" "C");
    CHECK(snap.permission(Act::Home).state == Permit::Disabled);
}

void freshnessAndLoss() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 1), 1000);
    events(link);
    link.poll(1999);
    CHECK(link.stateFresh(3999) && !link.stateFresh(4000));
    link.poll(3999);
    CHECK(link.state() == LinkState::Linked);
    link.poll(4000);
    CHECK(link.state() == LinkState::Hello && saw(events(link), Event::Lost));
    CHECK(has(drain(link), "HELLO "));  // rebinding starts at once
    CHECK(link.hasState() && link.snapshot().rev == 1);  // kept for display, never for action
    CHECK(!link.canRequest() && link.press(Act::Load, 4000) == 0);
    // Rebinding to the same epoch needs a fresh snapshot again.
    feed(link, pi.hello(0x00000042, 0xE0000001, 0xB0000001), 4100);
    CHECK(link.state() == LinkState::Syncing && !link.hasState());
    feed(link, SnapshotScript().render(pi, 2), 4200);
    CHECK(link.state() == LinkState::Linked && link.everLinked());
}

void requests() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 5), 1000);
    drain(link);
    const std::uint16_t id = link.press(Act::Load, 1100);
    CHECK(id != 0 && link.request().active && !link.canRequest());
    auto out = split(drain(link));
    CHECK(out.size() == 1 && has(out[0], "PR ") && has(out[0], " pb=00000042 ep=E0000001 id=" + std::to_string(id) + " a=load r=5 *"));
    CHECK(link.press(Act::Start, 1150) == 0);  // one request at a time
    // A reply for another id is ignored.
    feed(link, pi.line("RES ref=" + std::to_string(id + 1) + " r=ok"), 1200);
    CHECK(link.request().active);
    feed(link, pi.line("RES ref=" + std::to_string(id) + " r=pend c=disp x=\"Dispatch pending\""), 1300);
    CHECK(!link.request().active && link.request().outcome == Outcome::Pending);
    CHECK(std::string(link.request().code) == "disp" && saw(events(link), Event::Outcome));

    // No reply in 2 s: unknown outcome, never retransmitted.
    const std::uint16_t jog = link.press(Act::Jog, 2000, 'Z', -100);
    CHECK(jog && has(drain(link), " a=jog r=5 ax=Z d=-100 *"));
    link.poll(3999);
    CHECK(link.request().active);
    feed(link, SnapshotScript().render(pi, 6), 3990);  // keep the link fresh
    link.poll(4000);
    CHECK(!link.request().active && link.request().outcome == Outcome::NoReply);
    CHECK(link.counters().noReply == 1);
    out = split(drain(link));
    for (const auto& line : out) CHECK(!has(line, "PR "));
    // A late reply for the expired id is ignored.
    feed(link, pi.line("RES ref=" + std::to_string(jog) + " r=ok"), 4100);
    CHECK(link.request().outcome == Outcome::NoReply);
    CHECK(link.press(Act::Lock, 4200) == 0 && link.press(Act::Busy, 4200) == 0 && link.press(Act::Stop, 4200) == 0);
}

void stopPriority() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 5), 1000);
    drain(link);
    link.press(Act::Load, 1100);
    link.poll(2100);  // heartbeat queued behind the press
    char head[10];
    CHECK(link.tx().take(head, sizeof(head)) == sizeof(head));  // mid-frame
    const std::uint16_t stop = link.stop(2110);
    CHECK(stop != 0 && link.stopRequest().active);
    const std::string rest = std::string(head, sizeof(head)) + drain(link);
    auto out = split(rest);
    CHECK(out.size() == 3);
    CHECK(has(out[0], "PR ") && has(out[0], " a=load "));  // the started frame finishes
    CHECK(has(out[1], " a=stop r=5 *"));                   // Stop jumps the heartbeat
    CHECK(has(out[2], "HB "));
    // Stop resolves on its own reply; the pending press is unaffected.
    feed(link, pi.line("RES ref=" + std::to_string(stop) + " r=ok"), 2200);
    CHECK(!link.stopRequest().active && link.stopRequest().outcome == Outcome::Ok);
    CHECK(link.request().active);

    // Stop is always sent, even unbound; it binds to nothing it cannot prove.
    Link cold(0x00000043, "t");
    cold.poll(0);
    drain(cold);
    const std::uint16_t s2 = cold.stop(10);
    out = split(drain(cold));
    CHECK(s2 && out.size() == 1 && has(out[0], " pb=00000043 ep=- id=") && has(out[0], " a=stop r=- *"));
    cold.poll(2009);
    CHECK(cold.stopRequest().active);
    cold.poll(2010);
    CHECK(!cold.stopRequest().active && cold.stopRequest().outcome == Outcome::NoReply);
    // Two queued Stops fit; a third is refused locally rather than reordered.
    Link burst(0x00000044, "t");
    burst.stop(0);
    burst.stop(1);
    CHECK(burst.stop(2) == 0 && burst.stopRequest().outcome == Outcome::NoReply);
}

void confirmations() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    SnapshotScript s;
    s.st = "ph=capturing pct=40 net=srv uv=0 clk=1424 ag=1 ld=1A";
    s.jb = "id=\"scan-7\" el=60 dn=4 tt=10 q=0";
    s.ac1 = "ctx=pause ce=1 home=job load=job unload=job clear=job ret=job jog=job";
    s.ac2 = "ron=job rof=job warm=job cool=job abt=1 rbt=job sdn=job";
    feed(link, s.render(pi, 3), 1000);
    drain(link);
    const std::uint16_t id = link.press(Act::Abort, 1100);
    drain(link);
    // An ASK for another request, or another action, is ignored.
    feed(link, pi.line("ASK ref=" + std::to_string(id + 1) + " k=9C1 a=abt ttl=20 n=0 q=\"Abort?\""), 1150);
    feed(link, pi.line("ASK ref=" + std::to_string(id) + " k=9C1 a=rbt ttl=20 n=0 q=\"Reboot?\""), 1160);
    CHECK(!link.ask().open && link.request().active);
    feed(link, pi.line("ASK ref=" + std::to_string(id) + " k=9C1 a=abt ttl=20 n=2 q=\"Abort job scan-7?\""), 1200);
    CHECK(!link.ask().open && link.request().active);  // waits for its lines
    feed(link, pi.line("ASL k=9C1 i=2 lv=w x=\"out of order\""), 1210);
    feed(link, pi.line("ASL k=9C1 i=1 lv=w x=\"The bed stays where it is.\""), 1220);
    feed(link, pi.line("ASL k=9C1 i=2 lv=b x=\"Captured tiles are kept.\""), 1230);
    CHECK(link.ask().open && link.ask().complete && link.ask().lines == 2);
    CHECK(link.ask().load == 0x1A && std::string(link.ask().job) == "scan-7" && link.ask().ttlMs == 20000);
    CHECK(std::string(link.ask().line[1].text) == "Captured tiles are kept." && link.ask().line[1].level == 'b');
    CHECK(!link.request().active && link.request().outcome == Outcome::Asked);
    CHECK(saw(events(link), Event::AskReady));
    CHECK(link.answer(true, 1300));
    CHECK(!link.ask().open && link.request().active && link.request().action == Act::Abort);
    auto out = split(drain(link));
    CHECK(out.size() == 1 && has(out[0], "ANS ") && has(out[0], " k=000009C1 y=1 r=3 *"));
    feed(link, pi.line("RES ref=" + std::to_string(link.request().id) + " r=ok"), 1400);
    CHECK(link.request().outcome == Outcome::Ok);

    // Cancel sends y=0 and waits for nothing.
    const std::uint16_t id2 = link.press(Act::Abort, 2000);
    feed(link, pi.line("ASK ref=" + std::to_string(id2) + " k=9C2 a=abt ttl=20 n=0 q=\"Abort?\""), 2050);
    CHECK(link.ask().open);
    drain(link);
    CHECK(link.answer(false, 2100) && !link.request().active);
    CHECK(has(drain(link), " k=000009C2 y=0 "));
    // A result for the press closes an incomplete confirmation.
    const std::uint16_t id3 = link.press(Act::Abort, 2200);
    feed(link, pi.line("ASK ref=" + std::to_string(id3) + " k=9C3 a=abt ttl=20 n=1 q=\"Abort?\""), 2250);
    feed(link, pi.line("RES ref=" + std::to_string(id3) + " r=err c=job x=\"Job finished\""), 2260);
    CHECK(!link.ask().open && !link.ask().key && link.request().outcome == Outcome::Refused);
}

void history() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 1), 1000);
    feed(link, pi.line("MET b=1000 th=412 sp=450 cpu=12 ram=40 sf=60000 st=120000"), 1000);
    const History& h = link.history();
    CHECK(h.any && h.last == 1000 && h.at(Box, 1000) == 412 && h.at(Free, 1000) == 500);
    feed(link, pi.line("MET b=1003 th=- sp=450 cpu=- ram=41 sf=- st=120000"), 1010);
    CHECK(h.last == 1003 && h.at(Box, 1001) == Gap && h.at(Box, 1002) == Gap && h.at(Box, 1003) == Gap);
    CHECK(h.at(Ram, 1003) == 41 && h.at(Free, 1003) == Gap && h.at(Box, 1000) == 412);
    CHECK(link.metrics().th0 == -100000 && link.metrics().ram == 41);
    // Backfill fills the window only and validates the whole frame first.
    feed(link, pi.line("HIS b=1001 s=t v=415,-"), 1020);
    CHECK(h.at(Box, 1001) == 415 && h.at(Box, 1002) == Gap);
    feed(link, pi.line("HIS b=1001 s=t v=500,abc"), 1030);
    CHECK(h.at(Box, 1001) == 415);
    feed(link, pi.line("HIS b=1001 s=c v=101"), 1040);  // CPU over 100 %
    CHECK(h.at(Cpu, 1001) == Gap);
    feed(link, pi.line("HIS b=990 s=c v=1,2,3,4,5,6,7,8,9,10,11,12,13,14"), 1050);  // partly before
    CHECK(h.at(Cpu, 1003) == 14 && h.at(Cpu, 1000) == 11);
    feed(link, pi.line("HIS b=1002 s=t v=-25"), 1055);  // negative box temperature
    CHECK(std::int16_t(h.at(Box, 1002)) == -25);
    feed(link, pi.line("HIS b=1004 s=c v=50"), 1060);  // ahead of the window
    CHECK(h.last == 1003);
    // A large gap clears everything older; a backwards jump starts over.
    feed(link, pi.line("MET b=1300 th=420 sp=450 cpu=5 ram=40 sf=1 st=120000"), 1070);
    CHECK(h.last == 1300 && h.at(Box, 1300) == 420 && !h.inWindow(1003));
    for (std::uint32_t b = 1300 - HistoryLength + 1; b < 1300; ++b) CHECK(h.at(Box, b) == Gap);
    feed(link, pi.line("MET b=20 th=420 sp=450 cpu=5 ram=40 sf=1 st=120000"), 1080);
    CHECK(h.last == 20 && h.at(Box, 1300 % HistoryLength) == Gap);
    // Another Pi boot clears the history.
    feed(link, pi.hello(0x00000042, 0xE0000009, 0xB0000002), 1090);
    CHECK(!link.history().any);
    // MET values outside their ranges reject the frame.
    feed(link, SnapshotScript().render(pi, 2), 1100);
    feed(link, pi.line("MET b=30 th=412 sp=450 cpu=12 ram=40 sf=7 st=6"), 1110);
    CHECK(!link.history().any);
}

void hostGroup() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 1), 1000);
    HostScript hs;
    feed(link, hs.render(pi, 4), 1000);
    CHECK(link.host().rev == 4 && link.host().ipKnown && link.host().ip[3] == 21);
    CHECK(link.host().throttledKnown && link.host().throttled == 0 && link.host().tempHigh == 600);
    CHECK(std::string(link.host().image) == "mfdig-pi-2026.12.18" && link.hostFresh(1000));
    feed(link, pi.line("MET b=10 th=412 sp=450 cpu=12 ram=40 sf=60000 st=120000"), 1000);
    CHECK(link.history().at(Free, 10) == 500);
    // Partial host group is rejected; another volume clears the free series.
    std::string partial = hs.render(pi, 5);
    partial.erase(partial.find("H2 "), partial.find('\n', partial.find("H2 ")) + 1 - partial.find("H2 "));
    feed(link, partial, 1100);
    CHECK(link.host().rev == 4);
    HostScript other;
    other.cf = "tlo=150 thi=600 vid=2B vp=\"/srv/bulk\"";
    feed(link, other.render(pi, 6), 1200);
    CHECK(link.host().rev == 6 && link.history().at(Free, 10) == Gap && link.history().at(Box, 10) == 412);
    HostScript inverted;
    inverted.cf = "tlo=600 thi=150";
    feed(link, inverted.render(pi, 7), 1300);
    CHECK(link.host().rev == 6);
    CHECK(link.hostFresh(1300) && !link.hostFresh(1200 + HostStaleMs));
}

void pages() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    feed(link, SnapshotScript().render(pi, 1), 1000);
    drain(link);
    CHECK(link.requestPage(PageKind::Messages, 0, 1100) && link.pageLoading());
    CHECK(!link.requestPage(PageKind::Datasets, 0, 1100));
    auto out = split(drain(link));
    CHECK(out.size() == 1 && has(out[0], " w=msg o=0 n=5 *"));
    // Replies carry the GET id.
    const auto at = out[0].find(" id=") + 4;
    const std::string id = out[0].substr(at, out[0].find(' ', at) - at);
    feed(link, pi.line("MSG g=" + id + " o=0 tn=2 i=31 t=142301 lv=w c=TH0_HIGH x=\"Box temperature high\""), 1150);
    feed(link, pi.line("MSG g=" + id + " o=1 tn=2 i=30 t=- lv=i c=- x=\"Job scan-7 queued\""), 1160);
    feed(link, pi.line("PEND g=" + id + " w=msg o=0 n=2 tn=2"), 1170);
    CHECK(!link.pageLoading() && link.page().valid && link.page().count == 2 && link.page().total == 2);
    CHECK(link.page().messages[0].level == 'w' && link.page().messages[1].time == -1);
    CHECK(std::string(link.page().messages[1].code).empty());
    CHECK(saw(events(link), Event::PageReady));
    // A page with a missing entry is rejected whole.
    CHECK(link.requestPage(PageKind::Datasets, 0, 1200));
    out = split(drain(link));
    const auto at2 = out[0].find(" id=") + 4;
    const std::string id2 = out[0].substr(at2, out[0].find(' ', at2) - at2);
    feed(link, pi.line("DS g=" + id2 + " o=0 tn=3 i=\"scan-7\" st=sent"), 1250);
    feed(link, pi.line("DS g=" + id2 + " o=2 tn=3 i=\"scan-9\" st=hold"), 1260);
    feed(link, pi.line("PEND g=" + id2 + " w=ds o=0 n=2 tn=3"), 1270);
    CHECK(!link.pageLoading() && link.page().kind == PageKind::Messages);
    // No reply within 2 s ends the request.
    CHECK(link.requestPage(PageKind::Datasets, 5, 1300));
    feed(link, SnapshotScript().render(pi, 2), 3000);
    link.poll(3300);
    CHECK(!link.pageLoading());
}

void acknowledgements() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    SnapshotScript s;
    s.st = "ph=fault pct=- net=srv uv=0 clk=1424 ag=1 ld=-";
    s.faults = {"id=77 k=temp c=TH0_HIGH t=142300 ak=0"};
    feed(link, s.render(pi, 1), 1000);
    drain(link);
    link.acknowledge(77, 1100);
    CHECK(link.locallyAcknowledged(77));
    CHECK(has(drain(link), " f=77 *"));
    link.poll(1500);
    CHECK(!has(drain(link), "ACK "));
    feed(link, s.render(pi, 2), 2000);
    link.poll(2100);  // still unacknowledged by the supervisor: repeat
    CHECK(has(drain(link), "ACK "));
    s.faults = {"id=77 k=temp c=TH0_HIGH t=142300 ak=1"};
    feed(link, s.render(pi, 3), 2500);
    link.poll(3200);
    CHECK(!has(drain(link), "ACK "));
}

// Lines split anywhere and spread over time assemble exactly as a whole stream;
// noise and a lost newline cost only the line they touch.
void fragmentation() {
    Pi pi;
    SnapshotScript s;
    s.faults = {"id=5 k=temp c=TH0_HIGH t=142300 ak=0 a=\"Box 52.3 ^oC\""};
    const std::string stream = pi.hello(0x00000042, 0xE0000001, 0xB0000001) + s.render(pi, 3) +
                               HostScript().render(pi, 1) +
                               pi.line("MET b=100 th=412 sp=450 cpu=12 ram=40 sf=9000 st=64000") +
                               pi.line("HIS b=97 s=c v=10,11,12");
    Link whole(0x00000042, "t");
    whole.poll(0);
    drain(whole);
    feed(whole, stream, 10);
    CHECK(whole.state() == LinkState::Linked && whole.hostFresh(10) && whole.metrics().any);
    for (std::uint32_t seed : {1u, 7u, 1234u}) {
        Link split(0x00000042, "t");
        split.poll(0);
        drain(split);
        std::uint32_t now = 10, x = seed;
        for (std::size_t i = 0; i < stream.size();) {
            x = x * 1103515245u + 12345u;
            const std::size_t n = std::min<std::size_t>(1 + (x >> 16) % 23, stream.size() - i);
            feed(split, stream.substr(i, n), now);
            i += n;
            now += 5;
            split.poll(now);
            drain(split);
        }
        CHECK(split.state() == LinkState::Linked && split.snapshot().rev == 3 && split.hostFresh(now));
        CHECK(split.counters().frames == whole.counters().frames && split.counters().badCrc == 0 &&
              split.counters().malformed == 0 && split.counters().rejected == 0);
        CHECK(split.snapshot().faultCount == 1 && std::string(split.snapshot().faults[0].detail) == "Box 52.3 \xB0" "C");
        CHECK(split.history().at(Cpu, 99) == 12 && split.metrics().cpu == 12 && split.host().rev == 1);
    }
    // Noise ahead of a frame spoils that frame only; the group it belonged to is refused whole.
    Link noisy(0x00000042, "t");
    Pi p2;
    linkUp(noisy, p2, 0);
    feed(noisy, "\x01\x02 line noise", 10);
    feed(noisy, s.render(p2, 4), 20);
    const Counters& c = noisy.counters();
    CHECK(!noisy.hasState() && c.badCrc + c.malformed + c.overlong == 1 && c.rejected == 1);
    feed(noisy, s.render(p2, 5), 30);
    CHECK(noisy.hasState() && noisy.snapshot().rev == 5);
    // A lost newline joins two lines; both are lost and the next one resynchronizes.
    std::string cut = p2.line("MET b=200 th=400 sp=- cpu=1 ram=1 sf=- st=-");
    cut.pop_back();
    feed(noisy, cut + p2.line("MET b=201 th=401 sp=- cpu=2 ram=2 sf=- st=-"), 40);
    CHECK(!noisy.metrics().any);
    feed(noisy, p2.line("MET b=202 th=402 sp=- cpu=3 ram=3 sf=- st=-"), 50);
    CHECK(noisy.metrics().any && noisy.metrics().cpu == 3);
    // Carriage returns are not line endings.
    std::string crlf = p2.line("MET b=203 th=403 sp=- cpu=4 ram=4 sf=- st=-");
    crlf.insert(crlf.size() - 1, "\r");
    feed(noisy, crlf, 60);
    CHECK(noisy.metrics().cpu == 3);
    CHECK(noisy.counters().gaps >= 1);  // lost lines show as sequence gaps
}

// 115200 8N1 carries 11520 bytes/s. Steady supervisor traffic uses a small share,
// a backfill burst at full line rate keeps the link fresh, a transmitter that is
// not drained stays bounded, and Stop still goes out first.
void uartLoad() {
    constexpr double LineRate = 115200.0 / 10.0;
    Pi pi;
    SnapshotScript s;
    const double state = double(s.render(pi, 1).size());
    const double host = double(HostScript().render(pi, 1).size());
    const double met = double(pi.line("MET b=100 th=412 sp=450 cpu=12 ram=40 sf=9000 st=64000").size());
    const double steady = state + (host + met) / 5.0;  // state each second, host and metrics each 5 s
    CHECK(steady < 0.10 * LineRate);
    const double worst = double(MaxLine) * (6 + MaxFaults + 1) + double(MaxLine) * (5 + 1) / 5.0;
    CHECK(worst < 0.25 * LineRate);
    std::printf("uart load: steady %.0f B/s (%.1f%%), worst state %.0f B/s (%.1f%%) of %.0f B/s\n", steady,
                100.0 * steady / LineRate, worst, 100.0 * worst / LineRate, LineRate);

    // Full 15-minute backfill of four series at line rate with a state refresh each second.
    Link link(0x00000042, "t");
    linkUp(link, pi, 0);
    feed(link, s.render(pi, 1), 0);
    feed(link, pi.line("MET b=5000 th=412 sp=450 cpu=12 ram=40 sf=9000 st=64000"), 0);
    std::vector<std::string> lines;
    for (const char* series : {"t", "c", "r", "f"})
        for (unsigned first = 0; first < HistoryLength; first += 30) {
            std::string v;
            for (unsigned k = 0; k < 30 && first + k < HistoryLength; ++k) v += (k ? "," : "") + std::to_string(40 + k);  // valid for every series
            lines.push_back(pi.line("HIS b=" + std::to_string(5000 - HistoryLength + 1 + first) + " s=" + series + " v=" + v));
        }
    double t = 0;
    std::uint32_t stateAt = 0, rev = 1;
    std::size_t bytes = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        for (char ch : lines[i]) {
            link.receive(ch, std::uint32_t(t));
            t += 1000.0 / LineRate;
        }
        bytes += lines[i].size();
        if (std::uint32_t(t) - stateAt >= 1000) {
            stateAt = std::uint32_t(t);
            const std::string group = s.render(pi, ++rev);
            for (char ch : group) {
                link.receive(ch, std::uint32_t(t));
                t += 1000.0 / LineRate;
            }
        }
        link.poll(std::uint32_t(t));
        drain(link);
    }
    CHECK(link.stateFresh(std::uint32_t(t)) && link.counters().rejected == 0 && link.counters().badCrc == 0);
    unsigned filled = 0;
    for (unsigned series = 0; series < SeriesCount; ++series)
        for (std::uint32_t b = 5000 - HistoryLength + 1; b < 5000; ++b) filled += link.history().at(series, b) != Gap;
    CHECK(filled == SeriesCount * (HistoryLength - 1));
    std::printf("uart load: backfill %zu bytes in %.0f ms at line rate\n", bytes, t);

    // An undrained transmitter: the queue holds six frames, later heartbeats are
    // dropped and counted, presses are refused locally, and Stop still leads.
    Link stalled(0x00000043, "t");
    Pi p2;
    linkUp(stalled, p2, 0);
    std::uint32_t now = 0;
    for (std::uint32_t r = 1; r <= 10; ++r) {
        now += 1000;
        feed(stalled, s.render(p2, r), now);
        stalled.poll(now);
    }
    CHECK(stalled.counters().txDropped >= 3 && stalled.state() == LinkState::Linked);
    CHECK(stalled.press(Act::Load, now) == 0 && !stalled.request().active);
    CHECK(stalled.stop(now) != 0);
    const auto out = split(drain(stalled));
    CHECK(out.size() == 7 && has(out[0], " a=stop ") && has(out[1], "HB "));
}

// A Pi restart (new epoch and host boot) drops state, prompts and history and never
// completes an outstanding press; a restarted panel ignores the old binding.
void restarts() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    SnapshotScript s;
    feed(link, s.render(pi, 9), 1000);
    feed(link, pi.line("MET b=100 th=412 sp=450 cpu=12 ram=40 sf=9000 st=64000"), 1000);
    drain(link);
    const std::uint16_t id = link.press(Act::Reboot, 1100);
    drain(link);
    feed(link, pi.line("ASK ref=" + std::to_string(id) + " k=77 a=rbt ttl=20 n=1 q=\"Reboot?\""), 1200);
    feed(link, pi.line("ASL k=77 i=1 lv=w x=\"The panel will lose contact with the Pi.\""), 1200);
    CHECK(link.ask().open && !link.request().active);
    // The answer goes out, then the Pi restarts before replying.
    CHECK(link.answer(true, 1300) && link.request().active);
    drain(link);
    events(link);
    Pi fresh;  // its sequence starts over
    feed(link, fresh.hello(0x00000042, 0xE0000002, 0xB0000002), 1500);
    CHECK(link.state() == LinkState::Syncing && !link.hasState() && !link.ask().open);
    CHECK(!link.metrics().any && !link.history().any && saw(events(link), Event::Epoch));
    feed(link, s.render(fresh, 1), 1600);  // revisions restart with the session
    CHECK(link.hasState() && link.snapshot().rev == 1);
    link.poll(3299);
    CHECK(link.request().active);
    link.poll(3300);
    CHECK(!link.request().active && link.request().outcome == Outcome::NoReply);
    // A reply for that press from the old session arrives late: ignored.
    feed(link, fresh.line("RES ref=" + std::to_string(link.request().id) + " r=ok"), 3400);
    CHECK(link.request().outcome == Outcome::NoReply);

    // A restarted panel announces a new boot; the Pi's HELLO for the old boot binds nothing.
    Link restarted(0x00000043, "t");
    restarted.poll(5000);
    CHECK(has(drain(restarted), " pb=00000043 "));
    feed(restarted, fresh.hello(0x00000042, 0xE0000002, 0xB0000002), 5010);
    feed(restarted, s.render(fresh, 2), 5020);
    CHECK(restarted.state() == LinkState::Hello && !restarted.hasState());
    feed(restarted, fresh.hello(0x00000043, 0xE0000003, 0xB0000002), 5030);
    feed(restarted, s.render(fresh, 3), 5040);
    CHECK(restarted.state() == LinkState::Linked && restarted.snapshot().rev == 3);
}

// Repeated or conflicting replies change nothing twice.
void duplicates() {
    Link link(0x00000042, "t");
    Pi pi;
    linkUp(link, pi, 1000);
    SnapshotScript s;
    feed(link, s.render(pi, 5), 1000);
    drain(link);
    const std::uint16_t id = link.press(Act::Load, 1100);
    drain(link);
    const std::string reply = pi.line("RES ref=" + std::to_string(id) + " r=ok");
    feed(link, reply, 1200);
    CHECK(link.request().outcome == Outcome::Ok && saw(events(link), Event::Outcome));
    const std::uint32_t ignored = link.counters().ignored;
    feed(link, reply, 1210);                                                          // the same frame again
    feed(link, pi.line("RES ref=" + std::to_string(id) + " r=err c=job"), 1220);    // a conflicting late reply
    CHECK(link.request().outcome == Outcome::Ok && link.counters().ignored == ignored + 2);
    CHECK(!saw(events(link), Event::Outcome));
    // A repeated state group with the same revision only refreshes; an older one is refused.
    feed(link, s.render(pi, 5), 2900);
    CHECK(link.snapshot().rev == 5 && link.stateFresh(5800));
    const std::uint32_t rejected = link.counters().rejected;
    feed(link, s.render(pi, 4), 3000);
    CHECK(link.snapshot().rev == 5 && link.counters().rejected == rejected + 1);
    // A repeated ASK or ASL for a prompt already complete is ignored.
    const std::uint16_t rb = link.press(Act::Reboot, 3100);
    const std::string head = pi.line("ASK ref=" + std::to_string(rb) + " k=9 a=rbt ttl=20 n=1 q=\"Reboot?\"");
    const std::string line = pi.line("ASL k=9 i=1 lv=n x=\"No active job\"");
    feed(link, head + line, 3200);
    CHECK(link.ask().open && link.ask().have == 1);
    const std::uint32_t before = link.counters().ignored;
    feed(link, head + line, 3210);
    CHECK(link.ask().open && link.ask().have == 1 && link.counters().ignored == before + 2);
    // A duplicate Stop reply after the first is ignored too.
    const std::uint16_t stop = link.stop(3300);
    const std::string stopReply = pi.line("RES ref=" + std::to_string(stop) + " r=ok");
    feed(link, stopReply + stopReply, 3400);
    CHECK(link.stopRequest().outcome == Outcome::Ok && link.counters().ignored == before + 3);
}
}  // namespace

// Loader-test branch: LDR is bound to this boot, keyed, guarded by phase and answered once.
void loaderRequest() {
    {
        Link link(0x0000ABCD, "t");
        Pi pi;
        link.poll(0);
        drain(link);
        feed(link, pi.line("LDR pb=00001234 k=FLASH"), 10);  // an earlier boot
        CHECK(drain(link).find("r=err e=pb") != std::string::npos);
        feed(link, pi.line("LDR pb=0000ABCD k=flash"), 20);
        CHECK(drain(link).find("r=err e=key") != std::string::npos);
        feed(link, pi.line("LDR pb=0000ABCD"), 30);
        CHECK(drain(link).empty());
        CHECK(link.counters().rejected == 1);
        CHECK(!link.loaderRequested());
        feed(link, pi.line("LDR pb=0000ABCD k=FLASH"), 40);  // no session needed
        const std::string reply = drain(link);
        CHECK(reply.rfind("LDR ", 0) == 0 && reply.find("pb=0000ABCD r=ok *") != std::string::npos);
        CHECK(link.loaderRequested());
        feed(link, pi.line("LDR pb=0000ABCD k=FLASH"), 50);
        CHECK(drain(link).empty());  // answered once
    }
    {
        Link link(0x00000077, "t");
        Pi pi;
        linkUp(link, pi, 0);
        SnapshotScript s;
        std::uint32_t rev = 0;
        for (const char* phase : {"capturing", "waiting", "homing", "paused", "x-new"}) {  // unknown refuses too
            s.st = std::string("ph=") + phase + " pct=40 rs=- net=srv uv=0 clk=1423 ag=1 ld=- pa=-";
            feed(link, s.render(pi, ++rev), 100);
            link.poll(100);
            drain(link);
            feed(link, pi.line("LDR pb=00000077 k=FLASH"), 110);
            CHECK(drain(link).find("r=err e=busy") != std::string::npos);
            CHECK(!link.loaderRequested());
            s.st = "ph=ready pct=- rs=- net=srv uv=0 clk=1423 ag=1 ld=- pa=-";
            feed(link, s.render(pi, ++rev), 120);  // back to idle between phases
            link.poll(120);
            drain(link);
        }
        s.st = "ph=ready pct=- rs=- net=srv uv=0 clk=1423 ag=1 ld=- pa=-";
        feed(link, s.render(pi, ++rev), 200);
        link.poll(200);
        drain(link);
        feed(link, pi.line("LDR pb=00000077 k=FLASH"), 210);
        CHECK(drain(link).find("r=ok") != std::string::npos);
        CHECK(link.loaderRequested());
    }
}

void linkTests() {
    wireBasics();
    readerLimits();
    frameGrammar();
    helloAndSync();
    snapshotAtomicity();
    freshnessAndLoss();
    requests();
    stopPriority();
    confirmations();
    history();
    hostGroup();
    pages();
    acknowledgements();
    fragmentation();
    uartLoad();
    restarts();
    duplicates();
    loaderRequest();
}

void uiTests();

int main() {
    linkTests();
    uiTests();
    std::printf("panel checks: %d, failures: %d\n", checks, failures);
    return failures ? 1 : 0;
}
