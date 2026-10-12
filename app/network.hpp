// Native RAM-only network state. No boot auto-connect or persisted credentials. MIT.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
namespace mpsm_ui {
struct ScanNetwork { char ssid[33]{}; int rssi=-100; bool open=false, supported=true; };
struct NetworkDraft { char ssid[33]{},password[64]{},dns1[16]{},dns2[16]{}; bool open=false,manualDns=false; };
struct NetworkDiagnostics { std::uint32_t heap=0,largestBlock=0;char mac[18]{}; };
class NetworkIo {
public:
  virtual ~NetworkIo()=default;
  virtual bool scan()=0;
  virtual int scanResult()=0; // -1 running; -2 failed; >=0 total
  virtual bool scanRow(unsigned index,ScanNetwork& row)=0;
  virtual void releaseScan()=0;
  virtual bool connect(const NetworkDraft& draft)=0;
  virtual bool connected(const char* ssid,char (&address)[16])=0;
  virtual void off()=0;
  virtual void poll() {} // deferred read-only SDK cleanup; no radio ownership change
  virtual int status()const{return -1;} // real SDK status, or unavailable on host
  virtual bool associated()const{return status()==3;} // distinct from IPv4 readiness
  virtual int eventCode()const{return -1;}
  virtual NetworkDiagnostics diagnostics()const{return {};}
};
class NetworkManager {
public:
  enum class State : std::uint8_t { Off, Scanning, Results, Connecting, Connected, Failed };
  explicit NetworkManager(NetworkIo& io):io_(io){}
  State state()const{return state_;}
  unsigned scanCount()const{return scanCount_;}
  const ScanNetwork& scanAt(unsigned index)const{return scans_[index<scanCount_?index:0];}
  const NetworkDraft& draft()const{return draft_;}
  const char* address()const{return address_;}
  const char* connectedSsid()const{return connectedSsid_;}
  unsigned savedCount()const{return savedCount_;}
  const char* savedSsid(unsigned index)const{return saved_[index<savedCount_?index:0].draft.ssid;}
  const char* message()const{return message_;}
  bool mdns()const{return mdns_;}
  bool webReady()const{return web_;}
  void webReady(bool ready){web_=ready;}
  const char* webReason()const{return webReason_;}
  void webReason(const char* reason){webReason_=reason;}
  int sdkStatus()const{return sdkStatus_;}
  int eventCode()const{return eventCode_;}
  bool associated()const{return associated_;}
  const NetworkDiagnostics& diagnostics()const{return diagnostics_;}
  void advertised(bool available){mdns_=available;}
  bool scan(std::uint32_t now){
    if(state_==State::Scanning||state_==State::Connecting)return false;
    if(state_==State::Connected)disconnect();
    scanCount_=0;
    if(!io_.scan()){state_=State::Failed;message_="Scan failed";return false;}
    state_=State::Scanning;started_=now;message_="Scanning";return true;
  }
  void hidden(){draft_=NetworkDraft{};message_="Enter SSID and password";}
  bool select(unsigned index){if(index>=scanCount_||!scans_[index].supported)return false;draft_=NetworkDraft{};
    std::strcpy(draft_.ssid,scans_[index].ssid);draft_.open=scans_[index].open;
    for(unsigned i=0;i<savedCount_;++i)if(!std::strcmp(saved_[i].draft.ssid,draft_.ssid))draft_=saved_[i].draft;
    return true;
  }
  bool recall(unsigned index){if(index>=savedCount_)return false;draft_=saved_[index].draft;return true;}
  bool canSave()const{return ascii(draft_.ssid,32,true)&&(draft_.open||(ascii(draft_.password,63,false)&&std::strlen(draft_.password)>=8));}
  int saveDraft(){if(!canSave()){message_="SSID/password required";return -1;}const int slot=remember();message_="Network saved in RAM only";return slot;}
  bool ssid(const char* value){if(!ascii(value,32,true))return false;if(std::strcmp(value,draft_.ssid)){std::memset(draft_.password,0,sizeof(draft_.password));draft_.open=false;}std::strcpy(draft_.ssid,value);return true;}
  bool password(const char* value){if(!ascii(value,63,false)||(!draft_.open&&std::strlen(value)<8))return false;std::strcpy(draft_.password,value);return true;}
  bool dns(bool manual,const char* first,const char* second){if(manual&&(!ipv4(first)||!ipv4(second)))return false;draft_.manualDns=manual;
    if(manual){std::strcpy(draft_.dns1,first);std::strcpy(draft_.dns2,second);}else{std::memset(draft_.dns1,0,16);std::memset(draft_.dns2,0,16);}return true;}
  bool connect(std::uint32_t now){
    if(state_==State::Scanning||state_==State::Connecting)return false;
    if(!ascii(draft_.ssid,32,true)||(!draft_.open&&(!ascii(draft_.password,63,false)||std::strlen(draft_.password)<8))){message_="SSID/password required";return false;}
    std::memset(address_,0,sizeof(address_));std::memset(connectedSsid_,0,sizeof(connectedSsid_));mdns_=web_=false;webReason_="Not listening";
    if(!io_.connect(draft_)){state_=State::Failed;message_="Connection refused";return false;}
    state_=State::Connecting;started_=now;associationAt_=now;associated_=false;eventCode_=-1;message_="Associating";return true;
  }
  void tick(std::uint32_t now){
    io_.poll();
    // Read once per second, not once per raster/input loop. This also prevents
    // changing heap digits from continuously queuing another diagnostic redraw.
    if(!diagnosticsKnown_||std::uint32_t(now-diagnosticsAt_)>=1000){diagnostics_=io_.diagnostics();diagnosticsAt_=now;diagnosticsKnown_=true;}
    if(state_==State::Scanning){const int count=io_.scanResult();
      if(count==-1&&std::uint32_t(now-started_)<10000)return;
      if(count<0){io_.releaseScan();io_.off();state_=State::Failed;message_="Scan failed or timed out";return;}
      for(unsigned i=0;i<unsigned(count)&&i<64;++i){ScanNetwork row;if(!io_.scanRow(i,row)||!ascii(row.ssid,32,true))continue;
        bool duplicate=false;for(unsigned n=0;n<scanCount_;++n)duplicate=duplicate||!std::strcmp(scans_[n].ssid,row.ssid);if(duplicate)continue;
        if(scanCount_<12)scans_[scanCount_++]=row;
      }
      io_.releaseScan();state_=State::Results;message_=scanCount_?"Select a network":"No supported results";
    }else if(state_==State::Connecting){
       sdkStatus_=io_.status();
       eventCode_=io_.eventCode();
       const bool linked=io_.associated();if(linked&&!associated_)associationAt_=now;associated_=linked;
       message_=linked?"Obtaining DHCP address":"Associating";
      if(io_.connected(draft_.ssid,address_)){associated_=true;std::strcpy(connectedSsid_,draft_.ssid);state_=State::Connected;remember();message_="Connected; credentials in RAM only";}
      else if(sdkStatus_==1)fail("SSID unavailable");
      else if(sdkStatus_==6)fail("Wrong Wi-Fi password");
      else if(sdkStatus_==4)fail("Wi-Fi connection rejected");
      else if(std::uint32_t(now-(linked?associationAt_:started_))>=20000)fail(linked?"DHCP timed out":"Association timed out");
    }else if(state_==State::Connected){sdkStatus_=io_.status();if(!io_.connected(connectedSsid_,address_))fail("Link lost; retry explicitly");}
  }
  void disconnect(){io_.off();state_=State::Off;associated_=false;mdns_=web_=false;std::memset(address_,0,16);std::memset(connectedSsid_,0,33);message_="Wi-Fi off";webReason_="Not listening";sdkStatus_=io_.status();}
  void suspend(){disconnect();} // maintenance owns radio; never silently restore
  void poll(){io_.poll();}
  bool forget(unsigned index){if(index>=savedCount_)return false;
    if(!std::strcmp(saved_[index].draft.ssid,draft_.ssid))std::memset(draft_.password,0,sizeof(draft_.password));
    for(unsigned i=index+1;i<savedCount_;++i)saved_[i-1]=saved_[i];
    saved_[--savedCount_]=Saved{};return true;
  }
  static bool ascii(const char* value,unsigned max,bool nonempty){if(!value)return false;unsigned n=0;while(n<=max&&value[n]){if(value[n]<32||value[n]>126)return false;++n;}return n<=max&&(!nonempty||n);}
  static bool ipv4(const char* value){if(!value||std::strlen(value)>15)return false;unsigned count=0,n=0,digits=0;
    for(const char* p=value;;++p){if(*p>='0'&&*p<='9'){n=n*10+unsigned(*p-'0');if(++digits>3||n>255)return false;}
      else if(*p=='.'||!*p){if(!digits||++count>4)return false;if(!*p)return count==4;n=digits=0;}else return false;}
  }
private:
  struct Saved { NetworkDraft draft;std::uint32_t used=0; } saved_[5]{};
  NetworkIo& io_;NetworkDraft draft_;ScanNetwork scans_[12]{};
  State state_=State::Off;unsigned scanCount_=0,savedCount_=0;
  bool mdns_=false,web_=false;
  int sdkStatus_=-1,eventCode_=-1;bool associated_=false;const char* webReason_="Not listening";
  NetworkDiagnostics diagnostics_{};std::uint32_t diagnosticsAt_=0;bool diagnosticsKnown_=false;
  std::uint32_t started_=0,associationAt_=0,clock_=0;
  char address_[16]{},connectedSsid_[33]{};const char* message_="Wi-Fi off";
  void fail(const char* reason){io_.off();state_=State::Failed;associated_=false;message_=reason;mdns_=web_=false;webReason_="Not listening";std::memset(address_,0,16);std::memset(connectedSsid_,0,33);}
   int remember(){unsigned slot=savedCount_;for(unsigned i=0;i<savedCount_;++i)if(!std::strcmp(saved_[i].draft.ssid,draft_.ssid))slot=i;
    if(slot==5){slot=0;for(unsigned i=1;i<5;++i)if(saved_[i].used<saved_[slot].used)slot=i;}
    else if(slot==savedCount_)++savedCount_;
    saved_[slot].draft=draft_;saved_[slot].used=++clock_;
    return int(slot);
  }
};
}
