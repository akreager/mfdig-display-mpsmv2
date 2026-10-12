// HOST ONLY review worker using the real native API/command owner. No devices.
#include "app/remote_api.hpp"
#include <iostream>
#include <string>
#include <cstring>
#include <cstdio>
#include <chrono>
using namespace mpsm_ui;
struct Net : NetworkIo {
  NetworkDraft draft;
  bool scan()override{return true;}int scanResult()override{return 0;}bool scanRow(unsigned,ScanNetwork&)override{return false;}void releaseScan()override{}
  bool connect(const NetworkDraft& value)override{draft=value;return true;}
  bool connected(const char*,char (&ip)[16])override{std::strcpy(ip,"127.0.0.1");return true;}void off()override{}
};
struct Sink : ActionSink {std::string verb,payload;unsigned intents=0;bool submit(const char* v,const char* p)override{verb=v;payload=p;return true;}
  bool motionIntent(char (&out)[33])override{std::snprintf(out,sizeof(out),"%032x",++intents);return true;}
};
int main(){Net io;NetworkManager net(io);net.hidden();net.ssid("Host-only review");net.password("host-private-test");net.connect(100);net.tick(100);
  Sink sink;UiController owner(sink);ApprovedUi display(owner);RemoteApi api(owner,display,net);
  unsigned now=100,state=0,epoch=3,feed=100,flow=100,fan=40;float hot=200,bed=60,ht=200,bt=60;unsigned generation=0;std::string fileTag,data;const char hex[]="0123456789ABCDEF";
  const auto refresh=[&](){char s[160];std::snprintf(s,sizeof(s),"%u,35,1800,%.0f,%.0f,%.0f,%.0f,30,40,10,0,7,%u",state,double(hot),double(ht),double(bed),double(bt),state==1?1:0);owner.ingest("STATE",s,now);owner.ingest("JOB","Host-only.gcode,100000,35000",now);char rates[30];std::snprintf(rates,sizeof(rates),"%u,%u",feed,flow);owner.ingest("RATES",rates,now);char fans[20];std::snprintf(fans,sizeof(fans),"%u,%u",fan,fan<40?40:fan);owner.ingest("FANS",fans,now);
    if(*owner.jobGuard().nonce&&!*owner.jobGuard().challenge){std::snprintf(s,sizeof(s),"%s,%u,%u,%u,0",owner.jobGuard().nonce,epoch,state,state==1||state==2?1:0);owner.ingest("JOB_GUARD",s,now);std::snprintf(s,sizeof(s),"%s,%u,%s",owner.jobGuard().nonce,epoch,fileTag.c_str());owner.ingest("JOB_TAG",s,now);}
    display.observe();display.tickWork(now);
    const auto chunk=owner.fileChunk();if(chunk.waiting&&!data.empty()){std::string reply=std::string(chunk.token)+","+std::to_string(chunk.offset)+","+std::to_string(data.size())+",";for(unsigned i=chunk.offset;i<std::min(unsigned(data.size()),chunk.offset+32);++i){const auto b=std::uint8_t(data[i]);reply+=hex[b>>4];reply+=hex[b&15];}owner.ingest("F_DATA",reply.c_str(),now);display.tickWork(now);}
  };
  owner.ingest("CAPS","1,65535,120,120,120,170,260,100",now);owner.ingest("INFO","Marlin native API HOST SIMULATED; no hardware",now);refresh();
  owner.requestJobGuard(now);owner.ingest("JOB_REKEY",owner.jobGuard().nonce,now);owner.requestJobGuard(now);
  {char s[96];std::snprintf(s,sizeof(s),"%s,3,0,0,0",owner.jobGuard().nonce);owner.ingest("JOB_GUARD",s,now);}
  owner.ingest("FEATURES","1,3",now);
  // Feed a HOST-SIMULATED file through the actual native preview/parser/launch
  // workflow. No file/device I/O or model-independent browser simulation.
  data="; UI1_TIME 3600\n; UI1_MATERIAL PLA\n";std::uint8_t bits[128];for(unsigned i=0;i<128;++i)bits[i]=std::uint8_t(i);std::uint32_t crc=0xffffffff;
  for(auto b:bits){crc^=b;for(unsigned n=0;n<8;++n)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}crc^=0xffffffff;
  for(unsigned part=0;part<4;++part){data+="; UI1_PREVIEW32 "+std::to_string(part)+":";for(unsigned i=0;i<32;++i){const auto b=bits[part*32+i];data+=hex[b>>4];data+=hex[b&15];}data+='\n';}
  char hash[9];std::snprintf(hash,sizeof(hash),"%08X",crc);data+="; UI1_PREVIEW_CRC "+std::string(hash)+"\nG28\n";
  display.input(0,Click,now);owner.ingest("FILE","0,0,1,Host-only.gcode",now);owner.ingest("LIST_END","0,1,1",now);display.input(3,Click,now);
  for(unsigned round=0;round<100&&display.printCache().state()==PrintCache::State::Reading;++round){display.tickWork(now);const auto chunk=owner.fileChunk();if(chunk.waiting){std::string reply=std::string(chunk.token)+","+std::to_string(chunk.offset)+","+std::to_string(data.size())+",";for(unsigned i=chunk.offset;i<std::min(unsigned(data.size()),chunk.offset+32);++i){const auto b=std::uint8_t(data[i]);reply+=hex[b>>4];reply+=hex[b&15];}owner.ingest("F_DATA",reply.c_str(),now);}}
  display.tickWork(now);display.input(0,Click,now);fileTag=sink.payload.substr(0,32);owner.ingest("ACK","PSTART_T",now);state=1;++epoch;refresh();
  const auto started=std::chrono::steady_clock::now();
  std::string line;while(std::getline(std::cin,line)){now=100+unsigned(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started).count());refresh();char out[2048]{};unsigned code=200;
    if(line.rfind("PARSE ",0)==0){HttpRequest request;const auto hex=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
      const auto input=line.substr(6);bool valid=input.size()%2==0;
      for(unsigned i=0;valid&&i<input.size();i+=2){const int a=hex(input[i]),b=hex(input[i+1]);if(a<0||b<0){valid=false;break;}request.feed(char(a*16+b));}
      code=!valid?400:request.error?request.error:request.complete?200:400;
      std::snprintf(out,sizeof(out),"{\"parsed\":%s,\"headerBytes\":%u,\"hostOnly\":true}",code==200?"true":"false",request.headerBytes);
    }
    else if(line=="STATE"){api.state(out,sizeof(out),now);}
    else if(line=="FILES"){api.files(out,sizeof(out),now);}
    else if(line=="PREFLIGHT"){api.preflight(out,sizeof(out),now);}
    else if(line.rfind("APPROVE ",0)==0){code=api.approval(line.substr(8).c_str(),out,sizeof(out),now);if(code!=200)std::strcpy(out,"{\"error\":\"Host job approval unavailable\"}");}
    else if(line=="NEXT_JOB"){++epoch;state=1;fileTag.clear();refresh();std::strcpy(out,"{\"hostOnly\":true}");}
    else if(line.rfind("CMD ",0)==0){const auto split=line.find(' ',4);if(split==std::string::npos){code=400;std::strcpy(out,"{}");}else{
      const auto id=line.substr(4,split-4),body=line.substr(split+1);sink.verb.clear();code=api.command(id.c_str(),body.c_str(),now);
      if(code==202&&!sink.verb.empty()){
        if(sink.verb=="TEMP"){char axis=0;int value=0;std::sscanf(sink.payload.c_str(),"%c,%d",&axis,&value);(axis=='E'?ht:bt)=float(value);}
        else if(sink.verb=="TEMP_PAIR"){int a=0,b=0;std::sscanf(sink.payload.c_str(),"%d,%d",&a,&b);ht=float(a);bt=float(b);}
        else if(sink.verb=="FEED")feed=unsigned(std::stoul(sink.payload));else if(sink.verb=="FLOW")flow=unsigned(std::stoul(sink.payload));
        else if(sink.verb=="FAN")fan=unsigned(std::stoul(sink.payload.substr(2)));
        else if(sink.verb=="PAUSE")state=2;else if(sink.verb=="RESUME")state=1;
         else if(sink.verb=="PSTOP_G"){state=0;++epoch;}
         else if(sink.verb=="PSTART_T"){fileTag=sink.payload.substr(0,32);state=1;++epoch;}
        if(sink.verb=="LIST"){++generation;char entry[100];std::snprintf(entry,sizeof(entry),"0,0,%u,Host-only.gcode",generation);owner.ingest("FILE",entry,now);char end[40];std::snprintf(end,sizeof(end),"0,1,%u",generation);owner.ingest("LIST_END",end,now);}
        else owner.ingest("ACK",sink.verb.c_str(),now);
        refresh();
      }
      std::strcpy(out,code==200?"{\"accepted\":true,\"localGrant\":true,\"hostOnly\":true}":code==202?"{\"accepted\":true,\"completed\":false,\"hostOnly\":true}":"{\"error\":\"Host mock: unavailable, stale, busy, invalid or unsupported\"}");
    }}else{code=400;std::strcpy(out,"{}");}
    std::cout<<code<<" "<<out<<'\n'<<std::flush;
  }
}
