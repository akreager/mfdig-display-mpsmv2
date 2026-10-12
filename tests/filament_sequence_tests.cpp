#include "app/filament_sequence.hpp"
#include <cstdlib>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>
#define CHECK(x) do { if (!(x)) { std::cerr<<"FAIL "<<__LINE__<<": " #x "\n"; std::exit(1); } } while(false)
using namespace mpsm_ui;
struct Sink : ActionSink {
  struct Sent { std::string verb,payload; };
  std::vector<Sent> sent;
  bool fail=false; unsigned nonce=0;
  bool submit(const char* verb,const char* payload) override { sent.push_back({verb,payload}); return !fail; }
  bool motionIntent(char (&out)[33]) override { std::snprintf(out,sizeof(out),"0123456789abcdef01234567%08x",++nonce); return true; }
};
constexpr const char* idle="0,0,0,200,200,30,0,30,40,10,0,7,0";
constexpr const char* busy="0,0,0,200,200,30,0,30,40,10,0,7,1";
void ready(UiController& ui,unsigned now=100) {
  CHECK(ui.ingest("CAPS","1,32767,120,120,120,170,250,100",now));
  CHECK(ui.ingest("STATE",idle,now)); CHECK(ui.ingest("E_LIMITS","1,25,20",now));
}
void status(UiController& ui,unsigned result,bool lease,unsigned now,float speed=0) {
  char out[100]; const auto& op=ui.extruderSession();
  std::snprintf(out,sizeof(out),"%s,%u,%u,%.3f,%u",op.token,unsigned(op.segment),result,double(speed),unsigned(lease));
  CHECK(ui.ingest("E_STATUS",out,now)); CHECK(ui.ingest("STATE",lease?busy:idle,now));
}
void accepted(UiController& ui,const char* verb,unsigned result,bool lease,unsigned now,float speed=0) {
  CHECK(ui.ingest("ACK",verb,now)); status(ui,result,lease,now,speed);
}
void fullLoadUnload(bool unload) {
  Sink sink; UiController ui(sink); FilamentSequence seq(ui); ready(ui);
  CHECK(seq.start(unload,25,10,100)); CHECK(sink.sent.back().verb=="E_BEGIN");
  const auto count=sink.sent.size(); seq.tick(101); CHECK(sink.sent.size()==count);
  CHECK(ui.ingest("ACK","E_BEGIN",102)); seq.tick(102); CHECK(sink.sent.size()==count); // ACK alone insufficient
  status(ui,Ui1Extruder::Ready,true,103); seq.tick(103);
  CHECK(sink.sent.back().verb=="E_MOVE" && seq.completed()==0);
  const auto first=sink.sent.back().payload;
  CHECK(first.find(unload?",1,-20.000,10.000":",1,20.000,25.000")!=std::string::npos);
  accepted(ui,"E_MOVE",Ui1Extruder::Running,true,104,unload?10:25);
  seq.tick(104); CHECK(seq.completed()==0 && sink.sent.back().payload==first);
  CHECK(!ui.requestApprovedAction("TEMP","E,220",104)); CHECK(!ui.maintenanceAllowed(104));
  status(ui,Ui1Extruder::Done,true,105,unload?10:25); seq.tick(105);
  CHECK(seq.completed()==20 && sink.sent.back().payload.find(unload?",2,-5.000,10.000":",2,5.000,25.000")!=std::string::npos);
  accepted(ui,"E_MOVE",Ui1Extruder::Done,true,106,unload?10:25); seq.tick(106);
  CHECK(seq.completed()==25 && seq.stage()==1);
  CHECK(sink.sent.back().payload.find(unload?",3,-10.000,25.000":",3,10.000,5.000")!=std::string::npos);
  accepted(ui,"E_MOVE",Ui1Extruder::Done,true,107,unload?25:5); seq.tick(107);
  CHECK(seq.completed()==35 && sink.sent.back().verb=="E_END");
  accepted(ui,"E_END",Ui1Extruder::Closed,false,108); seq.tick(108);
  CHECK(seq.phase()==FilamentPhase::Complete && seq.finish(108)); CHECK(!ui.extruderExclusive());
  CHECK(sink.sent.size()==5); // begin, 3 distinct segments, end; no heat/mode commands
}
void cancelAndUncertain() {
  Sink sink; UiController ui(sink); FilamentSequence seq(ui); ready(ui);
  CHECK(seq.start(false,40,20,100)); accepted(ui,"E_BEGIN",Ui1Extruder::Ready,true,101); seq.tick(101);
  CHECK(ui.ingest("ACK","E_MOVE",102)); status(ui,Ui1Extruder::Running,true,102,25);
  seq.cancel(); seq.tick(102); CHECK(sink.sent.back().verb=="E_CANCEL");
  accepted(ui,"E_CANCEL",Ui1Extruder::Cancelling,true,103,25); seq.tick(103);
  CHECK(seq.phase()==FilamentPhase::Cancelling); CHECK(!ui.acknowledgeExtruder(103));
  status(ui,Ui1Extruder::Cancelled,false,104,25); seq.tick(104);
  CHECK(seq.phase()==FilamentPhase::Cancelled && seq.completed()==20 && seq.finish(104));
  CHECK(sink.sent.size()==3);
  ready(ui,200); CHECK(seq.start(false,20,20,200)); accepted(ui,"E_BEGIN",Ui1Extruder::Ready,true,201); seq.tick(201);
  ui.transportUncertain("lost movement ACK"); seq.tick(202); const auto count=sink.sent.size();
  CHECK(seq.phase()==FilamentPhase::Unknown);
  status(ui,Ui1Extruder::Done,true,203,25); seq.tick(203);
  CHECK(seq.phase()==FilamentPhase::Unknown && sink.sent.size()==count); // no auto resume after reconciliation
  seq.cancel(); seq.tick(204); CHECK(sink.sent.back().verb=="E_CANCEL");
  accepted(ui,"E_CANCEL",Ui1Extruder::Cancelled,false,205); seq.tick(205); CHECK(seq.finish(205));
}
void invalidAndForeign() {
  Sink sink; UiController ui(sink); FilamentSequence seq(ui); ready(ui);
  CHECK(!seq.start(false,0,0,100)); CHECK(!seq.start(false,1001,20,100)); CHECK(sink.sent.empty());
  CHECK(ui.ingest("CAPS","1,16383,120,120,120,170,250,100",100)); CHECK(!ui.canBeginExtruder(100));
  ready(ui); CHECK(ui.ingest("STATE","0,0,0,169,200,30,0,30,40,10,0,7,0",100)); CHECK(!ui.canBeginExtruder(100));
  ready(ui); CHECK(seq.start(false,20,20,100));
  CHECK(!ui.ingest("E_STATUS","ffffffffffffffffffffffffffffffff,0,1,0,1",101));
  CHECK(ui.extruderSession().phase==EPhase::Beginning);
  accepted(ui,"E_BEGIN",Ui1Extruder::Ready,true,102); seq.tick(102);
  ui.invalidateLink(); seq.tick(103); CHECK(seq.phase()==FilamentPhase::Unknown);
  const auto count=sink.sent.size(); ready(ui,104); seq.tick(104); CHECK(sink.sent.size()==count);
}
void limitsAlwaysWin(){
  Sink sink;UiController ui(sink);FilamentSequence seq(ui);ready(ui);CHECK(ui.ingest("E_LIMITS","1,2.3456,3",100));
  CHECK(seq.start(false,6,4,100));accepted(ui,"E_BEGIN",Ui1Extruder::Ready,true,101);seq.tick(101);CHECK(sink.sent.back().payload.find(",1,3.000,2.345")!=std::string::npos);
  accepted(ui,"E_MOVE",Ui1Extruder::Done,true,102,2.345f);CHECK(ui.ingest("E_LIMITS","1,1,3",102));seq.tick(102);CHECK(sink.sent.back().payload.find(",2,3.000,1.000")!=std::string::npos);
  accepted(ui,"E_MOVE",Ui1Extruder::Done,true,103,1);seq.tick(103);CHECK(sink.sent.back().payload.find(",3,3.000,1.000")!=std::string::npos); // slow is capped too
  accepted(ui,"E_MOVE",Ui1Extruder::Done,true,104,1);seq.tick(104);CHECK(sink.sent.back().payload.find(",4,1.000,1.000")!=std::string::npos);
  Sink low;UiController blocked(low);ready(blocked);CHECK(blocked.ingest("E_LIMITS","1,0.05,20",100));CHECK(!blocked.canBeginExtruder(100)&&low.sent.empty());
  CHECK(ui.cappedExtruderSpeed(100,6000)==0); // stale limit isn't a 25/100 fallback
  CHECK(!blocked.ingest("E_LIMITS","1,nan,20",101)&&!blocked.extruderLimitsFresh(101));
}
int main() { fullLoadUnload(false); fullLoadUnload(true); cancelAndUncertain(); invalidAndForeign();limitsAlwaysWin(); std::cout<<"PASS completion-correlated capped load/unload, changing/slow/stale firmware ceilings, stage order, cancellation and no replay/resume.\n"; }
