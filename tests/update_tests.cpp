#include "../app/update_manager.hpp"

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
std::string hex(const uint8_t* bytes, size_t length) {
  std::string out;
  for (size_t i = 0; i < length; ++i) {
    out += "0123456789abcdef"[bytes[i] >> 4];
    out += "0123456789abcdef"[bytes[i] & 15];
  }
  return out;
}
std::string b64(const uint8_t* bytes, size_t length) {
  std::string out(4 * ((length + 2) / 3) + 1, '\0');
  out.resize(EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&out[0]), bytes, length));
  return out;
}
std::string sha(const std::vector<uint8_t>& bytes) {
  uint8_t out[32];
  unsigned int length;
  EVP_Digest(bytes.data(), bytes.size(), out, &length, EVP_sha256(), nullptr);
  return hex(out, 32);
}
struct Fake : mpsm::UpdatePlatform {
  bool isSafe = true, isConfigured = true, rng = true, beginOk = true, writeOk = true, endOk = true;
  bool running = false;
  uint32_t flash = 0x400000, boundary = 0x100000, sketch = 0x20000;
  int begins = 0, writes = 0, ends = 0, aborts = 0;
  std::vector<uint8_t> stored;
  EVP_MD_CTX* hash = EVP_MD_CTX_new();
  ~Fake() override { EVP_MD_CTX_free(hash); }
  bool safe(uint32_t) override { return isSafe; }
  bool configured() override { return isConfigured; }
  bool random(uint8_t* out, size_t length) override { memset(out, 0x22, length); return rng; }
  void hmac(const char* text, uint8_t out[32]) override {
    uint8_t key[32];
    memset(key, 0x11, sizeof(key));
    unsigned int length;
    HMAC(EVP_sha256(), key, sizeof(key), reinterpret_cast<const uint8_t*>(text), strlen(text), out, &length);
  }
  void hashBegin() override { EVP_DigestInit_ex(hash, EVP_sha256(), nullptr); }
  void hashAdd(const uint8_t* bytes, size_t length) override { EVP_DigestUpdate(hash, bytes, length); }
  void hashEnd(uint8_t out[32]) override { unsigned int n; EVP_DigestFinal_ex(hash, out, &n); }
  uint32_t flashSize() override { return flash; }
  uint32_t updateBoundary() override { return boundary; }
  uint32_t sketchSize() override { return sketch; }
  uint8_t flashMode() override { return 2; }
  bool begin(uint32_t) override { ++begins; running = beginOk; stored.clear(); return beginOk; }
  bool write(const uint8_t* bytes, size_t n) override {
    ++writes;
    if (!writeOk || !running) return false;
    stored.insert(stored.end(), bytes, bytes + n);
    return true;
  }
  bool endExact() override { ++ends; running = false; return endOk; }
  void abort() override { ++aborts; running = false; }
};
struct Harness {
  Fake p;
  std::string response, responseVerb;
  uint16_t responseSeq = 0, seq = 10;
  uint32_t now = 100;
  mpsm::UpdateManager manager;
  explicit Harness() : manager(p, [](void* ptr, uint16_t seq, const char* verb, const char* payload) {
    auto& self = *static_cast<Harness*>(ptr);
    self.response = payload;
    self.responseVerb = verb;
    self.responseSeq = seq;
  }, this) {}
  bool send(const char* verb, const std::string& payload) {
    return manager.feed(verb, payload.c_str(), ++seq, now++);
  }
  std::string tag(const std::string& text) {
    uint8_t out[32]; p.hmac(text.c_str(), out); return b64(out, 32);
  }
  std::string manifest(const char* domain, size_t size, const std::string& digest) {
    return std::string(domain) + "\n" + std::string(32, '2') + "\nMPSMV2\n1\n" +
           std::to_string(size) + "\n" + digest;
  }
  std::string beginText(const std::vector<uint8_t>& image, const std::string& digest = "") {
    std::string hash = digest.empty() ? sha(image) : digest;
    return "MPSMV2,1," + std::to_string(image.size()) + "," + hash + "," +
           tag(manifest("UI1-UPDATE-BEGIN", image.size(), hash));
  }
  void ready() {
    assert(manager.beginUart(now));
    send("UPDATE_HELLO", "1");
    assert(responseVerb == "UPDATE_HELLO");
    assert(response == "1,MPSMV2,1," + std::string(32, '2') + ",48");
  }
  void start(const std::vector<uint8_t>& image, const std::string& digest = "") {
    ready(); send("UPDATE_BEGIN", beginText(image, digest));
    assert(responseVerb == "UPDATE_ACK");
    assert(p.begins == 0);
  }
  std::string chunk(const std::vector<uint8_t>& image, size_t offset, size_t size = 48) {
    size = std::min(size, image.size() - offset);
    return std::to_string(offset) + "," + b64(image.data() + offset, size);
  }
  void transfer(const std::vector<uint8_t>& image) {
    for (size_t i = 0; i < image.size(); i += 48) {
      send("UPDATE_DATA", chunk(image, i));
      assert(responseVerb == "UPDATE_ACK");
      assert(responseSeq == seq);
      assert(response == "UPDATE_DATA," + std::to_string(std::min(i + 48, image.size())));
    }
  }
  std::string finishText(const std::vector<uint8_t>& image, const std::string& digest = "") {
    return tag(manifest("UI1-UPDATE-END", image.size(), digest.empty() ? sha(image) : digest));
  }
  void error(const char* expected) {
    assert(responseVerb == "UPDATE_ERROR");
    assert(response == expected);
    assert(manager.status() == mpsm::UpdateManager::State::Idle);
    assert(!p.running);
  }
};
}  // namespace

int main(int argc, char** argv) {
  assert(mpsm::updateApCredentialsValid("ABCD2345EFGH"));
  assert(!mpsm::updateApCredentialsValid(nullptr));
  for(const char* code:{"","ABCD2345EFG","AAAAAAAAAAAA","ABCD2345 EFGH"})assert(!mpsm::updateApCredentialsValid(code));
  assert(argc == 2);
  std::ifstream input(argv[1], std::ios::binary);
  std::vector<uint8_t> image((std::istreambuf_iterator<char>(input)), {});
  assert(image.size() > 4096);
  int tests = 0;
  { const char* key = "1111111111111111111111111111111111111111111111111111111111111111";
    const char* password = "0123456789abcdef01234567";
    assert(mpsm::updateCredentialsValid(key, password));
    assert(!mpsm::updateCredentialsValid(nullptr, password));
    assert(!mpsm::updateCredentialsValid(key, nullptr));
    assert(!mpsm::updateCredentialsValid("0000000000000000000000000000000000000000000000000000000000000000", password));
    assert(!mpsm::updateCredentialsValid("invalid", password));
    assert(!mpsm::updateCredentialsValid(key, ""));
    assert(!mpsm::updateCredentialsValid(key, "0123456789abcdef"));
    assert(!mpsm::updateCredentialsValid(key, "aaaaaaaaaaaaaaaaaaaaaaaa"));
    assert(!mpsm::updateCredentialsValid(key, "passwordpasswordpassword"));
    assert(!mpsm::updateCredentialsValid(key, "0123456789abcdef0123456\n"));
    assert(!mpsm::updateCredentialsValid(key, std::string(64, 'a').c_str()));
    assert(!strcmp(mpsm::kUpdateApSsid, "MPSMV2-maintenance"));
    assert(!strcmp(mpsm::kUpdateApAddress, "192.168.4.1"));
    ++tests; }
  { mpsm::UpdateImageValidator validator;
    validator.reset(image.size(), 2);
    for (uint8_t byte : image) assert(validator.add(&byte, 1));
    assert(validator.finish()); ++tests; }
  { auto bad = image; bad[0] = 0;
    mpsm::UpdateImageValidator validator; validator.reset(bad.size(), 2);
    assert(!validator.add(bad.data(), bad.size())); ++tests; }
  { auto bad = image; bad[4112] ^= 1;
    mpsm::UpdateImageValidator validator; validator.reset(bad.size(), 2);
    assert(validator.add(bad.data(), bad.size())); assert(!validator.finish()); ++tests; }
  { Harness h; h.send("UPDATE_HELLO", "1"); h.error("LOCAL_REQUIRED"); ++tests; }
  { Harness h; h.p.isSafe = false; assert(!h.manager.beginUart(h.now)); ++tests; }
  { Harness h; h.p.isConfigured = false; assert(!h.manager.beginUart(h.now)); ++tests; }
  { Harness h; h.p.rng = false; assert(!h.manager.beginUart(h.now)); ++tests; }
  { Harness h; h.p.boundary = 0x300000; assert(!h.manager.beginUart(h.now)); ++tests; }
  { Harness h; h.p.flash = 0x100000; assert(!h.manager.beginUart(h.now)); ++tests; }
  { Harness h; h.ready(); auto text = h.beginText(image); text.replace(0, 6, "OTHER!");
    h.send("UPDATE_BEGIN", text); h.error("BOARD_LAYOUT"); assert(!h.p.begins); ++tests; }
  { Harness h; h.ready(); auto text = h.beginText(image);
    text[text.size() - 2] = text[text.size() - 2] == 'A' ? 'E' : 'A';
    h.send("UPDATE_BEGIN", text); h.error("AUTH"); assert(!h.p.begins); ++tests; }
  { Harness h; h.ready(); h.send("UPDATE_BEGIN", "MPSMV2,1,0," + std::string(64, '0') + ",invalid");
    h.error("SIZE_LAYOUT"); ++tests; }
  { Harness h; h.ready(); h.p.sketch = 0xff000;
    h.send("UPDATE_BEGIN", h.beginText(image)); h.error("SIZE_LAYOUT"); ++tests; }
  { Harness h; h.ready(); h.send("UPDATE_BEGIN", "MPSMV2,1,4194304," + std::string(64, '0') + ",invalid");
    h.error("SIZE_LAYOUT"); ++tests; }
  { Harness h; h.ready(); h.send("UPDATE_BEGIN", h.beginText(image)); auto seq = h.seq;
    h.manager.feed("UPDATE_BEGIN", h.beginText(image).c_str(), seq, h.now++);
    assert(h.responseVerb == "UPDATE_ACK" && !h.p.begins); ++tests; }
  { Harness h; auto bad = image; bad[0] = 0; h.start(bad);
    h.send("UPDATE_DATA", h.chunk(bad, 0)); h.error("IMAGE"); assert(!h.p.begins); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 0));
    auto seq = h.seq; auto writes = h.p.writes;
    h.manager.feed("UPDATE_DATA", h.chunk(image, 0).c_str(), seq, h.now++);
    assert(h.responseVerb == "UPDATE_ACK" && h.p.writes == writes && h.manager.received() == 48);
    ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 0));
    auto seq = h.seq; auto bad = image; bad[20] ^= 1;
    h.manager.feed("UPDATE_DATA", h.chunk(bad, 0).c_str(), seq, h.now++);
    h.error("RETRY_CONFLICT"); assert(h.p.writes == 1); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 48));
    h.error("OFFSET_SEQUENCE"); assert(!h.p.begins); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 0, 3)); h.error("CHUNK"); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 0, 52)); h.error("CHUNK"); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", "0,AAAA===="); h.error("CHUNK"); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", "0,AB=="); h.error("CHUNK"); ++tests; }
  { Harness h; h.start(image); h.p.beginOk = false;
    h.send("UPDATE_DATA", h.chunk(image, 0)); h.error("BEGIN_FAILED"); ++tests; }
  { Harness h; h.start(image); h.p.writeOk = false;
    h.send("UPDATE_DATA", h.chunk(image, 0)); h.error("WRITE_FAILED"); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_END", h.finishText(image));
    h.error("INCOMPLETE_IMAGE"); assert(!h.p.ends); ++tests; }
  { Harness h; h.start(image); h.transfer(image); h.send("UPDATE_END", std::string(44, 'A'));
    h.error("AUTH"); assert(!h.p.ends); ++tests; }
  { Harness h; auto badHash = std::string(64, 'a'); h.start(image, badHash); h.transfer(image);
    h.send("UPDATE_END", h.finishText(image, badHash)); h.error("SHA256"); assert(!h.p.ends); ++tests; }
  { Harness h; h.start(image); h.transfer(image); h.p.endOk = false;
    h.send("UPDATE_END", h.finishText(image)); h.error("END_FAILED"); ++tests; }
  { Harness h; h.start(image); h.send("UPDATE_DATA", h.chunk(image, 0)); h.p.isSafe = false;
    h.manager.tick(h.now++); h.error("UNSAFE"); assert(!h.p.ends); ++tests; }
  { Harness h; h.start(image); h.manager.tick(h.now + mpsm::kUpdateTimeoutMs);
    h.error("TIMEOUT"); assert(!h.p.ends); ++tests; }
  { Harness h; h.now = UINT32_MAX - 10; h.ready();
     h.manager.tick(20); assert(h.manager.exclusive());
     h.manager.tick(40000); assert(h.manager.status() == mpsm::UpdateManager::State::UartReady); ++tests; }
   { Harness h; h.ready(); h.now += 2 * mpsm::kUpdateSessionMs;
     h.manager.tick(h.now); assert(h.manager.status() == mpsm::UpdateManager::State::UartReady);
     assert(h.p.begins == 0 && h.p.writes == 0);
     h.send("UPDATE_BEGIN",h.beginText(image)); assert(h.responseVerb == "UPDATE_ACK");
     h.send("UPDATE_DATA",h.chunk(image,0)); assert(h.responseVerb == "UPDATE_ACK");
     assert(h.manager.status() == mpsm::UpdateManager::State::Receiving);
     h.manager.tick(h.now + mpsm::kUpdateTimeoutMs);h.error("TIMEOUT");assert(!h.p.ends);++tests; }
   { Harness h; h.ready();h.p.isSafe=false;h.manager.tick(h.now);h.error("UNSAFE");assert(!h.p.begins);++tests; }
   { Harness h; h.ready();h.now+=2*mpsm::kUpdateSessionMs;h.manager.tick(h.now);h.manager.cancel();
     assert(!h.manager.exclusive() && !h.p.begins && !h.p.ends);++tests; }
   { Harness h;h.now=UINT32_MAX-10;h.start(image);h.manager.tick(20);assert(h.manager.exclusive());
     h.manager.tick(40000);h.error("TIMEOUT");++tests; }
   { assert(!mpsm::updateTransferExpired(false,UINT32_MAX,0,0));
     assert(!mpsm::updateTransferExpired(true,100,90,95));
     assert(mpsm::updateTransferExpired(true,30100,90,100));
     assert(mpsm::updateTransferExpired(true,mpsm::kUpdateSessionMs+100,100,mpsm::kUpdateSessionMs));
     assert(!mpsm::updateTransferExpired(true,20,UINT32_MAX-10,UINT32_MAX-10));++tests; }
  { Harness h; h.start(image); h.transfer(image);
    h.send("UPDATE_ABORT", h.tag("UI1-UPDATE-ABORT\n" + std::string(32, '2')));
    assert(h.response == "UPDATE_ABORT,0" && h.p.ends == 0 && !h.p.running);
    assert(h.manager.status() == mpsm::UpdateManager::State::Idle); ++tests; }
  { Harness h; h.start(image); h.transfer(image); h.manager.cancel();
    assert(h.p.ends == 0 && !h.p.running && !h.manager.exclusive()); ++tests; }
  { Harness h; h.start(image); h.transfer(image); h.send("UPDATE_END", h.finishText(image));
    assert(h.manager.status() == mpsm::UpdateManager::State::CommitPending);
    assert(h.p.ends == 1 && h.p.stored == image);
    auto seq = h.seq;
    h.manager.feed("UPDATE_END", h.finishText(image).c_str(), seq, h.now++);
    assert(h.p.ends == 1 && h.responseVerb == "UPDATE_ACK");
    h.manager.cancel(); assert(h.manager.exclusive()); ++tests; }
  { Harness h; assert(!h.manager.feed("HELLO", "1", 1, h.now)); ++tests; }
  std::cout << tests << " portable update tests passed\n";
}
