// Bounded native HTTP contract, independent of socket/device code. MIT.
#pragma once
#include "approved_ui.hpp"
#include <cstddef>
#include <cstdint>
namespace mpsm_ui {
struct HttpRequest {
  static constexpr unsigned HeaderMax=1024, BodyMax=192;
  char header[HeaderMax+1]{},body[BodyMax+1]{};
  char method[8]{},path[96]{},host[64]{},origin[96]{},authorization[96]{},csrf[33]{},id[17]{};
  unsigned headerBytes=0,bodyBytes=0,contentLength=0;
  bool headers=false,complete=false;
  unsigned error=0;
  bool feed(char c);
private:
  bool parse();
};
class JsonBuffer {
public:
  JsonBuffer(char* out,std::size_t size):out_(out),size_(size){if(size)*out=0;}
  bool text(const char* value);
  bool quoted(const char* value);
  bool number(double value);
  bool boolean(bool value){return text(value?"true":"false");}
  bool good()const{return good_;}
  std::size_t length()const{return used_;}
private:
  char* out_;std::size_t size_,used_=0;bool good_=true;
};
class RemoteApi {
public:
  RemoteApi(UiController& owner,ApprovedUi& display,NetworkManager& network):owner_(owner),display_(display),network_(network){}
  bool state(char* out,std::size_t size,std::uint32_t now)const;
  bool files(char* out,std::size_t size,std::uint32_t now)const;
  bool preflight(char* out,std::size_t size,std::uint32_t now)const;
  unsigned command(const char* id,const char* body,std::uint32_t now);
  unsigned approval(const char* kind,char* out,std::size_t size,std::uint32_t now);
  void invalidateApprovals();
private:
  struct Approval{char token[33]{},nonce[33]{};std::uint32_t epoch=0,revision=0,at=0;bool enabled=false,used=false;} approvals_[2]{};
  struct Receipt {char id[17]{},body[HttpRequest::BodyMax+1]{};unsigned code=0;std::uint32_t at=0;} receipts_[4]{};
  unsigned cursor_=0;
  UiController& owner_;ApprovedUi& display_;NetworkManager& network_;
  unsigned apply(const char* body,std::uint32_t now);
  bool approvalValid(unsigned index,const char* ticket,std::uint32_t now)const;
};
bool remoteHost(const char* host,const char* stationIp);
bool remoteOrigin(const char* origin,const char* host);
bool constantEqual(const char* a,const char* b);
bool requestId(const char* id);
unsigned httpAdmission(const HttpRequest& request,const char* authorization,const char* csrf,const char* stationIp);
}
