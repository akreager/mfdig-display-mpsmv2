#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ui1 {
constexpr std::size_t max_line = 192, max_verb = 20, max_payload = 140;
struct Packet { std::uint16_t seq = 0; char verb[max_verb + 1]{}; char payload[max_payload + 1]{}; };
inline std::uint16_t crc16(const char* bytes, std::size_t length) {
  std::uint16_t crc = 0xffff;
  for (std::size_t i = 0; i < length; ++i) {
    crc ^= std::uint16_t(static_cast<unsigned char>(bytes[i])) << 8;
    for (unsigned bit = 0; bit < 8; ++bit)
      crc = static_cast<std::uint16_t>((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
  }
  return crc;
}
inline bool verbChar(char c) { return (c >= 'A' && c <= 'Z') || c == '_'; }
inline bool payloadChar(char c) { return c >= 0x20 && c <= 0x7e && c != '|'; }
inline int hex(char c) { return c >= '0' && c <= '9' ? c-'0' : c >= 'A' && c <= 'F' ? c-'A'+10 : -1; }
inline bool decode(const char* line, std::size_t n, Packet& out) {
  if (!line || n < 12 || n >= max_line || std::memcmp(line,"UI1|",4) || line[n-5] != '|') return false;
  const std::size_t end = n-5;
  std::uint16_t received = 0;
  for (std::size_t i=n-4; i<n; ++i) { const int h=hex(line[i]); if (h<0) return false; received=(received<<4)|h; }
  if (crc16(line,end) != received) return false;
  std::size_t a=4; std::uint32_t seq=0;
  if (a>=end || line[a]<'0' || line[a]>'9') return false;
  while (a<end && line[a]!='|') {
    if (line[a]<'0' || line[a]>'9') return false;
    seq=seq*10u+unsigned(line[a]-'0'); if (seq>65535u) return false; ++a;
  }
  if (a>=end || a-4>5) return false;
  const std::size_t verbStart=++a;
  while (a<end && line[a]!='|') { if (!verbChar(line[a])) return false; ++a; }
  if (a>=end || a==verbStart || a-verbStart>max_verb) return false;
  const std::size_t valueStart=a+1;
  if (end-valueStart>max_payload) return false;
  for (std::size_t i=valueStart;i<end;++i) if (!payloadChar(line[i])) return false;
  Packet temp; temp.seq=static_cast<std::uint16_t>(seq);
  std::memcpy(temp.verb,line+verbStart,a-verbStart);
  std::memcpy(temp.payload,line+valueStart,end-valueStart);
  out=temp; return true;
}
inline std::size_t encode(std::uint16_t seq,const char* verb,const char* payload,char* output,std::size_t capacity) {
  if (!verb || !payload || !output || !capacity) return 0;
  std::size_t v=0,p=0;
  while (verb[v] && v<=max_verb) { if (!verbChar(verb[v])) return 0; ++v; }
  while (payload[p] && p<=max_payload) { if (!payloadChar(payload[p])) return 0; ++p; }
  if (!v || v>max_verb || p>max_payload) return 0;
  char temp[max_line];
  int body=std::snprintf(temp,sizeof(temp),"UI1|%u|%s|%s",unsigned(seq),verb,payload);
  if (body<0 || std::size_t(body)+6>=sizeof(temp) || std::size_t(body)+7>capacity) return 0;
  const int tail=std::snprintf(temp+body,sizeof(temp)-body,"|%04X\n",unsigned(crc16(temp,body)));
  if (tail!=6) return 0;
  std::memcpy(output,temp,std::size_t(body)+7); return std::size_t(body)+6;
}
enum class Event { None, Packet, Invalid, Overflow };
class Decoder {
 public:
  Event feed(std::uint8_t byte) {
    if (byte=='\n') {
      if (discard_) { reset(); return Event::Overflow; }
      const bool ok=decode(line_,count_,packet_); count_=0;
      return ok?Event::Packet:Event::Invalid;
    }
    if (discard_) return Event::None;
    if (byte<0x20 || byte>0x7e || count_>=max_line-1) { discard_=true; return Event::None; }
    line_[count_++]=static_cast<char>(byte); return Event::None;
  }
  const Packet& packet() const { return packet_; }
  void reset() { count_=0; discard_=false; }
 private:
  char line_[max_line]{}; std::size_t count_=0; bool discard_=false; Packet packet_{};
};
} // namespace ui1
