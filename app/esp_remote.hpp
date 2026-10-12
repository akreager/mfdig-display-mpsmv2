#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <algorithm>
#include "remote_api.hpp"
#include "web_assets.hpp"
#include "web_secrets.hpp"
extern "C" {
#include <user_interface.h>
}
namespace mpsm_ui {
// One bounded connection; cooperative RX/TX. No framework POST-body allocation.
class EspRemote {
public:
  EspRemote(RemoteApi& api,NetworkManager& network):api_(api),network_(network),server_(80){makeAuthorization();}
  void stop(){api_.invalidateApprovals();if(client_)client_.stop();server_.stop();if(mdns_)MDNS.close();mdns_=listening_=false;network_.advertised(false);network_.webReady(false);request_=HttpRequest{};mode_=Mode::Idle;}
  void tick(std::uint32_t now,bool maintenance){
    if(maintenance||network_.state()!=NetworkManager::State::Connected){if(listening_)stop();return;}
    if(!listening_){if(ESP.getFreeHeap()<12000){network_.webReason("Web blocked: low heap");return;}if(!configured_){network_.webReason("Web credentials invalid");return;}std::uint8_t nonce[16];if(os_get_random(nonce,sizeof(nonce))!=0){network_.webReason("Web entropy unavailable");return;}
      static const char hex[]="0123456789abcdef";for(unsigned i=0;i<16;++i){csrf_[i*2]=hex[nonce[i]>>4];csrf_[i*2+1]=hex[nonce[i]&15];}csrf_[32]=0;
      server_.begin(80,1);if(server_.status()!=LISTEN){network_.webReason("Web socket bind failed");return;}server_.setNoDelay(true);mdns_=MDNS.begin("mpsm");if(mdns_)MDNS.addService("http","tcp",80);network_.advertised(mdns_);listening_=true;network_.webReady(true);network_.webReason("Web listening :80");}
    if(mdns_)MDNS.update();
    if(ESP.getFreeHeap()<8000){stop();network_.webReason("Web stopped: low heap");return;}
    if(mode_!=Mode::Idle){auto extra=server_.accept();if(extra)extra.stop();}
    if(mode_==Mode::Idle){client_=server_.accept();if(!client_)return;client_.setNoDelay(true);request_=HttpRequest{};started_=now;mode_=Mode::Receive;}
    if(!client_.connected()||std::uint32_t(now-started_)>5000){close();return;}
    if(mode_==Mode::Receive){
      for(unsigned budget=0;budget<256&&client_.available();++budget){const int c=client_.read();if(c<0)break;request_.feed(char(c));if(request_.error){reply(request_.error,"{\"error\":\"Invalid or oversized HTTP request\"}");break;}if(request_.complete){route(now);break;}}
      return;
    }
    if(mode_==Mode::Send){
      const auto available=client_.availableForWrite();if(!available)return;
      const unsigned budget=available<512?unsigned(available):512;
      if(headerSent_<headerLength_){const unsigned n=std::min(budget,headerLength_-headerSent_);headerSent_+=unsigned(client_.write(reinterpret_cast<const std::uint8_t*>(responseHeader_)+headerSent_,n));return;}
      const unsigned n=std::min(budget,bodyLength_-bodySent_);
      if(n){if(flashBody_)bodySent_+=unsigned(client_.write_P(reinterpret_cast<PGM_P>(flashBody_+bodySent_),n));else bodySent_+=unsigned(client_.write(reinterpret_cast<const std::uint8_t*>(responseBody_)+bodySent_,n));}
      if(bodySent_==bodyLength_)close();
    }
  }
private:
  enum class Mode : std::uint8_t{Idle,Receive,Send};
  RemoteApi& api_;NetworkManager& network_;WiFiServer server_;WiFiClient client_;
  HttpRequest request_;
  char authorization_[96]{},csrf_[33]{},responseHeader_[512]{},responseBody_[2048]{};
  const std::uint8_t* flashBody_=nullptr;
  unsigned headerSent_=0,headerLength_=0,bodySent_=0,bodyLength_=0;
  std::uint32_t started_=0;
  Mode mode_=Mode::Idle;bool listening_=false,mdns_=false,configured_=false;
  void close(){client_.stop();mode_=Mode::Idle;flashBody_=nullptr;}
  void makeAuthorization(){
    const auto user=std::strlen(WEB_USERNAME),pass=std::strlen(WEB_PASSWORD);
    if(!user||user>16||pass<16||pass>48)return;
    char raw[66];std::snprintf(raw,sizeof(raw),"%s:%s",WEB_USERNAME,WEB_PASSWORD);const auto n=std::strlen(raw);
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::strcpy(authorization_,"Basic ");unsigned at=6;
    for(unsigned i=0;i<n;i+=3){const unsigned a=static_cast<unsigned char>(raw[i]),b=i+1<n?static_cast<unsigned char>(raw[i+1]):0,c=i+2<n?static_cast<unsigned char>(raw[i+2]):0;
      authorization_[at++]=alphabet[a>>2];authorization_[at++]=alphabet[((a&3)<<4)|(b>>4)];authorization_[at++]=i+1<n?alphabet[((b&15)<<2)|(c>>6)]:'=';authorization_[at++]=i+2<n?alphabet[c&63]:'=';}
    authorization_[at]=0;std::memset(raw,0,sizeof(raw));configured_=true;
  }
  void reply(unsigned code,const char* text,const char* type="application/json",const std::uint8_t* compressed=nullptr,unsigned compressedBytes=0){
    if(text!=responseBody_)std::snprintf(responseBody_,sizeof(responseBody_),"%s",text);
    flashBody_=compressed;bodyLength_=compressed?compressedBytes:unsigned(std::strlen(responseBody_));bodySent_=headerSent_=0;
    const char* phrase=code==200?"OK":code==202?"Accepted":code==401?"Unauthorized":code==403?"Forbidden":code==409?"Conflict":code==501?"Not Implemented":"Error";
    const int n=std::snprintf(responseHeader_,sizeof(responseHeader_),"HTTP/1.1 %u %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n%s%s\r\n",code,phrase,type,bodyLength_,code==401?"WWW-Authenticate: Basic realm=\"MPSM LAN\"\r\n":"",compressed?"Content-Encoding: gzip\r\n":"");
    if(n<0||unsigned(n)>=sizeof(responseHeader_)){close();return;}headerLength_=unsigned(n);mode_=Mode::Send;
  }
  void route(std::uint32_t now){
    const auto admission=httpAdmission(request_,authorization_,csrf_,network_.address());
    if(admission!=200){reply(admission,"{\"error\":\"Private login and same-origin request required\"}");return;}
    if(!std::strcmp(request_.method,"GET")){
      if(!std::strcmp(request_.path,"/")||!std::strcmp(request_.path,"/web")){reply(200,"","text/html; charset=utf-8",NativeWebGzip,sizeof(NativeWebGzip));return;}
      if(!std::strcmp(request_.path,"/api/session")){std::snprintf(responseBody_,sizeof(responseBody_),"{\"csrf\":\"%s\"}",csrf_);reply(200,responseBody_);return;}
      const bool state=!std::strcmp(request_.path,"/api/state"),files=!std::strcmp(request_.path,"/api/files"),preflight=!std::strcmp(request_.path,"/api/preflight");
      if(state||files||preflight){const bool ok=state?api_.state(responseBody_,sizeof(responseBody_),now):preflight?api_.preflight(responseBody_,sizeof(responseBody_),now):api_.files(responseBody_,sizeof(responseBody_),now);reply(ok?200:503,ok?responseBody_:"{\"error\":\"Bounded response unavailable\"}");return;}
      reply(404,"{\"error\":\"Not found\"}");return;
    }
    if(!std::strcmp(request_.path,"/api/approval")){
      const char* kind=!std::strcmp(request_.body,"kind=stop")?"stop":!std::strcmp(request_.body,"kind=z")?"z":"";
      const auto code=api_.approval(kind,responseBody_,sizeof(responseBody_),now);
      reply(code,code==200?responseBody_:"{\"error\":\"Fresh job approval unavailable\"}");return;
    }
    if(std::strcmp(request_.path,"/api/command")){reply(404,"{\"error\":\"No such command endpoint\"}");return;}
    const auto code=api_.command(request_.id,request_.body,now);
    reply(code,code==200?"{\"accepted\":true,\"localGrant\":true}":code==202?"{\"accepted\":true,\"completed\":false}":code==501?"{\"error\":\"Feature unavailable; use display/host\"}":"{\"error\":\"Request invalid, changed, busy or unsupported by peer\"}");
  }
};
}
