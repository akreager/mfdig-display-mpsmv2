#pragma once
#include "wire.hpp"
#include <cstdint>
#include <cstring>

namespace mpsm_app {
class LinkIo {
 public:
  virtual ~LinkIo() = default;
  virtual int read() = 0;
  virtual std::size_t write(const char*, std::size_t) = 0;
};
class LinkEvents {
 public:
  virtual ~LinkEvents() = default;
  virtual void received(const ui1::Packet&, std::uint32_t) = 0;
  virtual void uncertain(const char*) = 0;
  virtual bool special(const ui1::Packet&, std::uint32_t) { return false; }
};
class BridgeClient {
 public:
  BridgeClient(LinkIo& io, LinkEvents& events) : io_(io),events_(events) {}
  void pump(std::uint32_t now) {
    // Update readback/OTA safety callbacks may pump the link. Do not reenter a
    // decoder callback or let another frame mutate its payload during handling.
    if(pumping_)return;
    pumping_=true;
    for(unsigned budget=0; budget<512; ++budget) {
      const int c=io_.read(); if(c<0)break;
      if(decoder_.feed(static_cast<std::uint8_t>(c))!=ui1::Event::Packet)continue;
      const auto p=decoder_.packet();
      if(events_.special(p,now))continue;
      if(!std::strcmp(p.verb,"CAPS"))known_=true;
      if(!std::strcmp(p.verb,"STATE"))lastState_=now;
      const bool actionReply=!std::strcmp(p.verb,"ACK") || !std::strcmp(p.verb,"ERROR");
      const bool files=!std::strcmp(p.verb,"FILE") || !std::strcmp(p.verb,"LIST_END");
      if(actionReply && (p.seq==0 || p.seq!=pending_))continue;
      if(files && (p.seq==0 || p.seq!=listSequence_))continue;
      if(actionReply)pending_=0;
      events_.received(p,now);
    }
    if(pending_ && std::uint32_t(now-actionAt_)>=3000u) {
      pending_=0; events_.uncertain("ACTION UNCONFIRMED - CHECK STATE");
    }
    pumping_=false;
  }
  void tick(std::uint32_t now) {
    pump(now);
    if(suspended_)return;
    if(!known_ && std::uint32_t(now-queryAt_)>=2000u){queryAt_=now;send("HELLO","1",now);send("INFO","",now);}
    else if(known_ && std::uint32_t(now-queryAt_)>=500u){queryAt_=now;send("STATE","",now);}
  }
  bool send(const char* verb,const char* payload,std::uint32_t now) {
    const bool query=!std::strcmp(verb,"HELLO") || !std::strcmp(verb,"INFO") ||
                     !std::strcmp(verb,"STATE") || !std::strcmp(verb,"LIST") ||
                       !std::strcmp(verb,"JOB") || !std::strcmp(verb,"FANS") || !std::strcmp(verb,"RATES") ||
                         !std::strcmp(verb,"E_LIMITS") || !std::strcmp(verb,"E_STATUS") || !std::strcmp(verb,"JOB_GUARD") || !std::strcmp(verb,"JOB_BIND") || !std::strcmp(verb,"FEATURES") || !std::strcmp(verb,"F_READ") || !std::strcmp(verb,"MOTION_CFG") || !std::strcmp(verb,"PID_STATUS") || !std::strcmp(verb,"MOVE_STATUS") || !std::strcmp(verb,"CAL_STATUS");
    if(suspended_ || (!query && pending_))return false;
    char output[ui1::max_line]; const std::uint16_t seq=next();
    const auto size=ui1::encode(seq,verb,payload,output,sizeof(output)); if(!size)return false;
    if(io_.write(output,size)!=size){events_.uncertain("UART SHORT WRITE - NOT RETRIED");return false;}
    if(!std::strcmp(verb,"LIST"))listSequence_=seq;
    if(!query){pending_=seq;actionAt_=now;}
    return true;
  }
  void suspend(bool value){suspended_=value;}
  bool fresh(std::uint32_t now)const{return known_ && std::uint32_t(now-lastState_)<2000u;}
  bool pending()const{return pending_!=0;}
 private:
  std::uint16_t next(){if(++sequence_==0)sequence_=1;return sequence_;}
  LinkIo& io_; LinkEvents& events_; ui1::Decoder decoder_;
  bool known_=false,suspended_=false,pumping_=false;
  std::uint16_t sequence_=0,pending_=0,listSequence_=0;
  std::uint32_t queryAt_=0,lastState_=0,actionAt_=0;
};
} // namespace mpsm_app
