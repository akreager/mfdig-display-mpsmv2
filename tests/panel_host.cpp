// Host-only simulator for the HW1.5 panel: scripted supervisor frames drive the
// real link, UI policy and renderer. Writes PPM previews, received and sent
// byte fixtures and a JSON summary. No device or network I/O.
#include "mfdig/panel/render.hpp"
#include "mfdig/panel/ui.hpp"
#include "panel_support.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

using namespace mfdig::panel;
using namespace mfdig::panel::test;

int failures = 0, checks = 0;

namespace {
std::string outDir = "build/panel/out";

struct Glass : Sink {
    std::vector<std::uint16_t> frame = std::vector<std::uint16_t>(Width * Height, 0);
    unsigned pixels = 0;
    bool write(unsigned x, unsigned y, unsigned n, const std::uint16_t* p) override {
        CHECK(n > 0 && x + n <= Width && y < Height);
        std::copy_n(p, n, frame.begin() + std::ptrdiff_t(y * Width + x));
        pixels += n;
        return true;
    }
};


// A simple deterministic generator for synthetic telemetry.
std::uint32_t noise(std::uint32_t& state) {
    std::uint32_t x = state * 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    state = x;
    return x & 0x7fff;
}

struct Panel {
    Link link{0x5A17C0DE, "mfdig-panel"};
    Ui ui{link};
    Renderer renderer;
    Glass glass;
    View view;
    Pi pi;
    SnapshotScript s;
    HostScript host;
    std::uint32_t now = 50000, rev = 0, hostRev = 0, bucket = 20000;
    std::string received, sent;
    bool live = true, metrics = true;
    std::uint32_t stateAt = 0, metAt = 0;
    std::uint32_t bootAt = 0;  // the panel's millis() origin; scenarios start long after boot
    bool touched = false;
    std::vector<std::string> truncated;
    std::function<void(Panel&, const std::string&)> responder;

    void toPanel(const std::string& bytes) {
        received += bytes;
        feed(link, bytes, now);
    }
    void collect() {
        const std::string out = drain(link);
        sent += out;
        std::size_t start = 0;
        for (std::size_t i = 0; i < out.size(); ++i)
            if (out[i] == '\n') {
                const std::string line = out.substr(start, i + 1 - start);
                start = i + 1;
                if (responder) responder(*this, line);
            }
    }
    void state() {
        stateAt = now;
        toPanel(s.render(pi, ++rev));
    }
    void hostGroup() { toPanel(host.render(pi, ++hostRev)); }
    void met(const std::string& fields) {
        metAt = now;
        toPanel(pi.line("MET b=" + std::to_string(bucket) + " " + fields));
    }
    void tick(std::uint32_t ms) {
        const std::uint32_t end = now + ms;
        while (now < end) {
            now += std::min<std::uint32_t>(10, end - now);
            if (live && now - stateAt >= 1000) state();
            link.poll(now);
            ui.poll(now);
            collect();
        }
    }
    void click() {
        ui.press(now);
        tick(80);
        ui.release(now);
        tick(320);
    }
    void turn(int detents) {
        ui.turn(detents, now);
        tick(40);
    }
    void select(unsigned index) {
        ui.turn(-100, now);
        ui.turn(int(index), now);
        tick(40);
        click();
    }
    // Bind, then deliver host data and a full trend window.
    static std::string field(const std::string& group, const std::string& key) {
        const auto at = group.find(key + "=");
        if (at == std::string::npos) return "-";
        const auto start = at + key.size() + 1;
        return group.substr(start, group.find(' ', start) - start);
    }
    void start(const std::function<int(unsigned, unsigned)>& series = {}) {
        if (series && field(s.mc, "th") != "-") {
            // The snapshot's box temperature is the newest trend sample, as on the supervisor.
            const auto at = s.mc.find("th=") + 3;
            s.mc.replace(at, s.mc.find(' ', at) - at, std::to_string(series(0, 0)));
        }
        link.poll(now);
        collect();
        toPanel(pi.hello(link.panelBoot(), 0x6D1F0A33, 0x2C9E4471));
        state();
        hostGroup();
        tick(200);
        if (!series) return;
        std::ostringstream m;
        const auto value = [&](unsigned index, unsigned age) {
            const int v = series(index, age);
            return v < -9000 ? std::string("-") : std::to_string(v);
        };
        m << "th=" << value(0, 0) << " sp=" << field(s.mc, "sp")
          << " cpu=" << value(1, 0) << " ram=" << value(2, 0);
        const int freePermille = series(3, 0);
        if (freePermille < -9000) m << " sf=- st=-";
        else m << " sf=" << (std::int64_t(freePermille) * 64000 / 1000) << " st=64000";
        met(m.str());
        static const char names[4] = {'t', 'c', 'r', 'f'};
        for (unsigned index = 0; index < 4; ++index) {
            for (unsigned first = 0; first < HistoryLength - 1; first += 30) {
                std::string values;
                const unsigned n = std::min(30u, HistoryLength - 1 - first);
                for (unsigned k = 0; k < n; ++k) {
                    const unsigned age = HistoryLength - 1 - first - k;
                    values += (k ? "," : "") + value(index, age);
                }
                toPanel(pi.line("HIS b=" + std::to_string(bucket - (HistoryLength - 1 - first)) + " s=" +
                                names[index] + " v=" + values));
            }
        }
        tick(100);
    }

    void render() {
        if (splashing(link, now - bootAt, touched)) buildSplash(view, link);
        else ui.build(view, now);
        unsigned calls = 0;
        while (!renderer.paint(glass, view)) CHECK(++calls < 4 * Height);
    }

    void shot(const std::string& name, std::ostream& summary, bool& first) {
        render();
        // Fixtures are samples for the supervisor: their sequence numbers have no gaps,
        // except where 29 corrupts a frame on purpose to show the error counters.
        const bool gapExpected = name == "29-system-panel";
        if (link.counters().gaps && !gapExpected)
            std::fprintf(stderr, "%s: %u sequence gaps\n", name.c_str(), unsigned(link.counters().gaps));
        CHECK(gapExpected ? link.counters().gaps == 1 : link.counters().gaps == 0);
        Layout l;
        layout(view, l);
        CHECK(!l.overflow);
        // Every text item stays inside the safe area, covered by the font, and clear of other text.
        std::vector<std::string> cut;
        for (unsigned i = 0; i < l.count; ++i) {
            const Item& a = l.item[i];
            const bool inside = a.x0 >= int(SafeLeft) && a.x1 <= int(SafeRight) && a.y0 >= int(SafeTop) && a.y1 <= int(SafeBottom);
            if (!inside)
                std::fprintf(stderr, "%s: item %u kind %d outside the safe area: %d,%d-%d,%d \"%s\"\n", name.c_str(), i,
                             int(a.kind), a.x0, a.y0, a.x1, a.y1, a.kind == ItemKind::Text ? a.s : "");
            CHECK(inside);
            if (a.kind != ItemKind::Text) continue;
            const std::size_t len = std::strlen(a.s);
            for (std::size_t k = 0; k < len; ++k) {
                const bool drawn = k < a.fit.head || k >= len - a.fit.tail;
                if (drawn && !covered(static_cast<unsigned char>(a.s[k]))) {
                    std::fprintf(stderr, "%s: uncovered glyph 0x%02X in \"%s\"\n", name.c_str(), unsigned(static_cast<unsigned char>(a.s[k])), a.s);
                    CHECK(false);
                }
            }
            if (a.fit.cut) cut.push_back(a.s);
            for (unsigned j = i + 1; j < l.count; ++j) {
                const Item& b = l.item[j];
                if (b.kind != ItemKind::Text) continue;
                const bool overlap = a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
                if (overlap) {
                    // Text boxes include descent; only glyphs on shared baselines or real overlaps count.
                    const bool sameLine = a.baseline == b.baseline;
                    if (sameLine || (a.x0 < b.x1 - 1 && b.x0 < a.x1 - 1 && a.baseline - 4 > b.y0 && b.baseline - 4 > a.y0)) {
                        std::fprintf(stderr, "%s: text overlap \"%s\" / \"%s\"\n", name.c_str(), a.s, b.s);
                        CHECK(false);
                    }
                }
            }
        }
        // The incremental frame equals a clean paint, outside the safe area stays background,
        // and repainting the same view writes nothing.
        Renderer fresh;
        Glass clean;
        unsigned calls = 0;
        while (!fresh.paint(clean, view)) CHECK(++calls < 4 * Height);
        CHECK(clean.pixels == Width * Height && clean.frame == glass.frame);
        for (unsigned y = 0; y < Height; ++y)
            for (unsigned x = 0; x < Width; ++x)
                if (x < SafeLeft || x >= SafeRight || y < SafeTop || y >= SafeBottom)
                    CHECK(glass.frame[y * Width + x] == color::Background);
        glass.pixels = 0;
        CHECK(renderer.paint(glass, view) && glass.pixels == 0);

        std::ofstream ppm(outDir + "/previews/" + name + ".ppm", std::ios::binary);
        ppm << "P6\n" << Width << " " << Height << "\n255\n";
        for (std::uint16_t p : glass.frame) {
            const unsigned r = p >> 11, g = (p >> 5) & 63, b = p & 31;
            ppm.put(char((r << 3) | (r >> 2))).put(char((g << 2) | (g >> 4))).put(char((b << 3) | (b >> 2)));
        }
        std::ofstream(outDir + "/fixtures/" + name + ".pi-to-panel.txt", std::ios::binary) << received;
        std::ofstream(outDir + "/fixtures/" + name + ".panel-to-pi.txt", std::ios::binary) << sent;
        summary << (first ? "" : ",\n") << "  {\"name\": \"" << name << "\", \"screen\": " << int(ui.screen())
                << ", \"focus\": " << ui.focus() << ", \"items\": " << unsigned(l.count) << ", \"truncated\": [";
        for (std::size_t i = 0; i < cut.size(); ++i) {
            summary << (i ? ", " : "") << "\"";
            for (char c : cut[i]) {
                const unsigned char u = static_cast<unsigned char>(c);
                if (u < 0x80 && c != '"' && c != '\\') summary << c;
                else { char esc[8]; std::snprintf(esc, sizeof(esc), "\\u%04x", u == 0x85 ? 0x2026 : u == 0x96 ? 0x2013 : u == 0x97 ? 0x2014 : u); summary << esc; }
            }
            summary << "\"";
        }
        summary << "], \"received_bytes\": " << received.size() << ", \"sent_bytes\": " << sent.size()
                << ", \"counters\": {\"frames\": " << link.counters().frames << ", \"bad_crc\": " << link.counters().badCrc
                << ", \"rejected\": " << link.counters().rejected << "}}";
        first = false;
        std::printf("%-28s screen %2d, %3u items, %zu truncated\n", name.c_str(), int(ui.screen()), unsigned(l.count), cut.size());
    }
};

// Synthetic 15-minute windows (age 0 is the newest bucket).
int warmup(unsigned s, unsigned age) {
    std::uint32_t seed = 17u + s * 7919u + age * 31u;
    switch (s) {
        case 0: {  // Box: ambient 23 C rising to the 40 C target, settled for the last minutes
            const int t = int(HistoryLength - 1 - age);
            if (t < 30) return 231 + int(noise(seed) % 3);
            const int rise = 231 + (t - 30) * 4;
            return std::min(rise, 400 + int(noise(seed) % 5)) ;
        }
        case 1: {  // CPU: a slow swing with some jitter
            static const int wave[12] = {0, 9, 17, 22, 24, 21, 14, 6, -2, -7, -9, -5};
            return 48 + wave[(age / 3) % 12] + int(noise(seed) % 13) - 6;
        }
        case 2: return 41 + int((HistoryLength - 1 - age) / 25) + int(noise(seed) % 3);
        default: return 640 - int((HistoryLength - 1 - age) / 12) * 4;
    }
}
int overheat(unsigned s, unsigned age) {
    if (s) return warmup(s, age);
    const int t = int(HistoryLength - 1 - age);
    if (t < 120) return 400 + (t % 7 == 0 ? 2 : 0);
    return 400 + (t - 120) * (t - 120) / 30;
}
int idle(unsigned s, unsigned age) {
    std::uint32_t seed = 3u + s * 101u + age * 7u;
    switch (s) {
        case 0: return 236 + int(noise(seed) % 4);
        case 1: return 3 + int(noise(seed) % 6);
        case 2: return 33 + int(noise(seed) % 2);
        default: return 702;
    }
}
int patchy(unsigned s, unsigned age) {
    if ((age / 20) % 3 == 1) return -10000;  // gaps from missing buckets
    return idle(s, age);
}

using Scenario = std::function<void(Panel&)>;

void idleState(Panel& p, const char* phase, const char* reason, const char* queue) {
    p.s.st = std::string("ph=") + phase + " pct=- rs=" + reason + " net=srv uv=0 clk=1411 ag=1 ld=- pa=-";
    p.s.jb = std::string("id=- q=") + queue;
    p.s.ac1 = "ctx=load ce=1 home=1 load=1 unload=npres clear=0 ret=0 jog=1";
    p.s.mc = "rly=1 th=237 sp=- er=- bm=auto bl=0 li=0 sat=0 lit=0 cut=-";
}
const char* const threeAxes =
    "pt=1 px=12550 py=8020 pz=-325 ax=XYZ sx=10,100,1000 sy=10,100,1000 sz=1,10,100 jx=b jy=b jz=n";
void preheating(Panel& p) { p.s.mc = "rly=1 th=402 sp=400 er=2 bm=auto bl=60 li=0 sat=0 lit=0 cut=-"; }
void captureState(Panel& p) {
    p.s.st = "ph=capturing pct=68 rs=- net=srv uv=1 clk=1911 ag=1 ld=2F pa=-";
    p.s.jb = "id=\"scan-0042\" el=504 eta=1915 dn=68 tt=100 q=1";
    p.s.ac1 = "ctx=pause ce=1 home=job load=job unload=job clear=job ret=job jog=job";
    p.s.ac2 = "ron=job rof=job warm=job cool=job abt=1 rbt=job sdn=job";
    p.s.mc = "rly=1 th=402 sp=400 er=2 bm=auto bl=112 li=230 sat=0 lit=1 cut=-";
}
void temperatureFault(Panel& p, bool acked) {
    p.s.st = "ph=fault pct=68 rs=- net=srv uv=0 clk=1913 ag=1 ld=2F pa=-";
    p.s.jb = "id=\"scan-0042\" el=504 dn=68 tt=100 q=1";
    p.s.ac1 = "ctx=lock ce=fault home=fault load=fault unload=fault clear=fault ret=fault jog=fault";
    p.s.ac2 = "ron=fault rof=1 warm=fault cool=0 abt=1 rbt=fault sdn=fault";
    p.s.mc = "rly=1 th=523 sp=400 er=123 bm=max bl=255 li=0 sat=0 lit=0 cut=TH0_HIGH";
    p.s.faults = {std::string("id=9001 k=temp c=TH0_HIGH t=191242 ak=") + (acked ? "1" : "0") +
                  " a=\"Box 52.3 ^oC\" b=\"Job scan-0042 ^d Capture interrupted\""};
}

// Replies to the panel's GET, power and confirmation traffic like a supervisor would.
void standardResponder(Panel& p, const std::string& line) {
    const auto field = [&](const std::string& key) {
        const auto at = line.find(" " + key + "=");
        if (at == std::string::npos) return std::string();
        const auto start = at + key.size() + 2;
        return line.substr(start, line.find(' ', start) - start);
    };
    if (line.rfind("GET ", 0) == 0) {
        const std::string id = field("id"), what = field("w");
        if (what == "msg") {
            p.toPanel(p.pi.line("MSG g=" + id + " o=0 tn=23 i=812 t=191242 lv=f c=TH0_HIGH x=\"Box temperature 52.3 ^oC above 50.0 ^oC\""));
            p.toPanel(p.pi.line("MSG g=" + id + " o=1 tn=23 i=811 t=191240 lv=w c=COOL_MAX x=\"Blower at maximum\""));
            p.toPanel(p.pi.line("MSG g=" + id + " o=2 tn=23 i=810 t=190710 lv=i c=JOB_ACCEPT x=\"Job scan-0042 accepted for load 0000002F\""));
            p.toPanel(p.pi.line("MSG g=" + id + " o=3 tn=23 i=809 t=190702 lv=i c=READY x=\"Ready reported to processing server\""));
            p.toPanel(p.pi.line("MSG g=" + id + " o=4 tn=23 i=808 t=185955 lv=w c=UV_EVENT x=\"Pi undervoltage detected\""));
            p.toPanel(p.pi.line("PEND g=" + id + " w=msg o=0 n=5 tn=23"));
        } else if (what == "ds") {
            p.toPanel(p.pi.line("DS g=" + id + " o=0 tn=3 i=\"scan-0041\" st=stage"));
            p.toPanel(p.pi.line("DS g=" + id + " o=1 tn=3 i=\"scan-0040\" st=avail x=\"awaiting pickup\""));
            p.toPanel(p.pi.line("DS g=" + id + " o=2 tn=3 i=\"scan-0039\" st=fail x=\"server refused: checksum\""));
            p.toPanel(p.pi.line("PEND g=" + id + " w=ds o=0 n=3 tn=3"));
        }
    } else if (line.rfind("PR ", 0) == 0 && field("a") == "sdn") {
        const std::string id = field("id");
        p.toPanel(p.pi.line("ASK ref=" + id + " k=5D01 a=sdn ttl=30 n=4 q=\"Shut down mfdig-t01?\""));
        p.toPanel(p.pi.line("ASL k=5D01 i=1 lv=n x=\"No active job or movement\""));
        p.toPanel(p.pi.line("ASL k=5D01 i=2 lv=n x=\"Light off ^d Cooling finished ^d Relay off\""));
        p.toPanel(p.pi.line("ASL k=5D01 i=3 lv=n x=\"Storage ready\""));
        p.toPanel(p.pi.line("ASL k=5D01 i=4 lv=w x=\"The panel will lose contact with the Pi.\""));
    }
}

void scenarios(std::vector<std::pair<std::string, Scenario>>& list) {
    list.push_back({"00-splash", [](Panel& p) {
        p.bootAt = p.now;
        p.live = false;
        p.link.poll(p.now);
        p.collect();
        p.tick(500);
    }});
    list.push_back({"01-connecting", [](Panel& p) {
        // Painted over the splash once it times out, so the transition is checked too.
        p.bootAt = p.now;
        p.live = false;
        p.link.poll(p.now);
        p.collect();
        p.render();
        CHECK(p.view.body == Body::Splash);
        p.tick(SplashMs + 500);
    }});
    list.push_back({"02-idle-queue-0", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.start(idle);
    }});
    list.push_back({"03-idle-queue-2", [](Panel& p) {
        idleState(p, "unloaded", "-", "2");
        p.start(idle);
    }});
    list.push_back({"04-idle-queue-unknown", [](Panel& p) {
        idleState(p, "ready", "-", "-");
        p.start(idle);
    }});
    list.push_back({"05-ready-before-start", [](Panel& p) {
        p.s.st = "ph=presented pct=- rs=- net=srv uv=0 clk=1412 ag=1 ld=2F pa=-";
        p.s.jb = "id=- q=1";
        p.s.ac1 = "ctx=start ce=1 home=pres load=pres unload=1 clear=0 ret=1 jog=pres";
        preheating(p);
        p.start(warmup);
    }});
    list.push_back({"06-waiting-dispatch", [](Panel& p) {
        p.s.st = "ph=waiting pct=- rs=\"Waiting for server job\" net=srv uv=0 clk=1414 ag=1 ld=2F pa=-";
        p.s.jb = "id=- q=1";
        p.s.ac1 = "ctx=cancel ce=1 home=disp load=disp unload=disp clear=0 ret=disp jog=disp";
        preheating(p);
        p.start(warmup);
    }});
    list.push_back({"07-offline-idle", [](Panel& p) {
        idleState(p, "offline", "\"Server offline ^d capture blocked ^d local functions available\"", "3");
        p.s.st.replace(p.s.st.find("net=srv"), 7, "net=off");
        p.start(idle);
    }});
    list.push_back({"08-capture", [](Panel& p) {
        captureState(p);
        p.start(warmup);
    }});
    list.push_back({"09-capture-four-digit", [](Panel& p) {
        captureState(p);
        p.s.st = "ph=capturing pct=12 rs=- net=lan uv=0 clk=1511 ag=1 ld=30 pa=-";
        p.s.jb = "id=\"scan-0043\" el=40004 eta=0215 etd=1 dn=1234 tt=9999 q=12";
        p.start(warmup);
    }});
    list.push_back({"10-paused", [](Panel& p) {
        captureState(p);
        p.s.st = "ph=paused pct=68 rs=- net=srv uv=0 clk=1913 ag=1 ld=2F pa=-";
        p.s.ac1 = "ctx=resume ce=1 home=job load=job unload=job clear=job ret=job jog=job";
        p.start(warmup);
    }});
    list.push_back({"11-finalizing", [](Panel& p) {
        captureState(p);
        p.s.st = "ph=finalizing pct=100 rs=\"Releasing the machine for unloading\" net=srv uv=0 clk=1916 ag=1 ld=2F pa=-";
        p.s.jb = "id=\"scan-0042\" el=742 eta=1916 dn=100 tt=100 q=1";
        p.s.ac1 = "ctx=unload ce=busy home=job load=job unload=busy clear=job ret=job jog=job";
        p.start(warmup);
    }});
    list.push_back({"12-complete", [](Panel& p) {
        captureState(p);
        p.s.st = "ph=complete pct=100 rs=\"Fiche finished ^d packaging in background\" net=srv uv=0 clk=1917 ag=1 ld=2F pa=-";
        p.s.jb = "id=\"scan-0042\" el=761 dn=100 tt=100 q=2";
        p.s.ac1 = "ctx=unload ce=1 home=0 load=0 unload=1 clear=0 ret=0 jog=0";
        p.s.mc = "rly=1 th=398 sp=400 er=-2 bm=auto bl=90 li=0 sat=0 lit=0 cut=-";
        p.start(warmup);
    }});
    list.push_back({"13-alert-over-temperature", [](Panel& p) {
        temperatureFault(p, false);
        p.start(overheat);
    }});
    list.push_back({"14-fault-acknowledged", [](Panel& p) {
        temperatureFault(p, false);
        p.start(overheat);
        p.click();  // Acknowledge
        p.s.faults[0].replace(p.s.faults[0].find("ak=0"), 4, "ak=1");
        p.state();
        p.tick(100);
    }});
    list.push_back({"15-alert-memory", [](Panel& p) {
        captureState(p);
        p.s.st = "ph=paused pct=71 rs=\"Paused: memory low\" net=srv uv=0 clk=1914 ag=1 ld=2F pa=-";
        p.s.ac1 = "ctx=resume ce=fault home=job load=job unload=job clear=job ret=job jog=job";
        p.s.faults = {"id=9002 k=mem c=RAM_LOW t=191402 ak=0 a=\"RAM available 41 MB of 922 MB\" b=\"Job scan-0042 ^d paused after tile 71\""};
        p.start(warmup);
    }});
    list.push_back({"16-link-lost", [](Panel& p) {
        captureState(p);
        p.start(warmup);
        p.live = false;
        p.tick(3200);
    }});
    list.push_back({"17-stop-unconfirmed", [](Panel& p) {
        captureState(p);
        p.start(warmup);
        p.live = false;
        p.tick(3200);
        p.ui.turn(1, p.now);
        p.tick(40);
        p.click();  // Stop
    }});
    list.push_back({"18-long-identifiers", [](Panel& p) {
        p.pi.hostname = "mfdig-capture-node-bench-hw15-01";
        captureState(p);
        p.s.jb = "id=\"fiche-2026-12-18-archive-batch-0042-reel-07-a\" el=86399 eta=2359 dn=99999 tt=99999 q=9999";
        p.s.st = "ph=capturing pct=100 rs=- net=srv uv=1 clk=2358 ag=1 ld=2F pa=-";
        p.start(warmup);
    }});
    list.push_back({"19-missing-telemetry", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.s.mc = "rly=- th=- sp=- er=- bm=- bl=- li=- sat=- lit=- cut=-";
        p.s.st = "ph=ready pct=- rs=- net=unk uv=- clk=- ag=1 ld=- pa=-";
        p.start(patchy);
        p.toPanel(p.pi.line("MET b=" + std::to_string(p.bucket + 1) + " th=- sp=- cpu=- ram=- sf=- st=-"));
        p.tick(100);
    }});
    list.push_back({"20-not-homed-relay-off", [](Panel& p) {
        p.s.st = "ph=nothomed pct=- rs=- net=srv uv=0 clk=1405 ag=1 ld=- pa=-";
        p.s.jb = "id=- q=0";
        p.s.ac1 = "ctx=home ce=relay home=relay load=home unload=home clear=0 ret=home jog=home";
        p.s.ac2 = "ron=1 rof=relon warm=relay cool=0 abt=nojob rbt=1 sdn=helper";
        p.s.mc = "rly=0 th=228 sp=- er=- bm=off bl=0 li=0 sat=0 lit=0 cut=-";
        p.s.mv = "pt=0 px=- py=- pz=- ax=XZ sx=10,100,1000 sz=1,10,100 jx=0 jz=0";
        p.start(idle);
    }});
    list.push_back({"21-menu", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.start(idle);
        p.select(2);
    }});
    list.push_back({"22-movement", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.s.ac1 = "ctx=load ce=1 home=1 load=1 unload=npres clear=0 ret=npres jog=1";
        p.s.mv = threeAxes;
        p.start(idle);
        p.select(2);
        p.select(0);
    }});
    list.push_back({"23-jog-z", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.s.mv = threeAxes;
        // The supervisor accepts each one-step move and reports the new position.
        p.responder = [](Panel& q, const std::string& line) {
            standardResponder(q, line);
            if (line.rfind("PR ", 0) != 0 || line.find(" a=jog ") == std::string::npos) return;
            const auto at = line.find(" id=") + 4;
            q.toPanel(q.pi.line("RES ref=" + line.substr(at, line.find(' ', at) - at) + " r=ok"));
            q.s.mv.replace(q.s.mv.find("pz=-325"), 7, "pz=-335");
            q.state();
        };
        p.start(idle);
        p.select(2);
        p.select(0);
        p.select(8);  // Jog Z
        p.select(1);  // Step: edit
        p.turn(1);    // 0.1 mm
        p.click();    // Step: done
        p.tick(300);
        p.select(2);  // Move Z: jog with the knob
        p.turn(-1);   // left: one step down
        p.tick(400);
    }});
    list.push_back({"24-machine", [](Panel& p) {
        captureState(p);
        p.start(warmup);
        p.select(2);
        p.select(1);
    }});
    list.push_back({"25-job", [](Panel& p) {
        captureState(p);
        p.s.jb = "id=\"fiche-2026-12-18-archive-batch-0042-reel-07-a\" el=504 eta=1915 dn=68 tt=100 q=1";
        p.start(warmup);
        p.select(2);
        p.select(2);
    }});
    list.push_back({"26-datasets", [](Panel& p) {
        captureState(p);
        p.start(warmup);
        p.select(2);
        p.select(2);
        p.select(8);
    }});
    list.push_back({"27-messages", [](Panel& p) {
        captureState(p);
        p.start(warmup);
        p.select(2);
        p.select(3);
    }});
    list.push_back({"28-system-pi", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.host.h1 = "ip=192.168.50.21 if=eth0 pr=1 up=93784 cpu=12 ld=34 soc=512 thr=50000 uvn=3";
        p.start(idle);
        p.select(2);
        p.select(4);
        p.select(0);
        p.turn(6);
    }});
    list.push_back({"29-system-panel", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.start(idle);
        p.toPanel("garbage without a newline then a bad frame\n");
        p.toPanel(p.pi.line("ST r=1 ph=ready").replace(4, 1, "9"));
        p.select(2);
        p.select(4);
        p.select(1);
    }});
    list.push_back({"30-power-menu", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.s.ac2 = "ron=0 rof=1 warm=1 cool=0 abt=nojob rbt=1 sdn=helper";
        p.start(idle);
        p.select(2);
        p.select(4);
        p.select(2);
        p.turn(2);
    }});
    list.push_back({"31-power-confirm", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.s.ac2 = "ron=0 rof=1 warm=1 cool=0 abt=nojob rbt=1 sdn=1";
        p.start(idle);
        p.select(2);
        p.select(4);
        p.select(2);
        p.select(2);  // Shut down Pi -> supervisor confirmation
    }});
    list.push_back({"32-version-mismatch", [](Panel& p) {
        p.live = false;
        p.link.poll(p.now);
        p.collect();
        p.toPanel(p.pi.line("HELLO pv=3 pm=0 pb=5A17C0DE ep=00000001 hb=00000001 hn=\"mfdig-t01\""));
        p.tick(200);
    }});
    list.push_back({"33-pi-rebooting", [](Panel& p) {
        idleState(p, "ready", "-", "0");
        p.start(idle);
        p.responder = [](Panel& q, const std::string& line) {
            standardResponder(q, line);
            if (line.rfind("PR ", 0) == 0 && line.find(" a=rbt ") != std::string::npos) {
                const auto at = line.find(" id=") + 4;
                const std::string id = line.substr(at, line.find(' ', at) - at);
                q.toPanel(q.pi.line("ASK ref=" + id + " k=5D02 a=rbt ttl=30 n=1 q=\"Reboot mfdig-t01?\""));
                q.toPanel(q.pi.line("ASL k=5D02 i=1 lv=w x=\"The panel will lose contact with the Pi.\""));
            }
            if (line.rfind("ANS ", 0) == 0 && line.find(" y=1 ") != std::string::npos) {
                const auto at = line.find(" id=") + 4;
                q.toPanel(q.pi.line("RES ref=" + line.substr(at, line.find(' ', at) - at) + " r=ok"));
                q.live = false;
            }
        };
        p.select(2);
        p.select(4);
        p.select(2);
        p.select(1);  // Reboot Pi
        p.turn(2);
        p.click();  // Confirm
        p.ui.turn(100, p.now);
        p.tick(40);
        p.click();  // Status
        p.tick(3200);
    }});
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) outDir = argv[1];
    std::filesystem::create_directories(outDir + "/previews");
    std::filesystem::create_directories(outDir + "/fixtures");
    std::vector<std::pair<std::string, Scenario>> list;
    scenarios(list);
    std::ofstream summary(outDir + "/previews.json");
    summary << "{\"hardware_accessed\": false, \"width\": " << Width << ", \"height\": " << Height
            << ", \"view_bytes\": " << sizeof(View) << ", \"layout_bytes\": " << sizeof(Layout)
            << ", \"link_bytes\": " << sizeof(Link) << ", \"ui_bytes\": " << sizeof(Ui)
            << ", \"renderer_bytes\": " << sizeof(Renderer) << ", \"previews\": [\n";
    bool first = true;
    for (auto& [name, scenario] : list) {
        Panel p;
        p.responder = standardResponder;
        scenario(p);
        p.shot(name, summary, first);
    }
    summary << "\n], \"checks\": " << checks << ", \"failures\": " << failures << "}\n";
    std::printf("panel host previews: %zu, checks: %d, failures: %d\n", list.size(), checks, failures);
    return failures ? 1 : 0;
}
