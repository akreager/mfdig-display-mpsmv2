// Host only. Exercise the same scanlines and display transactions as the panel.
#include "mfdig/render.hpp"
#include "mpsm/quadrature.hpp"
#include <cassert>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace mfdig;

struct MockIo : mpsm::DisplayIo {
    bool claim() override { return true; }
    void release() override {}
    bool configureSpi(uint32_t hz) override { return hz == 40000000; }
    bool pinMode(uint8_t,mpsm::PinMode) override { return true; }
    bool writePin(uint8_t,bool) override { return true; }
    bool setWordBits(uint8_t) override { return true; }
    bool transferWord(uint16_t) override { return true; }
    void delayMs(uint16_t) override {}
    void service() override {}
};

struct Raster : mpsm_ui::SpanSink {
    MockIo io;
    mpsm::Display display{io};
    mpsm_ui::PanelSpanSink panel{display};
    Renderer renderer;
    std::vector<uint16_t> frame = std::vector<uint16_t>(854*480);
    unsigned pixels = 0;
    Raster() { assert(display.begin(mpsm::V2Profile::stock_spi_hz)); }
    bool write(unsigned x,unsigned y,unsigned n,const uint16_t* row) override {
        assert(x+n <= 854 && y < 480 && n > 0);
        assert(panel.write(x,y,n,row));
        std::copy_n(row,n,frame.begin()+854*y+x);
        pixels += n;
        return true;
    }
    unsigned paint(const Screen& s) {
        unsigned calls = 1;
        pixels = 0;
        while (!renderer.paint(*this,s)) assert(++calls <= 960);
        return calls;
    }
    void check(const Screen& s, const std::string& name) {
        auto calls = paint(s);
        Raster fresh;
        fresh.paint(s);
        assert(frame == fresh.frame && fresh.pixels == 854*480);
        for (int y=0; y<480; ++y)
            for (int x=0; x<854; ++x)
                if (x<26 || x>=828 || y<15 || y>=465) assert(frame[y*854+x]==frame[0]);
        assert(paint(s)==1 && pixels==0);
        std::ofstream out(name+".ppm",std::ios::binary);
        out<<"P6\n854 480\n255\n";
        for (auto p : frame) {
            unsigned r=p>>11, g=(p>>5)&63, b=p&31;
            out.put((r<<3)|(r>>2)).put((g<<2)|(g>>4)).put((b<<3)|(b>>2));
        }
        assert(out.good());
        std::cout << name << " matched clean raster in " << calls << " polls\n";
    }
};

void controls() {
    Demo d;
    mpsm::QuadratureDecoder encoder;
    encoder.reset(3);
    for (int sign : {1,-1}) {
        for (int i=0; i<10; ++i) {
            int before = d.view().selection;
            for (int pin : {2,0,1,3}) {
                auto delta = encoder.edge(sign==1 || pin==0 || pin==3 ? pin : 3-pin);
                d.poll(0,delta*mpsm::V2Profile::encoder_direction);
                assert(d.view().selection == (before+3+(pin==3 ? sign : 0))%3);
            }
        }
    }
    d.poll(12000);
    mpsm::ButtonDebouncer button;
    button.reset(true,12000);
    auto press = [&](bool high, unsigned time) { d.poll(time,0,button.update(high,time)); };
    auto rev = d.view().revision;
    for (unsigned t=12000; t<=14000; t+=10) press(false,t);
    press(true,14001);
    press(true,14021);
    d.poll(17020);
    assert(d.view().revision==rev+1 && d.view().job.state==State::Paused && d.view().job.done==10);
    press(false,17021);
    press(false,17041);
    press(true,17042);
    press(true,17062);
    assert(d.view().revision==rev+2 && d.view().job.state==State::Capturing);
    d.poll(18041);
    assert(d.view().job.done==11);
    d.poll(18042,-1,mpsm::Pressed);
    assert(d.view().job.done==0 && d.view().job.state==State::Idle);
    for (unsigned t=18042; t<200000; t+=101) {
        d.poll(t);
        assert(d.view().job.percent()<=100);
    }
    assert(d.view().job.percent()==100 && d.view().job.state==State::Complete);
    std::cout << "PASS 10+10 detents, hold/release/repress, 5s pause, resume, restart, saturation\n";
}

void bridge(Raster& r) {
    Demo d;
    uint32_t start = UINT32_MAX - 43500;
    d.poll(start,2,mpsm::Pressed);
    d.poll(start+42000);
    r.check(d.view(),"mid-scan");
    // One fake polling cycle per millisecond, fragments delivered from stdin.
    uint32_t now = UINT32_MAX - 1500;
    auto frame = [&]() {
        std::string wire;
        assert(std::getline(std::cin,wire));
        auto revision = d.view().revision;
        for (char c : wire) {
            d.receive(c,now++);
            d.poll(now);
            assert(d.view().revision==revision);
        }
        d.receive('\n',now);
    };
    frame();
    assert(d.view().source==Source::Simulated && d.view().job.done==37 &&
           d.view().job.total==351 && std::string(d.view().job.fiche)=="MF-0042");
    auto received = now;
    auto latency = (now - (UINT32_MAX - 1500)) + r.paint(d.view());
    std::cout << "JOB visible in " << latency << " simulated ms at one poll/ms\n";
    assert(latency <= 1000);
    assert(r.pixels>0 && r.pixels<854*480);
    r.check(d.view(),"uart");
    auto revision = d.view().revision;
    frame();
    assert(d.rx.badCrc==1);
    frame();
    assert(d.rx.oversized==1);
    for (int i=0;i<5;++i) frame();
    d.poll(received+2999);
    assert(d.view().revision==revision && d.view().job.done==37 && r.paint(d.view())==1 && !r.pixels);
    d.poll(received+3000);
    assert(d.view().source==Source::Stale);
    r.check(d.view(),"stale");
    now = received+3100;
    frame();
    assert(d.view().source==Source::Simulated && d.view().job.done==99);
    assert(d.rx.badCrc==1 && d.rx.oversized==1);
    r.check(d.view(),"recovered");
    d.poll(now,2,mpsm::Pressed);
    assert(d.view().source==Source::Local && d.view().job.done==0);
    r.check(d.view(),"restart");
    std::cout << "PASS fragmented JOB, simulated latency, CRC, 200/201 bytes, invalid fields, rollover, 3s stale, recovery\n";
}

int main() {
    controls();
    Raster r;
    Demo d;
    r.check(d.view(),"idle");
    d.poll(44000);
    assert(d.view().job.done==42);
    // Change selection while still painting the previous snapshot.
    for (int i=0;i<80;++i) assert(!r.renderer.paint(r,d.view()));
    d.poll(44000,1,mpsm::Pressed);
    assert(d.view().job.state==State::Fault);
    r.check(d.view(),"fault");
    d.poll(44001,0,mpsm::Pressed);
    d.poll(146001);
    r.check(d.view(),"complete");
    d.poll(146002,0,mpsm::Pressed);
    assert(d.view().job.done==0 && d.view().job.state==State::Capturing);
    d.poll(146002,2,mpsm::Pressed);
    d.poll(153002,0,mpsm::Pressed);
    r.check(d.view(),"paused");
    bridge(r);
}
