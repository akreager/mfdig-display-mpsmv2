// Dedicated operator-authorized maintenance bootstrap, NOT production firmware.
// Parent must exclude main.cpp/UI/display sources in the maintenance environment.
// No encoder/GPIO reads, LCD/SPI drawing, motion actions, relay queue or reboot.
#if defined(MPSM_MAINTENANCE_IMAGE) || defined(MPSM_MAINTENANCE_BOOTSTRAP) || defined(MPSM_MAINTENANCE_MONITOR_HOST_TEST)
#if defined(MPSM_MAINTENANCE_IMAGE) && (!defined(MPSM_MAINTENANCE_OPERATOR_ARMED) || MPSM_MAINTENANCE_OPERATOR_ARMED != 1)
#error "Dedicated maintenance image requires explicit operator-armed build authorization"
#endif

#ifndef MPSM_MAINTENANCE_MONITOR_HOST_TEST
#include <Arduino.h>
#include <ESP8266WiFi.h>
#endif
#include <math.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "wire.hpp"
#include "update_manager.hpp"

#ifndef MPSM_MAINTENANCE_MONITOR_HOST_TEST
const char MaintenanceApplicationMarker[] PROGMEM =
    "MPSM_DEDICATED_OPERATOR_MAINTENANCE_NOT_PRODUCTION_0.1.1";
#endif

namespace {
// Only safety-relevant incoming fields are retained. No model claims the peer
// is idle when it is absent. Once a UI1 peer is seen it must remain fresh; known
// busy/job/target/nonfinite/malformed STATE latches refusal until explicit reset.
class BootstrapMonitor {
 public:
  void start(uint32_t now) { armedAt_ = now; }
  bool safe(uint32_t now) const {
    if (unsafe_ || uint32_t(now - armedAt_) >= mpsm::kUpdateSessionMs) return false;
    if (peer_) return stateSeen_ && uint32_t(now - stateAt_) < 1500;
    // Only this dedicated, explicitly authorized image may use the operator's
    // independent USB idle/heater-zero confirmation with no compatible peer.
    // This is an attestation, not fabricated STATE or production auto-entry.
    return true;
  }
  bool peer() const { return peer_; }
  void ingest(const ui1::Packet& packet, uint32_t now) {
    if (!strcmp(packet.verb, "JOB")) {
      peer_ = true;
      // Empty job must be exactly ',0,0'. Any named/current job forbids updating.
      if (strcmp(packet.payload, ",0,0")) unsafe_ = true;
      return;
    }
    if (strcmp(packet.verb, "STATE")) return;
    peer_ = true;
    char text[141];
    strcpy(text, packet.payload);
    char* fields[13];
    fields[0] = text;
    for (size_t i = 1; i < 13; ++i) {
      char* comma = strchr(fields[i - 1], ',');
      if (!comma) { unsafe_ = true; return; }
      *comma = 0;
      fields[i] = comma + 1;
    }
    if (strchr(fields[12], ',')) { unsafe_ = true; return; }
    double values[13];
    for (size_t i = 0; i < 13; ++i) {
      // Strict finite decimal input, no whitespace/hex/NaN/Inf coercion.
      const char* p = fields[i];
      if (*p == '+' || *p == '-') ++p;
      bool digit = false;
      while (*p >= '0' && *p <= '9') { ++p; digit = true; }
      if (*p == '.') { ++p; while (*p >= '0' && *p <= '9') { ++p; digit = true; } }
      if (!digit || *p) { unsafe_ = true; return; }
      char* end;
      errno = 0;
      values[i] = strtod(fields[i], &end);
      if (*end || errno == ERANGE || !isfinite(values[i])) { unsafe_ = true; return; }
    }
    if (values[0] != 0 || values[4] != 0 || values[6] != 0 || values[12] != 0 ||
        values[1] < 0 || values[1] > 100 || values[2] < 0 ||
        values[3] < -50 || values[3] > 600 || values[5] < -50 || values[5] > 300 ||
        values[11] < 0 || values[11] > 7 || floor(values[11]) != values[11]) {
      unsafe_ = true;
      return;
    }
    stateSeen_ = true;
    stateAt_ = now;
  }
 private:
  uint32_t armedAt_ = 0, stateAt_ = 0;
  bool peer_ = false, stateSeen_ = false, unsafe_ = false;
};

#ifndef MPSM_MAINTENANCE_MONITOR_HOST_TEST
class Maintenance {
 public:
  Maintenance() : updates_(safePoll, updateReply, this) {}
  void begin() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
    Serial.setRxBufferSize(2048);
    Serial.begin(115200, SERIAL_8N1, SERIAL_FULL, 1);
    Serial.setDebugOutput(false);
    monitor_.start(millis());
    // Deployment of this explicitly operator-armed, non-production image is
    // local authorization. AP credentials/key remain exactly the retained build.
    updates_.beginOta(millis());  // No display callback needed; stable private AP.
  }
  void loop() {
    pump(true);
    const uint32_t now = millis();
    query(now);
    updates_.tick(now);
    // Commit-pending deliberately stays idle awaiting explicit operator reset.
    // Error/session expiry does NOT silently re-arm or reopen WiFi.
    delay(1);
  }
 private:
  BootstrapMonitor monitor_;
  ui1::Decoder decoder_;
  mpsm::EspUpdateService updates_;
  uint32_t queryAt_ = 0;
  uint16_t querySeq_ = 40000;
  void pump(bool dispatchUpdates) {
    // Bound work, even if an unrelated peer floods serial input.
    for (unsigned n = 0; n < 512 && Serial.available(); ++n) {
      if (decoder_.feed(uint8_t(Serial.read())) != ui1::Event::Packet) continue;
      // feed() polls safety and may pump serial recursively. Keep its fields
      // stable even if the decoder receives another packet during that poll.
      const ui1::Packet packet = decoder_.packet();
      const uint32_t now = millis();
      if (!strncmp(packet.verb, "UPDATE_", 7)) {
        if (dispatchUpdates) updates_.feed(packet.verb, packet.payload, packet.seq, now);
      } else monitor_.ingest(packet, now);
    }
  }
  void query(uint32_t now) {
    // An absent/legacy peer in dedicated operator mode receives NO packets.
    // Never interleave telemetry queries with the exclusive UART upload owner.
    if (!monitor_.peer() || !monitor_.safe(now) || updates_.commitPending() ||
        updates_.uart().exclusive() || uint32_t(now - queryAt_) < 500) return;
    queryAt_ = now;
    char line[ui1::max_line];
    if (++querySeq_ == 0) ++querySeq_;
    const size_t length = ui1::encode(querySeq_, "STATE", "", line, sizeof(line));
    if (length) Serial.write(reinterpret_cast<const uint8_t*>(line), length);
  }
  static bool safePoll(void* context, uint32_t) {
    auto& self = *static_cast<Maintenance*>(context);
    self.pump(false);   // No recursive feed/tick during SPI write/readback.
    const uint32_t now = millis();
    self.query(now);    // Only STATE queries to an already known peer.
    return self.monitor_.safe(now);
  }
  static void updateReply(void*, uint16_t seq, const char* verb, const char* payload) {
    char line[ui1::max_line];
    const size_t length = ui1::encode(seq, verb, payload, line, sizeof(line));
    if (length) Serial.write(reinterpret_cast<const uint8_t*>(line), length);
  }
};
Maintenance maintenance;
#endif
}  // namespace

#ifndef MPSM_MAINTENANCE_MONITOR_HOST_TEST
void setup() { maintenance.begin(); }
void loop() { maintenance.loop(); }
#endif
#endif  // MPSM_MAINTENANCE_IMAGE
