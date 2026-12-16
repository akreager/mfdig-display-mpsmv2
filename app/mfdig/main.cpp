#include "esp8266_arduino.hpp"
#include "render.hpp"

namespace {
const char marker[] PROGMEM = "MFDIG_MPSMV2_OFFLINE_DEMO_V1";
mpsm::Esp8266DisplayIo io;
mpsm::Display display(io);
mpsm_ui::PanelSpanSink panel(display);
mpsm::Esp8266Inputs inputs;
mfdig::Demo demo;
mfdig::Renderer renderer;
bool visible = false;
}

void setup() {
    Serial.setRxBufferSize(512);
    Serial.begin(115200, SERIAL_8N1, SERIAL_RX_ONLY);
    Serial.setDebugOutput(false);
    if (pgm_read_byte(marker) == 'M') display.begin(mpsm::V2Profile::stock_spi_hz);
    inputs.begin();
}

void loop() {
    const auto input = inputs.poll();
    const auto now = millis();
    for (unsigned i = 0; i < 64 && Serial.available(); ++i)
        demo.receive(char(Serial.read()),now);
    demo.poll(now,input.rotation,input.button);
    if (display.ready()) {
        renderer.paint(panel,demo.view());
        if (!visible && renderer.hasFrame()) visible = display.setEnabled(true);
    }
    yield();
}
