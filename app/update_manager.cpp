#include "update_manager.hpp"

#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include "build_secrets.hpp"
#include <MPSMArduinoOTA.h>
#include <ESP8266WiFi.h>
#include <flash_hal.h>
extern "C" {
#include <user_interface.h>
}
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef AP_PASSWORD
  #define AP_PASSWORD OTA_PASSWORD
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#endif

namespace mpsm {
namespace {
uint32_t le32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 |
         uint32_t(p[3]) << 24;
}
bool decimal(const char* s, uint32_t& value) {
  if (!*s || (*s == '0' && s[1])) return false;
  value = 0;
  while (*s) {
    if (*s < '0' || *s > '9' || value > (UINT32_MAX - (*s - '0')) / 10)
      return false;
    value = value * 10 + (*s++ - '0');
  }
  return true;
}
int unhex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
bool hexDecode(const char* text, uint8_t* out, size_t size) {
  if (strlen(text) != size * 2) return false;
  for (size_t i = 0; i < size; ++i) {
    int a = unhex(text[2 * i]), b = unhex(text[2 * i + 1]);
    if (a < 0 || b < 0) return false;
    out[i] = (a << 4) | b;
  }
  return true;
}
void hexEncode(const uint8_t* bytes, size_t length, char* out) {
  const char* alphabet = "0123456789abcdef";
  for (size_t i = 0; i < length; ++i) {
    out[i * 2] = alphabet[bytes[i] >> 4];
    out[i * 2 + 1] = alphabet[bytes[i] & 15];
  }
  out[length * 2] = 0;
}
bool equal(const uint8_t* a, const uint8_t* b, size_t length) {
  uint8_t diff = 0;
  for (size_t i = 0; i < length; ++i) diff |= a[i] ^ b[i];
  return diff == 0;
}
int b64digit(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}
// Strict standard base64, including canonical pad bits; no whitespace.
bool base64(const char* text, uint8_t* out, size_t capacity, size_t& length) {
  size_t n = strlen(text);
  length = 0;
  if (!n || n % 4) return false;
  for (size_t i = 0; i < n; i += 4) {
    int a = b64digit(text[i]), b = b64digit(text[i + 1]);
    int c = b64digit(text[i + 2]), d = b64digit(text[i + 3]);
    if (a < 0 || b < 0 || length >= capacity) return false;
    out[length++] = (a << 2) | (b >> 4);
    if (text[i + 2] == '=')
      return i + 4 == n && text[i + 3] == '=' && !(b & 15);
    if (c < 0 || length >= capacity) return false;
    out[length++] = (b << 4) | (c >> 2);
    if (text[i + 3] == '=') return i + 4 == n && !(c & 3);
    if (d < 0 || length >= capacity) return false;
    out[length++] = (c << 6) | d;
  }
  return true;
}
bool split(char* text, char** fields, size_t count) {
  fields[0] = text;
  for (size_t i = 1; i < count; ++i) {
    char* comma = strchr(fields[i - 1], ',');
    if (!comma) return false;
    *comma = 0;
    fields[i] = comma + 1;
  }
  return strchr(fields[count - 1], ',') == nullptr;
}
bool layout(UpdatePlatform& p, uint32_t length) {
  if (p.flashSize() != 0x400000 || p.updateBoundary() != kUpdateLimit ||
      !length || length >= kUpdateLimit) return false;
  uint32_t rounded = (length + 4095) & ~uint32_t(4095);
  uint32_t current = (p.sketchSize() + 4095) & ~uint32_t(4095);
  return current > 0 && current < kUpdateLimit && rounded < kUpdateLimit &&
         kUpdateLimit - rounded >= current;
}
}  // namespace

static bool maintenancePasswordValid(const char* password,size_t minimum) {
  if(!password)return false;
  size_t size = strlen(password);
  if (size < minimum || size > 63) return false;
  bool seen[94] = {};
  size_t distinct = 0;
  for (const char* p = password; *p; ++p) {
    if (*p < 0x21 || *p > 0x7e) return false;
    size_t index = size_t(*p - 0x21);
    if (!seen[index]) { seen[index] = true; ++distinct; }
  }
  return distinct >= 8;
}
bool updateApCredentialsValid(const char* code){return maintenancePasswordValid(code,12);}
bool updateCredentialsValid(const char* keyHex, const char* password) {
  if (!keyHex || !password) return false;
  uint8_t key[32];
  if (!hexDecode(keyHex, key, sizeof(key))) return false;
  uint8_t nonzero = 0;
  for (uint8_t byte : key) nonzero |= byte;
  memset(key, 0, sizeof(key));
  return nonzero&&maintenancePasswordValid(password,24);
}

void UpdateImageValidator::reset(uint32_t length, uint8_t mode) {
  *this = UpdateImageValidator();
  length_ = length;
  mode_ = mode;
  valid_ = length >= 0x1040 && length < kUpdateLimit && !(length & 15) && mode <= 3;
}
bool UpdateImageValidator::header() {
  uint8_t frequency = buffer_[3] & 15;
  if (buffer_[0] != 0xe9 || buffer_[1] != (app_ ? 5 : 2) ||
      buffer_[2] != mode_ || (buffer_[3] >> 4) != 4 ||
      (frequency != 0 && frequency != 1 && frequency != 2 && frequency != 15))
    return false;
  entry_ = le32(buffer_ + 4);
  if (entry_ < 0x40100000 || entry_ >= 0x40110000 || (entry_ & 3)) return false;
  count_ = buffer_[1];
  index_ = used_ = 0;
  entryValid_ = false;
  checksum_ = 0xef;
  phase_ = Phase::Segment;
  return true;
}
bool UpdateImageValidator::segment() {
  uint32_t address = le32(buffer_), size = le32(buffer_ + 4);
  uint32_t limit = app_ ? length_ : 4096;
  // elf2bin emits actual ELF section lengths (e.g. 263-byte .text), not
  // word-padded segment lengths. Transport writes, not section sizes, align.
  if ((address & 3) || size > limit - position_ ||
      address > UINT32_MAX - size) return false;
  bool iram = address >= 0x40100000 && address + size <= 0x40110000;
  bool dram = address >= 0x3ffe8000 && address + size <= 0x40000000;
  bool irom = app_ && address >= 0x40201010 && address + size <= 0x40300000;
  if (!iram && !dram && !irom) return false;
  if (app_ && index_ == 0 && (address != 0x40201010 || size < 8)) return false;
  for (uint8_t i = 0; i < index_; ++i)
    if (size && lengths_[i] && address < addresses_[i] + lengths_[i] &&
        addresses_[i] < address + size) return false;
  addresses_[index_] = address;
  lengths_[index_] = size;
  if (iram && entry_ >= address && entry_ < address + size) entryValid_ = true;
  remaining_ = size;
  used_ = 0;
  phase_ = size ? Phase::Data : (++index_ < count_ ? Phase::Segment : Phase::Padding);
  if (!app_ && index_ == 0) initialValid_ = true;
  return true;
}
bool UpdateImageValidator::add(const uint8_t* bytes, size_t length) {
  if (!valid_ || length > length_ - position_) return valid_ = false;
  while (length--) {
    uint8_t byte = *bytes++;
    if (position_ == 4096) {
      if (phase_ != Phase::Gap || !entryValid_) return valid_ = false;
      app_ = true;
      phase_ = Phase::Header;
      used_ = 0;
    }
    if (position_ >= 4112 && position_ < 4116)
      declaredLength_ |= uint32_t(byte) << (8 * (position_ - 4112));
    if (position_ >= 4116 && position_ < 4120)
      declaredCrc_ |= uint32_t(byte) << (8 * (position_ - 4116));
    uint8_t crcByte = position_ >= 4112 && position_ < 4120 ? 0 : byte;
    for (uint8_t mask = 0x80; mask; mask >>= 1) {
      bool bit = ((crc_ >> 31) != 0) != ((crcByte & mask) != 0);
      crc_ <<= 1;
      if (bit) crc_ ^= 0x04c11db7;
    }
    ++position_;
    switch (phase_) {
      case Phase::Header:
        buffer_[used_++] = byte;
        if (used_ == 8 && !header()) return valid_ = false;
        break;
      case Phase::Segment:
        buffer_[used_++] = byte;
        if (used_ == 8 && !segment()) return valid_ = false;
        break;
      case Phase::Data:
        checksum_ ^= byte;
        if (!--remaining_)
          phase_ = ++index_ < count_ ? Phase::Segment : Phase::Padding;
        break;
      case Phase::Padding:
        // Checksum occupies the last byte of the next 16-byte boundary.
        if ((position_ & 15) == 0) {
          if ((!app_ && byte != checksum_) || !entryValid_) return valid_ = false;
          phase_ = app_ ? Phase::Done : Phase::Gap;
        } else if (byte != 0) return valid_ = false;
        break;
      case Phase::Gap: break;  // elf2bin uses AA; CRC authenticates every gap byte.
      case Phase::Done: return valid_ = false;
    }
  }
  return true;
}
bool UpdateImageValidator::finish() const {
  // App XOR is patched by elf2bin's post-link CRC fields; use its full CRC,
  // not the stock XOR/SHA-pinned validator. The SHA/HMAC additionally authenticates.
  return valid_ && phase_ == Phase::Done && position_ == length_ &&
         declaredLength_ == length_ && declaredCrc_ == crc_ && entryValid_;
}

UpdateManager::UpdateManager(UpdatePlatform& p, Reply r, void* context)
    : platform_(p), reply_(r), context_(context) {}
void UpdateManager::reply(uint16_t seq, const char* verb, const char* payload) {
  if (reply_) reply_(context_, seq, verb, payload);
}
void UpdateManager::ack(uint16_t seq, const char* request) {
  char payload[64];
  snprintf(payload, sizeof(payload), "%s,%lu", request, (unsigned long)offset_);
  reply(seq, "UPDATE_ACK", payload);
}
void UpdateManager::cancel() {
  if (state_ == State::CommitPending) return;  // RTC copy already committed.
  platform_.abort();
  state_ = State::Idle;
  hello_ = false;
  memset(nonce_, 0, sizeof(nonce_));
  memset(expectedHash_, 0, sizeof(expectedHash_));
  size_ = offset_ = 0;
  lastLength_ = 0;
}
bool UpdateManager::fail(uint16_t seq, const char* code) {
  error_ = code;
  cancel();
  reply(seq, "UPDATE_ERROR", code);
  return true;
}
bool UpdateManager::beginUart(uint32_t now) {
  if (exclusive() || !platform_.configured() || !platform_.safe(now) ||
      platform_.flashSize() != 0x400000 || platform_.updateBoundary() != kUpdateLimit)
    return false;
  uint8_t nonce[16];
  if (!platform_.random(nonce, sizeof(nonce))) return false;
  hexEncode(nonce, sizeof(nonce), nonce_);
  state_ = State::UartReady;
  started_ = activity_ = now;
  hello_ = false;
  error_ = "";
  lastLength_ = 0;
  return true;
}
bool UpdateManager::tag(const char* encoded, const char* domain, bool manifest) {
  uint8_t supplied[32], expected[32];
  size_t length;
  if (!base64(encoded, supplied, sizeof(supplied), length) || length != 32) return false;
  char text[192];
  if (manifest)
    snprintf(text, sizeof(text), "%s\n%s\nMPSMV2\n1\n%lu\n%s", domain, nonce_,
             (unsigned long)size_, digestHex_);
  else snprintf(text, sizeof(text), "%s\n%s", domain, nonce_);
  platform_.hmac(text, expected);
  return equal(supplied, expected, 32);
}
void UpdateManager::tick(uint32_t now) {
  if (state_ == State::Idle || state_ == State::CommitPending) return;
  if (!platform_.safe(now)) fail(0, "UNSAFE");
  else if (updateTransferExpired(state_ == State::Receiving,now,started_,activity_)) fail(0, "TIMEOUT");
}
bool UpdateManager::feed(const char* verb, const char* payload, uint16_t seq,
                         uint32_t now) {
  if (!verb || strncmp(verb, "UPDATE_", 7)) return false;
  if (!payload || strlen(payload) > 140 || !seq) return fail(seq, "FRAME");
  for (const char* p = payload; *p; ++p)
    if (*p < 0x20 || *p > 0x7e || *p == '|') return fail(seq, "FRAME");
  tick(now);
  if (state_ == State::Idle) return fail(seq, "LOCAL_REQUIRED");
  if (state_ == State::CommitPending) {
    if (!strcmp(verb, "UPDATE_END") && seq == endSeq_ && !strcmp(payload, endPayload_))
      ack(seq, verb);
    else reply(seq, "UPDATE_ERROR", "COMMITTED");
    return true;
  }
  if (!strcmp(verb, "UPDATE_HELLO")) {
    if (state_ != State::UartReady || strcmp(payload, "1")) return fail(seq, "STATE");
    char response[80];
    snprintf(response, sizeof(response), "1,MPSMV2,1,%s,48", nonce_);
    hello_ = true;
    activity_ = now;
    reply(seq, "UPDATE_HELLO", response);
    return true;
  }
  if (!strcmp(verb, "UPDATE_ABORT")) {
    if (!tag(payload, "UI1-UPDATE-ABORT", false)) return fail(seq, "AUTH");
    cancel();
    ack(seq, verb);
    return true;
  }
  if (!strcmp(verb, "UPDATE_BEGIN")) {
    if (state_ == State::Receiving && seq == beginSeq_ && !strcmp(payload, beginPayload_)) {
      activity_ = now;
      ack(seq, verb);
      return true;
    }
    if (state_ != State::UartReady || !hello_) return fail(seq, "STATE");
    char buffer[141];
    strcpy(buffer, payload);
    char* fields[5];
    if (!split(buffer, fields, 5) || strcmp(fields[0], "MPSMV2") ||
        strcmp(fields[1], "1")) return fail(seq, "BOARD_LAYOUT");
    if (!decimal(fields[2], size_) || size_ < 0x1040 || (size_ & 15) ||
        !layout(platform_, size_)) return fail(seq, "SIZE_LAYOUT");
    if (!hexDecode(fields[3], expectedHash_, 32)) return fail(seq, "HASH");
    strcpy(digestHex_, fields[3]);
    if (!tag(fields[4], "UI1-UPDATE-BEGIN", true)) return fail(seq, "AUTH");
    // No erase/begin until the initial image header arrives and validates.
    image_.reset(size_, platform_.flashMode());
    platform_.hashBegin();
    offset_ = 0;
    beginSeq_ = seq;
    strcpy(beginPayload_, payload);
    state_ = State::Receiving;
    started_ = activity_ = now;
    ack(seq, verb);
    return true;
  }
  if (!strcmp(verb, "UPDATE_DATA")) {
    if (state_ != State::Receiving) return fail(seq, "STATE");
    char buffer[141];
    strcpy(buffer, payload);
    char* fields[2];
    uint32_t offset;
    alignas(4) uint8_t bytes[kUpdateChunk];
    size_t length;
    if (!split(buffer, fields, 2) || !decimal(fields[0], offset) ||
        !base64(fields[1], bytes, sizeof(bytes), length) || !length || (length & 3))
      return fail(seq, "CHUNK");
    if (lastLength_ && offset == lastOffset_) {
      if (seq != lastSeq_ || length != lastLength_ || !equal(bytes, lastBytes_, length))
        return fail(seq, "RETRY_CONFLICT");
      activity_ = now;
      ack(seq, verb);
      return true;
    }
    if (offset != offset_ || length > size_ - offset_ ||
        (lastLength_ && seq == lastSeq_) || seq == beginSeq_)
      return fail(seq, "OFFSET_SEQUENCE");
    if (!image_.add(bytes, length)) return fail(seq, "IMAGE");
    if (!offset_) {
      if (!image_.initialHeaderValid() || !platform_.safe(now) ||
          !layout(platform_, size_)) return fail(seq, "HEADER_LAYOUT");
      if (!platform_.begin(size_)) return fail(seq, "BEGIN_FAILED");
    }
    if (!platform_.write(bytes, length)) return fail(seq, "WRITE_FAILED");
    platform_.hashAdd(bytes, length);
    lastOffset_ = offset;
    lastLength_ = length;
    lastSeq_ = seq;
    memcpy(lastBytes_, bytes, length);
    offset_ += length;
    activity_ = now;
    ack(seq, verb);
    return true;
  }
  if (!strcmp(verb, "UPDATE_END")) {
    if (state_ != State::Receiving || offset_ != size_ || !image_.finish())
      return fail(seq, "INCOMPLETE_IMAGE");
    if (seq == lastSeq_ || seq == beginSeq_) return fail(seq, "OFFSET_SEQUENCE");
    if (!tag(payload, "UI1-UPDATE-END", true)) return fail(seq, "AUTH");
    uint8_t digest[32];
    platform_.hashEnd(digest);
    if (!equal(digest, expectedHash_, 32)) return fail(seq, "SHA256");
    if (!platform_.safe(now)) return fail(seq, "UNSAFE");
    if (!platform_.endExact()) return fail(seq, "END_FAILED");
    state_ = State::CommitPending;
    endSeq_ = seq;
    strcpy(endPayload_, payload);
    ack(seq, verb);  // Parent drains UART and explicitly schedules reboot.
    return true;
  }
  return fail(seq, "VERB");
}

#ifdef ARDUINO
EspUpdatePlatform::EspUpdatePlatform(SafetyPoll poll, void* context)
    : poll_(poll), context_(context) {
  configured_ = updateCredentialsValid(UPDATE_KEY_HEX, OTA_PASSWORD) &&
                hexDecode(UPDATE_KEY_HEX, key_, sizeof(key_));
}
bool EspUpdatePlatform::safe(uint32_t now) { return poll_ && poll_(context_, now); }
bool EspUpdatePlatform::configured() { return configured_; }
bool EspUpdatePlatform::random(uint8_t* out, size_t size) {
  return os_get_random(out, size) == 0;
}
void EspUpdatePlatform::hmac(const char* text, uint8_t out[32]) {
  br_hmac_key_context key;
  br_hmac_context context;
  br_hmac_key_init(&key, &br_sha256_vtable, key_, sizeof(key_));
  br_hmac_init(&context, &key, 32);
  br_hmac_update(&context, text, strlen(text));
  br_hmac_out(&context, out);
}
void EspUpdatePlatform::hashBegin() { br_sha256_init(&hash_); }
void EspUpdatePlatform::hashAdd(const uint8_t* bytes, size_t length) {
  br_sha256_update(&hash_, bytes, length);
}
void EspUpdatePlatform::hashEnd(uint8_t out[32]) { br_sha256_out(&hash_, out); }
uint32_t EspUpdatePlatform::flashSize() { return ESP.getFlashChipRealSize(); }
uint32_t EspUpdatePlatform::updateBoundary() { return FS_start - 0x40200000; }
uint32_t EspUpdatePlatform::sketchSize() { return ESP.getSketchSize(); }
uint8_t EspUpdatePlatform::flashMode() { return uint8_t(ESP.getFlashChipMode()); }
bool EspUpdatePlatform::begin(uint32_t length) {
  Update.installSignature(nullptr, nullptr);
  return layout(*this, length) && !Update.isRunning() && Update.begin(length, U_FLASH);
}
bool EspUpdatePlatform::write(const uint8_t* bytes, size_t length) {
  return Update.write(const_cast<uint8_t*>(bytes), length) == length && !Update.hasError();
}
bool EspUpdatePlatform::endExact() {
  hashEnd(expectedReadback_);
  readbackImage_.reset(Update.size(), flashMode());
  readbackValid_ = true;
  Update.installSignature(this, this);
  bool result = Update.end(false);
  Update.installSignature(nullptr, nullptr);
  return result;
}
void EspUpdatePlatform::begin() { hashBegin(); }
void EspUpdatePlatform::add(const void* data, uint32_t length) {
  if (!safe(millis()) || !readbackImage_.add(static_cast<const uint8_t*>(data), length))
    readbackValid_ = false;
  hashAdd(static_cast<const uint8_t*>(data), length);
}
void EspUpdatePlatform::end() { hashEnd(readbackHash_); }
const unsigned char* EspUpdatePlatform::oid() {
  static const unsigned char sha256Oid[] = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01};
  return sha256Oid;
}
bool EspUpdatePlatform::verify(UpdaterHashClass*, const void*, uint32_t length) {
  return !length && readbackValid_ && safe(millis()) && readbackImage_.finish() &&
         equal(expectedReadback_, readbackHash_, 32);
}
void EspUpdatePlatform::abort() {
  if (Update.isRunning()) {
    // 3.1.2 has no public abort(). end(false) CAN COMMIT at EOF. Force its
    // documented overflow error/reset path; bounds check precedes buffer access.
    uint8_t byte = 0;
    Update.write(&byte, Update.size() + 1);
  }
}

EspUpdateService::EspUpdateService(EspUpdatePlatform::SafetyPoll poll,
                                 UpdateManager::Reply reply, void* context)
    : platform_(poll, context), uart_(platform_, reply, context), context_(context) {}
bool EspUpdateService::beginUart(uint32_t now) {
  if(otaEnabled_ || otaCommit_ || !uart_.beginUart(now))return false;
  otaReceived_ = otaExpected_ = 0;otaErrorCode_ = -1;otaUpdateError_ = 0;
  return true;
}
bool EspUpdateService::exclusive() const { return otaEnabled_ || otaCommit_ || uart_.exclusive(); }
bool EspUpdateService::commitPending() const {
  return otaCommit_ || uart_.status() == UpdateManager::State::CommitPending;
}
bool EspUpdateService::feed(const char* verb, const char* payload, uint16_t seq,
                          uint32_t now) {
  // A local maintenance entry authorizes waiting, not one particular cable.
  // HELLO may select UART while OTA is only listening. Never permit remote
  // entry from ordinary production operation or switch an active flash owner.
  if(otaEnabled_ && !otaTransferring_ && !otaCommit_ &&
     verb && !strcmp(verb,"UPDATE_HELLO")) {
    stopOta();
    if(!beginUart(now))return uart_.feed(verb,payload,seq,now);
  }
#ifdef MPSM_MAINTENANCE_IMAGE
  // Dedicated, already operator-armed bootstrap only: the first local UART
  // HELLO selects UART instead of the waiting OTA transport. No simultaneous
  // flash owners, no remote production maintenance-entry bypass. BEGIN/END
  // still require a fresh nonce and the unchanged per-build HMAC key.
  if (!otaCommit_ && !otaTransferring_ && uart_.status() == UpdateManager::State::Idle &&
      verb && !strcmp(verb, "UPDATE_HELLO")) {
    if (otaEnabled_) stopOta();
    // Also available after a failed OTA, within the same bounded dedicated
    // authorization. This does not re-arm OTA or extend the monitor's deadline.
    if (!uart_.beginUart(now)) return uart_.feed(verb, payload, seq, now);
  }
#endif
  if (otaEnabled_ || otaCommit_) return false;
  return uart_.feed(verb, payload, seq, now);
}
bool EspUpdateService::otaSafe() {
  uint32_t now = millis();
  return otaEnabled_ && !otaFailed_ && platform_.safe(now) &&
         !updateTransferExpired(otaTransferring_,now,otaStarted_,otaActivity_);
}
bool EspUpdateService::beginOta(uint32_t now, OtaInfo info) {
  if (exclusive() || !platform_.safe(now) ||
      platform_.flashSize() != 0x400000 || platform_.updateBoundary() != kUpdateLimit)
    return false;
  otaStarted_ = otaActivity_ = now;
  otaFailed_ = otaCommit_ = false;
  otaErrorCode_ = -1;
  otaUpdateError_ = 0;
  otaTransferring_ = false;
  otaReceived_ = otaExpected_ = 0;
  otaEnabled_ = true;
  WiFi.persistent(false);  // Never write credentials into the SDK tail.
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  otaAp_ = true; // Recovery is local AP-only, never a no-auth listener on the LAN.
  if(otaAp_&&!updateApCredentialsValid(AP_PASSWORD)){stopOta();return false;}
  if (otaAp_) {
    WiFi.mode(WIFI_AP);
    const IPAddress address(192, 168, 4, 1), mask(255, 255, 255, 0);
    if (!WiFi.softAPConfig(address, address, mask) ||
        !WiFi.softAP(kUpdateApSsid, AP_PASSWORD)) { stopOta(); return false; }
    // Stable private per-build credentials permit recovery with a blank LCD.
    // The callback is optional and local-display-only, never UART/log output.
    if (info) info(context_, kUpdateApSsid, AP_PASSWORD, kUpdateApAddress);
  }
  Update.installSignature(this, this);
  ArduinoOTA.setHostname("mpsmv2-maintenance");
  ArduinoOTA.setLocalApOnly(true);
  ArduinoOTA.setRebootOnSuccess(false);
  ArduinoOTA.onStart([this]() {
    otaTransferring_ = true;
    otaStarted_ = otaActivity_ = millis();
    uint32_t signedLength = Update.size();
    otaExpected_ = signedLength;
    if (!otaSafe() || ArduinoOTA.getCommand() != U_FLASH || signedLength < 0x1040 + 36 ||
        !layout(platform_, signedLength) || ((signedLength - 36) & 15)) {
      otaFailed_ = true;
      platform_.abort();
      return;
    }
    otaLength_ = signedLength - 36;
    otaImage_.reset(otaLength_, platform_.flashMode());
  });
  ArduinoOTA.onProgress([this](unsigned int received, unsigned int total) {
    otaReceived_ = received; otaExpected_ = total;
    if (!otaSafe()) { otaFailed_ = true; platform_.abort(); }
    else otaActivity_ = millis();
  });
  ArduinoOTA.onEnd([this]() {
    // Verification already checked the fresh gate before RTC commit.
    otaCommit_ = !otaFailed_;
  });
  ArduinoOTA.onError([this](ota_error_t error) {
    otaErrorCode_ = int(error);
    otaUpdateError_ = Update.getError();  // Retain actual core flash/sign error.
    otaFailed_ = true;
    platform_.abort();
  });
  ArduinoOTA.begin(false);  // No discovery advertisement or web interface.
  otaListening_ = true;
  if (!ArduinoOTA.initialized()) {
    otaErrorCode_ = int(OTA_BEGIN_ERROR);
    stopOta();
    return false;
  }
  return true;
}
void EspUpdateService::stopOta() {
  if (!otaEnabled_) return;
  platform_.abort();
  if (otaListening_) ArduinoOTA.end();
  otaListening_ = false;
  if (otaAp_) WiFi.softAPdisconnect(true);
  else WiFi.disconnect(false);
  WiFi.mode(WIFI_OFF);
  Update.installSignature(nullptr, nullptr);
  otaEnabled_ = false;
  otaTransferring_ = false;
}
void EspUpdateService::cancel() {
  if (commitPending()) return;
  uart_.cancel();
  if (otaInHandle_) { otaFailed_ = true; platform_.abort(); }
  else stopOta();
}
void EspUpdateService::tick(uint32_t now) {
  uart_.tick(now);
  if (!otaEnabled_) return;
  if (otaCommit_ || !otaSafe()) { stopOta(); return; }
  otaInHandle_ = true;
  ArduinoOTA.handle();
  otaInHandle_ = false;
  if (otaFailed_ || otaCommit_) stopOta();
}
void EspUpdateService::begin() {
  platform_.hashBegin();
  otaImage_.reset(otaLength_, platform_.flashMode());
}
void EspUpdateService::add(const void* data, uint32_t length) {
  if (!otaSafe() || !otaImage_.add(static_cast<const uint8_t*>(data), length))
    otaFailed_ = true;
  platform_.hashAdd(static_cast<const uint8_t*>(data), length);
}
void EspUpdateService::end() { platform_.hashEnd(otaHash_); }
const unsigned char* EspUpdateService::oid() {
  static const unsigned char sha256Oid[] = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01};
  return sha256Oid;
}
bool EspUpdateService::verify(UpdaterHashClass*, const void* signature, uint32_t length) {
  if (!signature || length != 32 || !otaSafe() || !otaImage_.finish()) return false;
  // Integrity trailer, NOT secret-key authentication. Update's readback path
  // feeds this hash; exact modern image/CRC/layout checks run before RTC commit.
  return otaAp_&&equal(otaHash_, static_cast<const uint8_t*>(signature), 32);
}
#endif
}  // namespace mpsm
