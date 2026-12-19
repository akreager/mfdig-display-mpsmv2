// HW1.5 operator panel firmware: the protocol 2 link, the shared input policy and
// the native renderer on the Select Mini V2 board. No printer application, updater,
// Wi-Fi or credentials. This loader-test branch adds one thing: an accepted LDR frame
// reboots the panel into the ESP8266 ROM serial loader, so the Pi can flash it
// without a knob hold or EN cycle, and the loader returns by a true chip reset
// (panel_rom_loader.cpp). The panel renders supervisor state and sends operator
// intents; it never decides machine policy or manufactures progress.
#include <new>

#include "esp8266_arduino.hpp"
#include "panel/link.hpp"
#include "panel/render.hpp"
#include "panel/ui.hpp"

[[noreturn]] void panelRebootIntoLoader();  // panel_rom_loader.cpp

namespace {
using namespace mfdig::panel;

const char marker[] PROGMEM = "MFDIG_MPSMV2_PANEL_P2_V1";
constexpr char Firmware[] = "hw15p-ldr-t2";  // loader-test branch  // HELLO fw=, at most 12 characters
static_assert(sizeof(Firmware) <= 13, "firmware label");
constexpr std::uint32_t RebuildMs = 100;  // view rebuild cadence without new input or bytes
constexpr unsigned RxPerLoop = 256;

mpsm::Esp8266DisplayIo io;
mpsm::Display display(io);
mpsm::Esp8266Inputs inputs;

// The panel adapter for the renderer's one-scanline spans.
class DisplaySink final : public Sink {
public:
    bool write(unsigned x, unsigned y, unsigned count, const std::uint16_t* pixels) override {
        return display.writePixels({std::uint16_t(x), std::uint16_t(y), std::uint16_t(count), 1}, pixels, count);
    }
};

// Link and Ui need the boot identity, so they are built in setup, never on the stack.
struct App {
    explicit App(std::uint32_t boot) : link(boot, Firmware), ui(link) {}
    Link link;
    Ui ui;
};
alignas(App) unsigned char appStorage[sizeof(App)];
App* app = nullptr;
Renderer renderer;
DisplaySink sink;
View view;  // the desired screen; the renderer paints from its own copy
bool visible = false, touched = false;
std::uint32_t lastBuild = 0;

// A new identity each boot from the hardware generator and the cycle counter.
// The supervisor binds requests and duplicate suppression to it; zero is invalid.
std::uint32_t bootIdentity() {
    std::uint32_t id = ESP.getCycleCount();
    for (int i = 0; i < 4; ++i) id = (id << 7 | id >> 25) ^ RANDOM_REG32;
    return id ? id : 0x6D666467u;
}

void drainTx(Link& link) {
    char out[64];
    for (;;) {
        const int room = Serial.availableForWrite();
        if (room <= 0) return;
        const std::size_t n = link.tx().take(out, std::size_t(room) < sizeof(out) ? std::size_t(room) : sizeof(out));
        if (!n) return;
        Serial.write(reinterpret_cast<const std::uint8_t*>(out), n);
    }
}
}  // namespace

void setup() {
    Serial.setRxBufferSize(1024);
    Serial.begin(115200, SERIAL_8N1, SERIAL_FULL);
    Serial.setDebugOutput(false);
    app = new (appStorage) App(bootIdentity());
    if (pgm_read_byte(marker) == 'M') display.begin(mpsm::V2Profile::stock_spi_hz);
    inputs.begin();  // GPIO0 low at boot (bootloader entry) is not a press
}

void loop() {
    Link& link = app->link;
    Ui& ui = app->ui;
    const std::uint32_t now = millis();
    bool changed = false;

    unsigned bytes = 0;
    for (; bytes < RxPerLoop && Serial.available(); ++bytes) link.receive(char(Serial.read()), now);
    changed |= bytes != 0;

    const auto input = inputs.poll();
    if (input.rotation && !input.rotation_overflow) {
        ui.turn(input.rotation, now);
        touched = changed = true;
    }
    if (input.button & mpsm::Pressed) {
        ui.press(now);
        touched = changed = true;
    }
    if (input.button & mpsm::Released) {
        ui.release(now);
        changed = true;
    }

    link.poll(now);
    ui.poll(now);
    drainTx(link);  // Stop leaves first: the queue sends urgent frames at the next boundary

    if (link.loaderRequested()) {
        if (!link.tx().idle()) return;  // the LDR reply first
        Serial.flush();
        display.setEnabled(false);  // a stale screen must not look live while flashing
        delay(50);
        panelRebootIntoLoader();  // the ROM loader autobauds on the host's sync
    }

    if (!display.ready()) return;
    if (!renderer.busy() && (changed || !renderer.hasFrame() || now - lastBuild >= RebuildMs)) {
        if (splashing(link, now, touched)) buildSplash(view, link);
        else ui.build(view, now);
        lastBuild = now;
    }
    renderer.paint(sink, view);
    if (!visible && renderer.hasFrame()) visible = display.setEnabled(true);
    drainTx(link);
}
