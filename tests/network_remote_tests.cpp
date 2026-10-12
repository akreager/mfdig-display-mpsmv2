#include "app/remote_api.hpp"
#include "app/usb_uart_entry.hpp"
#include <limits>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": " #x "\n";std::exit(1);}}while(false)
using namespace mpsm_ui;
struct Io : NetworkIo {
  NetworkDraft current;bool linked=false,scanning=false;unsigned calls=0,offs=0;int result=-1;
  int sdk=-1,reason=0;bool dhcp=true,association=false;mutable unsigned diagnosticReads=0;
  bool scan()override{scanning=true;++calls;return true;}
  int scanResult()override{return result;}
  bool scanRow(unsigned i,ScanNetwork& out)override{const char* names[]={"Studio","Open","Studio","Legacy"};if(i>=4)return false;std::strcpy(out.ssid,names[i]);out.open=i==1;out.supported=i!=3;return true;}
  void releaseScan()override{scanning=false;}
  bool connect(const NetworkDraft& in)override{current=in;++calls;return true;}
  bool connected(const char* ssid,char (&ip)[16])override{if(!linked||!dhcp||std::strcmp(current.ssid,ssid))return false;std::strcpy(ip,"192.168.1.42");return true;}
  void off()override{linked=false;++offs;}
  int status()const override{return sdk;}
  bool associated()const override{return association||sdk==3;}
  int eventCode()const override{return reason;}
  NetworkDiagnostics diagnostics()const override{++diagnosticReads;NetworkDiagnostics d;d.heap=9500;d.largestBlock=7000;std::strcpy(d.mac,"00:11:22:33:44:55");return d;}
};
struct Sink : ActionSink {struct Call{std::string verb,payload;};std::vector<Call> calls;unsigned intents=0;bool random=true;
  bool submit(const char* v,const char* p)override{calls.push_back({v,p});return true;}
  bool motionIntent(char (&out)[33])override{if(!random)return false;std::snprintf(out,sizeof(out),"%032x",++intents);return true;}
};
void networking(){Io io;NetworkManager net(io);CHECK(io.calls==0&&net.state()==NetworkManager::State::Off);
  CHECK(net.scan(100));io.result=4;net.tick(200);CHECK(net.state()==NetworkManager::State::Results&&net.scanCount()==3&&!net.scanAt(2).supported);
  CHECK(net.select(0)&&!net.password("short")&&net.password("private_password"));CHECK(net.dns(true,"1.1.1.1","8.8.8.8"));CHECK(!net.dns(true,"999.1.1.1","8.8.8.8"));
  CHECK(net.connect(300));io.linked=true;net.tick(400);CHECK(net.savedCount()==1&&net.state()==NetworkManager::State::Connected);
  const auto reads=io.diagnosticReads;for(unsigned at=401;at<500;++at){net.tick(at);CHECK(net.diagnostics().heap==9500);}CHECK(io.diagnosticReads==reads);net.tick(1400);CHECK(io.diagnosticReads==reads+1);
  CHECK(net.forget(0)&&net.savedCount()==0&&net.state()==NetworkManager::State::Connected);CHECK(!*net.draft().password);
  for(unsigned i=0;i<6;++i){net.disconnect();net.hidden();char name[20];std::snprintf(name,sizeof(name),"Network%u",i);CHECK(net.ssid(name)&&net.password("private_password")&&net.connect(500+i));io.linked=true;net.tick(500+i);}
  CHECK(net.savedCount()==5);bool old=false;for(unsigned i=0;i<5;++i)old=old||!std::strcmp(net.savedSsid(i),"Network0");CHECK(!old);
  CHECK(net.recall(0)&&net.ssid("Different"));CHECK(!*net.draft().password);
  net.webReady(true);net.advertised(true);io.linked=false;net.tick(900);CHECK(net.state()==NetworkManager::State::Failed&&!net.webReady()&&!net.mdns()&&!*net.address()&&!*net.connectedSsid());const auto count=io.calls;net.tick(2000);CHECK(io.calls==count);
  net.hidden();CHECK(net.ssid("Hidden")&&net.password("valid_password")&&net.connect(3000));net.tick(23000);CHECK(net.state()==NetworkManager::State::Failed);
  CHECK(net.connect(24000));io.sdk=3;io.linked=true;io.dhcp=false;net.tick(24100);CHECK(net.state()==NetworkManager::State::Connecting&&!*net.address());net.tick(44100);CHECK(net.state()==NetworkManager::State::Failed&&net.sdkStatus()==3&&std::string(net.message())=="DHCP timed out");
  for(int code:{1,4}){CHECK(net.connect(45000));io.sdk=code;net.tick(45100);CHECK(net.state()==NetworkManager::State::Failed&&net.sdkStatus()==code&&!*net.address());}
}
void failedConnectionCredentialsAndEntry(){
  Io io;NetworkManager net(io);net.hidden();CHECK(net.ssid("FailedSSID")&&net.password("private_password"));
  io.sdk=6;io.reason=1;CHECK(net.connect(0));net.tick(10);CHECK(net.state()==NetworkManager::State::Failed&&std::string(net.message())=="Wrong Wi-Fi password");
  CHECK(net.saveDraft()==0&&net.savedCount()==1&&io.calls==1);net.hidden();CHECK(net.recall(0)&&std::string(net.draft().password)=="private_password");
  io.reason=0;io.sdk=7;CHECK(net.connect(100));net.tick(20100);CHECK(std::string(net.message())=="Association timed out");
  CHECK(net.saveDraft()==0&&net.savedCount()==1); // no re-entry or successful connection required
  CHECK(!mpsm_app::usbUartEntryRefusal("1,USB_UART",false,true,20,20));
  CHECK(mpsm_app::usbUartEntryRefusal("1,LAN_OTA",false,true,20,20));
  CHECK(mpsm_app::usbUartEntryRefusal("1,USB_UART",true,true,20,20));
  CHECK(mpsm_app::usbUartEntryRefusal("1,USB_UART",false,false,20,20));
  CHECK(mpsm_app::usbUartEntryRefusal("1,USB_UART",false,true,36,20));
  CHECK(mpsm_app::usbUartEntryRefusal("1,USB_UART",false,true,std::numeric_limits<float>::quiet_NaN(),20));
}
HttpRequest parse(const std::string& input){HttpRequest r;for(char c:input){r.feed(c);if(r.error||r.complete)break;}return r;}
void http(){const std::string auth="Basic test-credential",csrf="0123456789abcdef0123456789abcdef";
  auto r=parse("GET /api/state HTTP/1.1\r\nHost: mpsm.local\r\nAuthorization: "+auth+"\r\n\r\n");CHECK(r.complete&&httpAdmission(r,auth.c_str(),csrf.c_str(),"192.168.1.42")==200);
  r=parse("GET / HTTP/1.1\r\nHost: evil.example\r\nAuthorization: "+auth+"\r\n\r\n");CHECK(httpAdmission(r,auth.c_str(),csrf.c_str(),"192.168.1.42")==403);
  r=parse("GET / HTTP/1.1\r\nHost: mpsm.local\r\n\r\n");CHECK(httpAdmission(r,auth.c_str(),csrf.c_str(),"192.168.1.42")==401);
  const std::string body="action=hot&value=200",base="POST /api/command HTTP/1.1\r\nHost: mpsm.local\r\nAuthorization: "+auth+"\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: "+std::to_string(body.size())+"\r\n";
  r=parse(base+"\r\n"+body);CHECK(r.complete&&httpAdmission(r,auth.c_str(),csrf.c_str(),"192.168.1.42")==403);
  r=parse(base+"Origin: http://mpsm.local\r\nX-CSRF-Token: "+csrf+"\r\nX-Request-ID: 0123456789abcdef\r\n\r\n"+body);CHECK(r.complete&&httpAdmission(r,auth.c_str(),csrf.c_str(),"192.168.1.42")==200);
  r=parse("POST /api/command HTTP/1.1\r\nHost: mpsm.local\r\nContent-Length: 193\r\n\r\n");CHECK(r.error==413);
  r=parse("POST / HTTP/1.1\r\nHost: mpsm.local\r\nTransfer-Encoding: chunked\r\n\r\n");CHECK(r.error==400);
  r=parse("GET / HTTP/1.1\r\nHost: mpsm.local\r\nHost: mpsm.local\r\n\r\n");CHECK(r.error==400);
  r=parse("GET / HTTP/1.1\r\nHost: mpsm.local\r\nX-Huge: "+std::string(1100,'x')+"\r\n\r\n");CHECK(r.error==431);
}
void api(){Io io;NetworkManager net(io);Sink sink;UiController owner(sink);ApprovedUi display(owner);RemoteApi api(owner,display,net);
  CHECK(owner.ingest("CAPS","1,32767,120,120,120,170,250,100",100));CHECK(owner.ingest("STATE","0,0,0,200,0,30,0,30,40,10,0,7,0",100));
  CHECK(api.command("0000000000000001","action=hot&value=200",100)==202&&sink.calls.size()==1&&sink.calls[0].payload=="E,200");
  CHECK(api.command("0000000000000001","action=hot&value=200",101)==202&&sink.calls.size()==1);
  CHECK(api.command("0000000000000001","action=hot&value=230",102)==409&&sink.calls.size()==1);
  CHECK(owner.ingest("ACK","TEMP",103));
  CHECK(api.command("0000000000000002","action=hot&value=999",104)==400);
  CHECK(api.command("0000000000000003","action=home&axis=A&gcode=G28",104)==400);
  CHECK(api.command("0000000000000004","action=stop",104)==400);
  CHECK(api.command("0000000000000005","action=LOCAL_OTA_UPDATE",104)==501);
  CHECK(api.command("0000000000000006","action=gcode&value=M112",104)==501);
  CHECK(api.command("ffffffffffffffff","action=recover_storage",104)==501); // no remote repair/restore privilege
  CHECK(api.command("0000000000000007","action=hot&value=100&value=200",104)==400);
  CHECK(api.command("0000000000000008","action=jog&axis=X&distance=nan",104)==400);
  net.hidden();CHECK(net.ssid("SecretSSID")&&net.password("private_password"));CHECK(net.connect(100));io.linked=true;net.tick(100);
  char json[2048];CHECK(api.state(json,sizeof(json),104));CHECK(std::strstr(json,"private_password")==nullptr&&std::strstr(json,"SecretSSID"));
  char tiny[32];CHECK(!api.state(tiny,sizeof(tiny),104));
  CHECK(api.command("0000000000000009","action=home&axis=A",4000)==409); // stale sensor/bridge gate
  owner.setUpdating(true);CHECK(api.command("0000000000000010","action=off",105)==409);
}
void nativeWizard(){Io io;NetworkManager net(io);Sink sink;UiController owner(sink);ApprovedUi display(owner,nullptr,&net,"host-user","host-only-password");
  display.input(2,Click,100);display.input(1,Click,100);CHECK(display.page()==NativePage::WifiHome&&io.calls==0);
  display.input(0,Click,100);CHECK(display.page()==NativePage::WifiScan);io.result=4;net.tick(200);display.input(0,NoEvent,200);CHECK(display.page()==NativePage::WifiResults);
  display.input(0,Click,201);display.input(1,Click,202);CHECK(display.page()==NativePage::NameEntry);display.input(0,Click,203);
  for(unsigned i=0;i<8;++i)display.input(0,Click,204+i);
  const auto masked=display.scene(212);CHECK(std::strstr(masked.tiles[5].lines[0],"aaaaaaaa")==nullptr);
  display.input(0,1,220);display.input(0,NoEvent,2220);display.input(0,2,2221);
  display.input(3,NoEvent,2221);const auto keyboard3=display.scene(2221);
  display.input(1,NoEvent,2221);const auto keyboard4=display.scene(2221);
  CHECK(keyboard3.pageKey==keyboard4.pageKey&&keyboard3.tiles[1].same(keyboard4.tiles[1])&&keyboard3.tiles[5].same(keyboard4.tiles[5]));
  display.input(-4,NoEvent,2221); // restore original control selection
  const auto click=[&](int delta,unsigned now){display.input(delta,NoEvent,now);display.input(0,1,now+1);display.input(0,2,now+2);};
  click(6,2222);CHECK(std::strstr(display.scene(2224).tiles[5].lines[0],"aaaaaaaa")!=nullptr&&sink.calls.empty());
  click(0,2225);CHECK(std::strstr(display.scene(2227).tiles[5].lines[0],"aaaaaaaa")==nullptr&&sink.calls.empty());
  display.input(-6,NoEvent,2229);
  click(4,2230);click(1,2240);CHECK(display.page()==NativePage::WifiDraft);
  click(2,2250);CHECK(display.page()==NativePage::WifiConnect);io.linked=true;net.tick(2260);display.input(0,NoEvent,2260);
  CHECK(display.page()==NativePage::WifiReview&&net.savedCount()==1&&sink.calls.empty());
  const auto review=display.scene(2260);CHECK(std::strstr(review.tiles[5].lines[0],"192.168.1.42")&&std::string(review.tiles[1].lines[1])=="Connected");CHECK(std::strstr(review.tiles[2].lines[0],"9500/7000")&&std::strstr(review.tiles[2].lines[1],"00:11:22:33:44:55"));
  display.input(3,Click,2261);net.webReason("Web blocked: low heap");const auto web=display.scene(2261);CHECK(std::strstr(web.tiles[5].lines[0],"low heap")&&std::strstr(web.tiles[5].lines[1],"192.168.1.42"));
  net.suspend();CHECK(net.state()==NetworkManager::State::Off);const auto calls=io.calls;net.tick(3000);CHECK(io.calls==calls);
}
void jobSafety(){Io io;NetworkManager net(io);Sink sink;UiController owner(sink);ApprovedUi display(owner);RemoteApi api(owner,display,net);
  CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",100));CHECK(owner.ingest("STATE","1,35,1800,200,200,60,60,30,40,10,0,7,1",100));
  CHECK(owner.requestJobGuard(100));const std::string first=owner.jobGuard().nonce;
  CHECK(!owner.jobGuardFresh(100));CHECK(owner.ingest("JOB_REKEY",first.c_str(),101));const std::string nonce=owner.jobGuard().nonce;CHECK(first!=nonce);
  CHECK(owner.requestJobGuard(102)&&sink.calls.back().verb=="JOB_BIND");
  auto report=[&](unsigned epoch,unsigned media,unsigned at){const auto payload=std::string(owner.jobGuard().nonce)+","+std::to_string(epoch)+",1,"+std::to_string(media)+",0";CHECK(owner.ingest("JOB_GUARD",payload.c_str(),at));};
  report(3,1,103);CHECK(owner.guardedStopAllowed(103)&&owner.guardedZAllowed(103));
  char json[512];auto ticket=[&](const char* kind,unsigned at){CHECK(api.approval(kind,json,sizeof(json),at)==200);const auto start=std::strstr(json,"\"ticket\":\"")+10;return std::string(start,32);};
  auto stop=ticket("stop",104);auto z=ticket("z",104);
  unsigned id=50;auto cmd=[&](const std::string& body,unsigned at){char value[17];std::snprintf(value,sizeof(value),"%016x",++id);return api.command(value,body.c_str(),at);};
  CHECK(cmd("action=z_step&ticket="+z+"&delta=0.01",105)==409); // warning must be accepted
  CHECK(cmd("action=z_enable&ticket="+z+"&accepted=1",105)==200);
  CHECK(cmd("action=z_step&ticket="+z+"&delta=0.01",106)==202);CHECK(sink.calls.back().verb=="ZSTEP_G");CHECK(owner.ingest("ACK","ZSTEP_G",107));
  CHECK(cmd("action=z_end&ticket="+z,108)==200);const auto moves=sink.calls.size();CHECK(cmd("action=z_step&ticket="+z+"&delta=-0.01",109)==409&&sink.calls.size()==moves); // no undo
  report(4,1,110);CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",111)==409); // same filename replaced without idle telemetry
  stop=ticket("stop",112);CHECK(cmd("action=stop&ticket="+stop+"&confirmed=0",113)==400);
  CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",114)==202);CHECK(sink.calls.back().verb=="PSTOP_G");CHECK(owner.ingest("ACK","PSTOP_G",115));
  CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",116)==409); // one-use confirmed ticket
  report(5,0,120);CHECK(!owner.guardedStopAllowed(120)&&api.approval("stop",json,sizeof(json),120)==409);CHECK(owner.guardedZAllowed(120));
  report(6,1,121);z=ticket("z",122);CHECK(cmd("action=z_enable&ticket="+z+"&accepted=1",122)==200);
  owner.transportUncertain("UNKNOWN");report(6,1,123);CHECK(cmd("action=z_step&ticket="+z+"&delta=0.01",124)==409);
  stop=ticket("stop",125);CHECK(!owner.guardedStopAllowed(1623));report(6,1,1623);CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",1623)==409); // freshness lapse doesn't resurrect approval
  // Lost BOOT, fast MCU reboot: REKEY changes nonce before same epoch telemetry.
  CHECK(owner.ingest("JOB_REKEY",owner.jobGuard().nonce,1624));CHECK(owner.jobGuard().nonce!=nonce);CHECK(!owner.jobGuardFresh(1624));report(1,1,1625);
  CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",1626)==409);
  stop=ticket("stop",1626);api.invalidateApprovals();CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",1627)==409);
  const auto telemetry=[&](unsigned at){CHECK(owner.ingest("STATE","1,35,1800,200,200,60,60,30,40,10,0,7,1",at));report(1,1,at);};
  stop=ticket("stop",1630);for(unsigned at=2630;at<=17630;at+=1000)telemetry(at);
  CHECK(cmd("action=stop&ticket="+stop+"&confirmed=1",17630)==409); // 15-second ticket expired even with continuous fresh state
  telemetry(18000);z=ticket("z",18000);CHECK(cmd("action=z_enable&ticket="+z+"&accepted=1",18000)==200);
  for(unsigned at=19000;at<=79000;at+=1000)telemetry(at);
  CHECK(cmd("action=z_step&ticket="+z+"&delta=0.01",79000)==409); // session never extends itself
  sink.random=false;CHECK(api.approval("z",json,sizeof(json),79000)==503);
  owner.invalidateLink();CHECK(!owner.guardedStopAllowed(79001));
  sink.random=true;CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",80000));CHECK(owner.ingest("STATE","1,35,1800,200,200,60,60,30,40,10,0,7,1",80000));
  CHECK(owner.requestJobGuard(80000));CHECK(owner.ingest("JOB_REKEY",owner.jobGuard().nonce,80001));const std::string interrupted=owner.jobGuard().nonce;
  CHECK(owner.ingest("STATE","1,35,1800,200,200,60,60,30,40,10,0,7,1",82100));CHECK(owner.requestJobGuard(82100)&&sink.calls.back().verb=="JOB_GUARD"&&owner.jobGuard().nonce!=interrupted); // boot during binding recovers through a new query only
}
void nativeJobSafety(){Sink sink;UiController owner(sink);ApprovedUi display(owner);
  CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",100));CHECK(owner.ingest("STATE","1,35,1800,200,200,60,60,30,40,10,0,7,1",100));
  CHECK(owner.requestJobGuard(100));CHECK(owner.ingest("JOB_REKEY",owner.jobGuard().nonce,101));
  const auto report=[&](unsigned epoch,unsigned at){const auto payload=std::string(owner.jobGuard().nonce)+","+std::to_string(epoch)+",1,1,0";CHECK(owner.ingest("JOB_GUARD",payload.c_str(),at));};
  report(3,102);display.input(0,NoEvent,102);display.input(5,Click,103);CHECK(display.page()==NativePage::Confirm);
  display.input(1,Click,104);CHECK(display.page()==NativePage::Baby);display.input(1,NoEvent,105);CHECK(sink.calls.back().verb=="ZSTEP_G");CHECK(owner.ingest("ACK","ZSTEP_G",106));
  const auto moved=sink.calls.size();report(4,107);display.input(0,NoEvent,107);CHECK(display.page()==NativePage::Print&&sink.calls.size()==moved); // exit without replay/undo
  display.input(1,Click,108);CHECK(display.page()==NativePage::Confirm);
  display.input(1,NoEvent,109);display.input(0,1,109);report(5,110);display.input(0,2,111);CHECK(display.page()==NativePage::Print&&sink.calls.size()==moved); // replacement during held Stop acceptance
  display.input(1,Click,112);CHECK(display.page()==NativePage::Confirm);display.input(1,Click,113);CHECK(sink.calls.back().verb=="PSTOP_G"&&sink.calls.back().payload.find(",5")!=std::string::npos);
}
void sharedPreflight(){Io io;NetworkManager net(io);Sink sink;UiController owner(sink);ApprovedUi display(owner);RemoteApi api(owner,display,net);
  CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",100));CHECK(owner.ingest("STATE","0,0,0,30,0,30,0,0,0,0,0,7,0",100));CHECK(owner.ingest("FEATURES","1,3",100));
  CHECK(owner.requestJobGuard(100));CHECK(owner.ingest("JOB_REKEY",owner.jobGuard().nonce,101));CHECK(owner.requestJobGuard(101));const auto guard=std::string(owner.jobGuard().nonce)+",1,0,0,0";CHECK(owner.ingest("JOB_GUARD",guard.c_str(),101));
  CHECK(owner.ingest("FEATURES","1,3",102));CHECK(owner.requestFilesPage(0,102));CHECK(owner.ingest("FILE","0,0,1,example.gco",102));CHECK(owner.ingest("LIST_END","0,1,1",102));
  CHECK(api.command("1000000000000001","action=file&index=0&generation=1",103)==409);CHECK(api.command("1000000000000002","action=prepare_file&index=0&generation=1",103)==202);CHECK(display.printCache().state()==PrintCache::State::Reading);
  CHECK(api.command("1000000000000003","action=prepare_file&index=0&generation=1",103)==409);display.tickWork(104);CHECK(sink.calls.back().verb=="F_READ");
  const auto complete=[&](unsigned now){const std::string data="; UI1_TIME 60\nG1 X1\n";std::string hex;for(unsigned char c:data){const char digits[]="0123456789ABCDEF";hex+=digits[c>>4];hex+=digits[c&15];}const auto payload=std::string(owner.fileChunk().token)+",0,"+std::to_string(data.size())+","+hex;CHECK(owner.ingest("F_DATA",payload.c_str(),now));display.tickWork(now);CHECK(display.printCache().state()==PrintCache::State::Ready);};
  complete(105);char json[1024];CHECK(api.preflight(json,sizeof(json),105)&&std::strstr(json,"\"ready\":true")&&std::strstr(json,"\"seconds\":60.000"));const auto old=std::string(display.printCache().ticket());
  CHECK(api.command("1000000000000004","action=prepare_file&index=0&generation=1",106)==202);display.tickWork(107);complete(108);CHECK(old!=display.printCache().ticket());
  CHECK(api.command("1000000000000005",("action=file&index=0&generation=1&ticket="+old).c_str(),108)==409);
  api.invalidateApprovals();CHECK(api.preflight(json,sizeof(json),109)&&std::strstr(json,"\"ready\":false"));CHECK(api.command("1000000000000006",("action=file&index=0&generation=1&ticket="+std::string(display.printCache().ticket())).c_str(),109)==409);
  CHECK(api.command("1000000000000007","action=prepare_file&index=0&generation=1",110)==202);display.tickWork(111);complete(112);const auto ticket=std::string(display.printCache().ticket());CHECK(api.command("1000000000000008",("action=file&index=0&generation=1&ticket="+ticket).c_str(),113)==202&&sink.calls.back().verb=="PSTART_T");const auto sent=sink.calls.size();CHECK(api.command("1000000000000008",("action=file&index=0&generation=1&ticket="+ticket).c_str(),114)==202&&sink.calls.size()==sent);
}
int main(){failedConnectionCredentialsAndEntry();networking();http();api();nativeWizard();jobSafety();nativeJobSafety();sharedPreflight();std::cout<<"PASS RAM-only Wi-Fi, bounded HTTP/auth, shared owner/cache and token-bound preflight launch, job/binding/confirmation/live-Z, stale/reboot/replacement/expiry/unknown/no-replay gates. No hardware.\n";}
