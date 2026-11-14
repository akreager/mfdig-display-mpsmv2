#include "bridge_client.hpp"
#include <cassert>
#include <string>
#include <iostream>
struct Io:mpsm_app::LinkIo {
 std::string in,out;bool shortWrite=false;
 int read()override{if(in.empty())return-1;int c=static_cast<unsigned char>(in[0]);in.erase(0,1);return c;}
 std::size_t write(const char*p,std::size_t n)override{out.append(p,n);return shortWrite?n-1:n;}
};
struct Events:mpsm_app::LinkEvents{unsigned receivedCount=0,faults=0;void received(const ui1::Packet&,std::uint32_t)override{receivedCount++;}void uncertain(const char*)override{faults++;}};
int main(){Io io;Events events;mpsm_app::BridgeClient client(io,events);client.tick(2000);assert(io.out.find("HELLO")!=std::string::npos);assert(io.out.find("HOME")==std::string::npos);
char line[192];auto n=ui1::encode(0,"CAPS","1,255,120,120,120,170,250,100",line,sizeof(line));io.in.assign(line,n);client.pump(2010);
n=ui1::encode(0,"STATE","0,0,0,20,0,20,0,0,0,0,0,7,0",line,sizeof(line));io.in.assign(line,n);client.pump(2020);assert(client.fresh(2030));
io.out.clear();assert(client.send("HOME","A",2030));assert(!client.send("JOG","X,1.0",2040));assert(client.pending());
const auto received=events.receivedCount;
n=ui1::encode(65535,"ACK","HOME",line,sizeof(line));io.in.assign(line,n);client.pump(2040);
assert(client.pending() && events.receivedCount==received); // foreign ACK cannot unlock UI
client.pump(5030);assert(events.faults==1);assert(!client.pending());assert(io.out.find("HOME")==io.out.rfind("HOME"));
client.suspend(true);assert(!client.send("TEMP","E,190",6000));client.suspend(false);io.shortWrite=true;assert(!client.send("HOME","A",6000));assert(events.faults==2);
assert(!client.fresh(6000));
io.shortWrite=false;io.out.clear();assert(client.send("LIST","0",6100));
ui1::Packet listRequest;assert(ui1::decode(io.out.data(),io.out.size()-1,listRequest));
n=ui1::encode(listRequest.seq-1,"FILE","0,0,1,bad.gcode",line,sizeof(line));io.in.assign(line,n);client.pump(6101);
assert(events.receivedCount==received);
n=ui1::encode(listRequest.seq,"FILE","0,0,1,good.gcode",line,sizeof(line));io.in.assign(line,n);client.pump(6102);
assert(events.receivedCount==received+1);
 io.out.clear();assert(client.send("RATES","",6103));assert(!client.pending());
 ui1::Packet ratesRequest;assert(ui1::decode(io.out.data(),io.out.size()-1,ratesRequest));
 assert(!std::strcmp(ratesRequest.verb,"RATES"));
  assert(client.send("FLOW","125",6104));assert(client.pending());
  assert(client.send("JOB_GUARD","0123456789abcdef0123456789abcdef",6105));assert(client.pending());
  n=ui1::encode(0,"JOB_REKEY","0123456789abcdef0123456789abcdef",line,sizeof(line));io.in.assign(line,n);client.pump(6106);assert(client.pending());
  assert(client.send("JOB_BIND","0123456789abcdef0123456789abcdef,1123456789abcdef0123456789abcdef",6107));assert(client.pending());
   assert(!client.send("PSTOP_G","1123456789abcdef0123456789abcdef,1",6108));
   // Every negotiated status/config query stays read-only during an outstanding
   // mutation. Prefixes and save commands must never inherit that classification.
   for(const auto* verb:{"FEATURES","F_READ","MOTION_CFG","PID_STATUS","MOVE_STATUS","CAL_STATUS"})assert(client.send(verb,"",6109)&&client.pending());
   assert(!client.send("MOTION_CFG_X","",6109)&&!client.send("SETTINGS_SAVE","1123456789abcdef0123456789abcdef,1",6109));
   client.pump(9104);assert(!client.pending());io.out.clear();
   assert(client.send("SETTINGS_SAVE","1123456789abcdef0123456789abcdef,1",9105)&&client.pending());
   ui1::Packet saveRequest;assert(ui1::decode(io.out.data(),io.out.size()-1,saveRequest));
   n=ui1::encode(saveRequest.seq,"SETTINGS_RESULT","1123456789abcdef0123456789abcdef,1,3",line,sizeof(line));io.in.assign(line,n);client.pump(9106);assert(client.pending());
   n=ui1::encode(saveRequest.seq,"ACK","SETTINGS_SAVE",line,sizeof(line));io.in.assign(line,n);client.pump(9107);assert(!client.pending());
 std::cout<<"PASS: query-only startup, correlated actions/listings, read-only rate queries, ownership/timeouts, freshness and no replay.\n";}
