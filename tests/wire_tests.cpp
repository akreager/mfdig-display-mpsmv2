#include "wire.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
int main() {
  assert(ui1::crc16("123456789",9)==0x29b1);
  char line[192]; auto n=ui1::encode(42,"HELLO","1",line,sizeof(line)); assert(n);
  ui1::Packet packet; assert(ui1::decode(line,n-1,packet)); assert(packet.seq==42 && !std::strcmp(packet.verb,"HELLO"));
  ui1::Decoder d; for(std::size_t i=0;i<n-1;i++)assert(d.feed(line[i])==ui1::Event::None);
  assert(d.feed('\n')==ui1::Event::Packet);
  line[5]^=1; assert(!ui1::decode(line,n-1,packet));
  assert(!ui1::encode(1,"HOME","A|X",line,sizeof(line)));
  for(unsigned i=0;i<250;i++) { d.feed('A'); }
  assert(d.feed('\n')==ui1::Event::Overflow);
  n=ui1::encode(0,"STATE","0,0,0,20,0,20,0,0,0,0,0,0,0",line,sizeof(line)); assert(n);
  for(std::size_t i=0;i<n-1;i++) { d.feed(line[i]); }
  assert(d.feed('\n')==ui1::Event::Packet);
  std::uint32_t seed=123;
  for(unsigned i=0;i<1000000;i++){seed=1664525u*seed+1013904223u;d.feed(seed>>24);}
  std::cout<<"PASS: UI1 CRC/framing, corruption, limits, resync and million-byte fuzz.\n";
}
