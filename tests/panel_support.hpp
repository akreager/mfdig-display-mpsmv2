#pragma once
// Scripted supervisor for host checks and previews: byte-valid protocol 2 frames.
#include "mfdig/panel/link.hpp"

#include <cstdio>
#include <string>
#include <vector>

extern int failures, checks;
#define CHECK(x)                                                                 \
    do {                                                                         \
        ++checks;                                                                \
        if (!(x)) {                                                              \
            ++failures;                                                          \
            std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x); \
        }                                                                        \
    } while (0)

namespace mfdig::panel::test {

inline std::string framed(const std::string& body) {
    char tail[8];
    std::snprintf(tail, sizeof(tail), " *%04X\n", unsigned(crc16(body)));
    return body + tail;
}

inline void feed(Link& link, const std::string& bytes, std::uint32_t now) {
    for (char c : bytes) link.receive(c, now);
}

inline std::string drain(Link& link) {
    std::string out;
    char buffer[64];
    for (std::size_t n; (n = link.tx().take(buffer, sizeof(buffer)));) out.append(buffer, n);
    return out;
}

inline std::string hex8(std::uint32_t v) {
    char out[9];
    std::snprintf(out, sizeof(out), "%08X", unsigned(v));
    return out;
}

// The supervisor end: one sequence counter per direction.
struct Pi {
    std::uint16_t seq = 0;
    std::string hostname = "mfdig-t01";
    std::string line(const std::string& typeAndFields) {
        const auto space = typeAndFields.find(' ');
        std::string body = typeAndFields.substr(0, space) + " " + std::to_string(seq++);
        if (space != std::string::npos) body += typeAndFields.substr(space);
        return framed(body);
    }
    std::string hello(std::uint32_t panelBoot, std::uint32_t epoch, std::uint32_t hostBoot) {
        return line("HELLO pv=2 pm=0 pb=" + hex8(panelBoot) + " ep=" + hex8(epoch) + " hb=" + hex8(hostBoot) +
                    " hn=\"" + hostname + "\" bv=\"0.1.0\"");
    }
};

// One state group. Each string is the frame body after "TYPE SEQ r=REV".
struct SnapshotScript {
    std::string st = "ph=ready pct=- rs=- net=srv uv=0 clk=1423 ag=1 ld=- pa=-";
    std::string jb = "id=- q=0";
    std::string ac1 = "ctx=load ce=1 home=1 load=1 unload=npres clear=0 ret=0 jog=1";
    std::string ac2 = "ron=0 rof=1 warm=1 cool=0 abt=nojob rbt=1 sdn=1";
    std::string mv = "pt=1 px=0 py=0 pz=0 ax=XZ sx=10,100,1000 sz=10,100 jx=b jz=b";
    std::string mc = "rly=1 th=412 sp=450 er=- bm=auto bl=0 li=0 sat=0 lit=0 cut=-";
    std::vector<std::string> faults;
    std::string render(Pi& pi, std::uint32_t rev, int countOffset = 0) const {
        const std::string r = " r=" + std::to_string(rev) + " ";
        // One statement per frame: the sequence numbers follow the wire order.
        std::string out = pi.line("ST" + r + st);
        out += pi.line("JB" + r + jb);
        out += pi.line("AC1" + r + ac1);
        out += pi.line("AC2" + r + ac2);
        out += pi.line("MV" + r + mv);
        out += pi.line("MC" + r + mc);
        for (const auto& f : faults) out += pi.line("FL" + r + f);
        const int n = 6 + int(faults.size()) + countOffset;
        return out + pi.line("END r=" + std::to_string(rev) + " n=" + std::to_string(n));
    }
};

struct HostScript {
    std::string h1 = "ip=192.168.50.21 if=eth0 pr=1 up=93784 cpu=12 ld=34 soc=512 thr=0";
    std::string h2 = "ma=612000 mt=944000 ca=118000 ct=262144 rf=9100 rt=14800 bf=61200 bt=117800 tf=118342";
    std::string h3 = "img=\"mfdig-pi-2026.12.18\" sv=\"0.4.2\" agt=1 aa=2";
    std::string cf = "tlo=150 thi=600 vid=1A2B vp=\"/srv/mfdig\"";
    std::string render(Pi& pi, std::uint32_t rev) const {
        const std::string h = " h=" + std::to_string(rev) + " ";
        std::string out = pi.line("H1" + h + h1);
        out += pi.line("H2" + h + h2);
        out += pi.line("H3" + h + h3);
        out += pi.line("CF" + h + cf);
        return out + pi.line("HEND h=" + std::to_string(rev) + " n=4");
    }
};

// Bind a fresh link: panel HELLO, supervisor HELLO with epoch E0000001.
inline void linkUp(Link& link, Pi& pi, std::uint32_t now) {
    link.poll(now);
    drain(link);
    feed(link, pi.hello(link.panelBoot(), 0xE0000001, 0xB0000001), now);
    link.poll(now);
    drain(link);
    while (link.next() != Event::None) {}
}
}  // namespace mfdig::panel::test
