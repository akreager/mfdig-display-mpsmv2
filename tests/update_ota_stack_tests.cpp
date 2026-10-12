#include "../lib/MPSMArduinoOTA/src/MPSMOtaTransfer.h"
#include "../lib/MPSMArduinoOTA/src/MPSMOtaAdmission.h"
#include "../app/update_manager.hpp"

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <algorithm>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
struct MockClock {
  uint32_t time = 0, pauses = 0;
  uint32_t now() { return time; }
  void pause(uint32_t ms) { time += ms; assert(++pauses < 1000000); }
};
struct MockClient {
  std::vector<uint8_t> bytes;
  size_t position = 0, maxRead = 1460, ackCount = 0;
  bool live = true, zeroRead = false, negativeRead = false, ackOk = true;
  int available() { return int(bytes.size() - position); }
  bool connected() { return live; }
  int read(uint8_t* out, size_t length) {
    if (negativeRead) return -1;
    if (zeroRead) return 0;
    length = std::min({length, maxRead, bytes.size() - position});
    memcpy(out, bytes.data() + position, length);
    position += length;
    return int(length);
  }
  size_t print(size_t length) { ++ackCount; return ackOk && length ? 1 : 0; }
};
std::string hex(const uint8_t* bytes, size_t length) {
  std::string out;
  for (size_t i = 0; i < length; ++i) {
    out += "0123456789abcdef"[bytes[i] >> 4];
    out += "0123456789abcdef"[bytes[i] & 15];
  }
  return out;
}
std::vector<uint8_t> signature(const std::vector<uint8_t>& image) {
  uint8_t digest[32], key[32]; unsigned int length;
  memset(key, 0x11, sizeof(key));
  EVP_Digest(image.data(), image.size(), digest, &length, EVP_sha256(), nullptr);
  std::string text = "UI1-OTA-IMAGE\nMPSMV2\n1\n" + std::to_string(image.size()) + "\n" + hex(digest, 32);
  std::vector<uint8_t> tag(32);
  HMAC(EVP_sha256(), key, sizeof(key), reinterpret_cast<const uint8_t*>(text.data()), text.size(), tag.data(), &length);
  return tag;
}
bool readbackValid(const std::vector<uint8_t>& staged,bool wifiOnly=false) {
  if (staged.size() < 36 || staged[staged.size() - 4] != 32 ||
      staged[staged.size() - 3] || staged[staged.size() - 2] || staged.back()) return false;
  std::vector<uint8_t> image(staged.begin(), staged.end() - 36);
  mpsm::UpdateImageValidator validator;
  validator.reset(image.size(), 2);
  for (size_t i = 0; i < image.size(); i += 128)
    if (!validator.add(image.data() + i, std::min(size_t(128), image.size() - i))) return false;
  auto expected = signature(image);
  if(wifiOnly){unsigned int n;EVP_Digest(image.data(),image.size(),expected.data(),&n,EVP_sha256(),nullptr);assert(n==32);}
  return validator.finish() && std::equal(expected.begin(), expected.end(), staged.end() - 36);
}
struct MockUpdate {
  size_t reservation, progress = 0, writes = 0, ends = 0, aborts = 0;
  bool running = true, committed = false, shortWrite = false, zeroWrite = false;
  bool resetWrite = false, flashError = false, finishMismatch = false;
  uint8_t error = 0;
  bool wifiOnly=false;
  std::vector<uint8_t> stored;
  explicit MockUpdate(size_t size) : reservation(size) {}
  bool isRunning() { return running; }
  bool hasError() { return error != 0; }
  size_t size() { return reservation; }
  bool isFinished() { return progress == reservation && !finishMismatch; }
  void reset(uint8_t reason) { error = reason; reservation = progress = 0; running = false; }
  size_t write(uint8_t* data, size_t length) {
    if (length > reservation - progress) { ++aborts; reset(4); return 0; }
    ++writes;
    if (flashError) { reset(3); return 0; }  // Core SDK SPI-write error clears size.
    if (resetWrite) { reset(0); return 0; } // isFinished() becomes true after reset!
    if (zeroWrite) return 0;
    size_t accepted = shortWrite ? length - 1 : length;
    stored.insert(stored.end(), data, data + accepted);
    progress += accepted;
    return accepted;
  }
  bool end(bool permissive) {
    ++ends;
    assert(!permissive);
    committed = !error && running && progress == reservation && readbackValid(stored,wifiOnly);
    reset(committed ? 0 : 12);
    return committed;
  }
};
}  // namespace

int main(int argc, char** argv) {
  assert(mpsm_ota::admission(true,0,true));assert(!mpsm_ota::admission(true,0,false));assert(!mpsm_ota::admission(true,32,false));assert(!mpsm_ota::admission(false,0,true));assert(mpsm_ota::admission(false,32,false));
  assert(mpsm_ota::peerAllowed(true,192,168,4,100));assert(!mpsm_ota::peerAllowed(true,192,168,1,100));assert(!mpsm_ota::peerAllowed(true,192,168,4,1));assert(!mpsm_ota::peerAllowed(true,192,168,4,255));
  assert(argc == 2);
  std::ifstream input(argv[1], std::ios::binary);
  std::vector<uint8_t> image((std::istreambuf_iterator<char>(input)), {});
  auto tag = signature(image);
  std::vector<uint8_t> signedImage = image;
  signedImage.insert(signedImage.end(), tag.begin(), tag.end());
  signedImage.insert(signedImage.end(), {32, 0, 0, 0});
  const uint32_t size = signedImage.size();
  int tests = 0;
  auto noop = [](uint32_t, uint32_t) {};
  using mpsm_ota::Result;
  {auto plain=signedImage;unsigned int n;EVP_Digest(image.data(),image.size(),plain.data()+image.size(),&n,EVP_sha256(),nullptr);assert(n==32);
    MockClient client;client.bytes=plain;MockUpdate update(size);update.wifiOnly=true;MockClock clock;assert(mpsm_ota::receive(client,update,clock,noop,size)==Result::Ok&&update.committed);
    plain[image.size()]^=1;client=MockClient{};client.bytes=plain;MockUpdate corrupted(size);corrupted.wifiOnly=true;MockClock next;assert(mpsm_ota::receive(client,corrupted,next,noop,size)==Result::EndError&&!corrupted.committed);
  }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::Ok);
    assert(update.committed && update.ends == 1 && client.position == size); ++tests; }
  { MockClient client; client.live = false; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::Incomplete);
    assert(!update.committed && update.ends == 0 && !update.running); ++tests; }
  { MockClient client; client.bytes.assign(signedImage.begin(), signedImage.begin() + 512); client.live = false;
    MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::Incomplete);
    assert(update.writes == 1 && !update.committed && !update.ends); ++tests; }
  { MockClient client; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size, 100, 1000) == Result::Timeout);
    assert(clock.time == 100 && !update.ends && !update.running); ++tests; }
  { MockClient client; client.bytes = signedImage; client.zeroRead = true; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size, 100, 1000) == Result::Timeout);
    assert(!update.writes && !update.ends && clock.time == 100); ++tests; }
  { MockClient client; client.bytes = signedImage; client.negativeRead = true; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::ReadError);
    assert(!update.ends && !update.running); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); update.zeroWrite = true; MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::UpdateError);
    assert(update.writes == 1 && !update.ends && !update.running); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); update.shortWrite = true; MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::UpdateError);
    assert(update.writes == 1 && !update.ends && !update.running); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); update.flashError = true; MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::UpdateError);
    assert(update.error == 3 && update.isFinished() && !update.ends && !update.committed); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); update.resetWrite = true; MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::UpdateError);
    assert(update.isFinished() && !update.ends && !update.committed); ++tests; }
  { MockClient client; client.bytes = signedImage; client.ackOk = false; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::AckError);
    assert(!update.ends && !update.running); ++tests; }
  { MockClient client; MockUpdate update(size); MockClock clock; int polls = 0;
    auto unsafe = [&](uint32_t, uint32_t) { ++polls; mpsm_ota::abortUpdate(update); };
    assert(mpsm_ota::receive(client, update, clock, unsafe, size, 1000, 1000) == Result::UpdateError);
    assert(polls == 1 && clock.time == 50 && !update.ends); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); MockClock clock;
    auto unsafeAtEof = [&](uint32_t total, uint32_t expected) { if (total == expected) mpsm_ota::abortUpdate(update); };
    assert(mpsm_ota::receive(client, update, clock, unsafeAtEof, size) == Result::UpdateError);
    assert(!update.ends && !update.committed); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size, 1000, 1) == Result::Timeout);
    assert(!update.ends && !update.committed); ++tests; }
  { MockClient client; MockUpdate update(size); MockClock clock; clock.time = UINT32_MAX - 10;
    assert(mpsm_ota::receive(client, update, clock, noop, size, 100, 1000) == Result::Timeout);
    assert(clock.time == 89 && !update.ends); ++tests; }
  { MockClient client; client.bytes = signedImage; MockUpdate update(size); update.finishMismatch = true; MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::Incomplete);
    assert(!update.ends && !update.committed); ++tests; }
  { MockClient client; client.bytes = signedImage; client.bytes[size - 36] ^= 1; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::EndError);
    assert(update.ends == 1 && !update.committed && update.error == 12); ++tests; }
  { MockClient client; client.bytes = signedImage; client.bytes[4150] ^= 1; MockUpdate update(size); MockClock clock;
    assert(mpsm_ota::receive(client, update, clock, noop, size) == Result::EndError);
    assert(update.ends == 1 && !update.committed); ++tests; }
  std::cout << tests << " Arduino-stack OTA transfer regression tests passed\n";
}
