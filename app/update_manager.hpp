#pragma once

#include <stddef.h>
#include <stdint.h>

// Parent's dedicated bootstrap environment spelling is an explicit shorthand
// for the non-production, operator-armed image. Never set this on production.
#ifdef MPSM_MAINTENANCE_BOOTSTRAP
#ifndef MPSM_MAINTENANCE_IMAGE
#define MPSM_MAINTENANCE_IMAGE 1
#endif
#ifndef MPSM_MAINTENANCE_OPERATOR_ARMED
#define MPSM_MAINTENANCE_OPERATOR_ARMED 1
#endif
#endif

#ifdef ARDUINO
#include <Arduino.h>
#include <Updater.h>
#include <bearssl/bearssl.h>
#endif

namespace mpsm {

constexpr uint32_t kUpdateLimit = 0x100000;
constexpr uint32_t kUpdateTimeoutMs = 30000;
constexpr uint32_t kUpdateSessionMs = 15 * 60 * 1000;
constexpr size_t kUpdateChunk = 48;
constexpr const char* kUpdateApSsid = "MPSMV2-maintenance";
constexpr const char* kUpdateApAddress = "192.168.4.1";
inline bool updateTransferExpired(bool receiving,uint32_t now,uint32_t started,uint32_t activity) {
  return receiving && (uint32_t(now-activity)>=kUpdateTimeoutMs || uint32_t(now-started)>=kUpdateSessionMs);
}
// Sanity-check provisioning; callers must still generate cryptographically
// random per-build secrets. Shared by the embedded adapter and offline tests.
bool updateCredentialsValid(const char* keyHex, const char* password);
bool updateApCredentialsValid(const char* code); // separate >=12-character random local AP code

// Incremental validator for Arduino ESP8266 3.1.2 elf2bin output, NOT stock
// firmware or a full-chip image. CRC fields at 0x1010 are part of this format.
class UpdateImageValidator {
 public:
  void reset(uint32_t length, uint8_t flashMode);
  bool add(const uint8_t* bytes, size_t length);
  bool finish() const;
  bool initialHeaderValid() const { return initialValid_; }
 private:
  bool header();
  bool segment();
  uint32_t length_ = 0, position_ = 0, crc_ = 0xffffffff;
  uint32_t declaredLength_ = 0, declaredCrc_ = 0;
  uint32_t remaining_ = 0, entry_ = 0;
  uint32_t addresses_[5] = {}, lengths_[5] = {};
  uint8_t buffer_[8] = {}, used_ = 0, count_ = 0, index_ = 0;
  uint8_t mode_ = 0, checksum_ = 0xef;
  enum class Phase { Header, Segment, Data, Padding, Gap, Done };
  Phase phase_ = Phase::Header;
  bool app_ = false, valid_ = false, initialValid_ = false, entryValid_ = false;
};

class UpdatePlatform {
 public:
  virtual ~UpdatePlatform() = default;
  // Normally: fresh idle telemetry, no movement/job, targets exactly zero and
  // exclusive owner. Explicit physical recovery may use the parent's bounded
  // operator attestation instead; never fabricate a motion STATE to do so.
  virtual bool safe(uint32_t now) = 0;
  virtual bool configured() = 0;
  virtual bool random(uint8_t* out, size_t length) = 0;
  virtual void hmac(const char* text, uint8_t out[32]) = 0;
  virtual void hashBegin() = 0;
  virtual void hashAdd(const uint8_t* bytes, size_t length) = 0;
  virtual void hashEnd(uint8_t out[32]) = 0;
  virtual uint32_t flashSize() = 0;
  virtual uint32_t updateBoundary() = 0;
  virtual uint32_t sketchSize() = 0;
  virtual uint8_t flashMode() = 0;
  virtual bool begin(uint32_t length) = 0;
  virtual bool write(const uint8_t* bytes, size_t length) = 0;
  virtual bool endExact() = 0;
  // Must discard staging WITHOUT committing an eboot command, even at EOF.
  virtual void abort() = 0;
};

class UpdateManager {
 public:
  enum class State { Idle, UartReady, Receiving, CommitPending };
  using Reply = void (*)(void* context, uint16_t seq, const char* verb,
                         const char* payload);
  UpdateManager(UpdatePlatform& platform, Reply reply, void* context = nullptr);
  bool beginUart(uint32_t now);  // Explicit local UI or guarded native-USB UART entry only.
  bool feed(const char* verb, const char* payload, uint16_t seq, uint32_t now);
  void tick(uint32_t now);
  void cancel();                // Local cancellation, not a wire auth bypass.
  State status() const { return state_; }
  uint32_t received() const { return offset_; }
  uint32_t declaredSize() const { return size_; }
  const char* lastError() const { return error_; }
  // UART owner stays locked after commit until the parent deliberately reboots.
  bool exclusive() const { return state_ != State::Idle; }
 private:
  bool fail(uint16_t seq, const char* code);
  void reply(uint16_t seq, const char* verb, const char* payload);
  void ack(uint16_t seq, const char* request);
  bool tag(const char* encoded, const char* domain, bool manifest);
  UpdatePlatform& platform_;
  Reply reply_;
  void* context_;
  State state_ = State::Idle;
  uint32_t started_ = 0, activity_ = 0, size_ = 0, offset_ = 0;
  char nonce_[33] = {}, digestHex_[65] = {}, beginPayload_[141] = {};
  uint8_t expectedHash_[32] = {}, lastBytes_[kUpdateChunk] = {};
  uint32_t lastOffset_ = 0;
  size_t lastLength_ = 0;
  uint16_t lastSeq_ = 0, beginSeq_ = 0, endSeq_ = 0;
  char endPayload_[45] = {};
  const char* error_ = "";
  bool hello_ = false;
  UpdateImageValidator image_;
};

#ifdef ARDUINO
class EspUpdatePlatform : public UpdatePlatform,
                          private UpdaterHashClass, private UpdaterVerifyClass {
 public:
  using SafetyPoll = bool (*)(void*, uint32_t);
  EspUpdatePlatform(SafetyPoll poll, void* context);
  bool safe(uint32_t now) override;
  bool configured() override;
  bool random(uint8_t* out, size_t length) override;
  void hmac(const char* text, uint8_t out[32]) override;
  void hashBegin() override;
  void hashAdd(const uint8_t* bytes, size_t length) override;
  void hashEnd(uint8_t out[32]) override;
  uint32_t flashSize() override;
  uint32_t updateBoundary() override;
  uint32_t sketchSize() override;
  uint8_t flashMode() override;
  bool begin(uint32_t length) override;
  bool write(const uint8_t* bytes, size_t length) override;
  bool endExact() override;
  void abort() override;
 private:
  void begin() override;
  void add(const void* data, uint32_t length) override;
  void end() override;
  int len() override { return 32; }
  const void* hash() override { return readbackHash_; }
  const unsigned char* oid() override;
  uint32_t length() override { return 0; }  // UART manifest carries authentication.
  bool verify(UpdaterHashClass*, const void*, uint32_t length) override;
  SafetyPoll poll_;
  void* context_;
  uint8_t key_[32] = {};
  bool configured_ = false;
  br_sha256_context hash_;
  uint8_t expectedReadback_[32] = {}, readbackHash_[32] = {};
  UpdateImageValidator readbackImage_;
  bool readbackValid_ = false;
};

// Physically armed AP recovery uses Wi-Fi authentication only. Update's existing
// readback-signature callback validates an unkeyed SHA256 integrity trailer and
// LE32(32), plus exact image/CRC/layout and fresh safety gates before commit.
class EspUpdateService : private UpdaterHashClass, private UpdaterVerifyClass {
 public:
  using OtaInfo = void (*)(void*, const char* ssid, const char* password,
                          const char* address);
  EspUpdateService(EspUpdatePlatform::SafetyPoll poll, UpdateManager::Reply reply,
                   void* context = nullptr);
  bool beginUart(uint32_t now);
  bool beginOta(uint32_t now, OtaInfo info = nullptr);
  bool feed(const char* verb, const char* payload, uint16_t seq, uint32_t now);
  void tick(uint32_t now);
  void cancel();
  bool exclusive() const;
  bool commitPending() const;
  int otaErrorCode() const { return otaErrorCode_; }
  uint8_t otaUpdateError() const { return otaUpdateError_; }
  bool otaEnabled() const { return otaEnabled_; }
  bool otaTransport()const{return otaEnabled_||otaCommit_;} // not stale byte counts from an earlier failed OTA
  uint32_t otaReceived() const { return otaReceived_; }
  uint32_t otaExpected() const { return otaExpected_; }
  UpdateManager& uart() { return uart_; }
 private:
  void begin() override;
  void add(const void* data, uint32_t length) override;
  void end() override;
  int len() override { return 32; }
  const void* hash() override { return otaHash_; }
  const unsigned char* oid() override;
  uint32_t length() override { return 32; }
  bool verify(UpdaterHashClass*, const void* signature, uint32_t length) override;
  bool otaSafe();
  void stopOta();
  EspUpdatePlatform platform_;
  UpdateManager uart_;
  void* context_;
  UpdateImageValidator otaImage_;
  uint8_t otaHash_[32] = {};
  uint32_t otaStarted_ = 0, otaActivity_ = 0, otaLength_ = 0;
  uint32_t otaReceived_ = 0, otaExpected_ = 0;
  bool otaEnabled_ = false, otaInHandle_ = false, otaFailed_ = false;
  bool otaCommit_ = false, otaAp_ = false, otaListening_ = false;
  bool otaTransferring_ = false;
  int otaErrorCode_ = -1;
  uint8_t otaUpdateError_ = 0;
};
#endif

}  // namespace mpsm
