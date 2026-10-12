#include "app/approved_ui.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": " #x "\n";std::exit(1);}}while(false)
using namespace mpsm_ui;
struct Sink : ActionSink {struct Call{std::string verb,payload;};std::vector<Call> calls;unsigned nonce=0;bool fail=false;
  bool submit(const char* v,const char* p)override{calls.push_back({v,p});return !fail;}
  bool motionIntent(char (&out)[33])override{std::snprintf(out,sizeof(out),"%032x",++nonce);return true;}
};
constexpr const char* cold="0,0,0,30,0,30,0,30,40,10,0,7,0";
constexpr const char* motors="1,1,100,100,400,411,300,300,5,25,3000,3000,100,10000";
void ready(UiController& owner,unsigned at=100){CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",at));CHECK(owner.ingest("FEATURES","1,15",at));CHECK(owner.ingest("STATE",cold,at));CHECK(owner.ingest("MOTION_CFG",motors,at));}
void pidStatus(UiController& owner,unsigned result,bool lease,unsigned at,float p=0,float i=0,float d=0){const auto& s=owner.pidSession();char text[141];std::snprintf(text,sizeof(text),"%s,%u,%c,%u,3,%.3f,%.3f,%.3f,%u",s.token,result,s.bed?'B':'E',s.target,double(p),double(i),double(d),unsigned(lease));CHECK(owner.ingest("PID_STATUS",text,at));}
void settings(){Sink sink;UiController owner(sink);ready(owner);CHECK(owner.motorsFresh(100));CHECK(!owner.setMotor(3,450,1,100,false)&&sink.calls.empty());CHECK(!owner.setMotor(7,100,1,100,true)&&sink.calls.empty());CHECK(!owner.setMotor(0,101,2,100,true)&&sink.calls.empty());CHECK(owner.setMotor(0,101,1,100,true)&&sink.calls.back().verb=="MOTOR_SET");CHECK(owner.ingest("ACK","MOTOR_SET",101));
  CHECK(!owner.ingest("MOTION_CFG","1,2,nan,100,400,411,300,300,5,25,3000,3000,100,10000",102)&&!owner.motorsFresh(102));
}
void tuner(){Sink sink;UiController owner(sink);ready(owner);CHECK(owner.ingest("STATE","0,0,0,36,0,30,0,30,40,10,0,7,0",100));CHECK(!owner.canStartPid(100));CHECK(owner.ingest("STATE",cold,100));CHECK(owner.startPid(false,200,100));CHECK(owner.pidExclusive()&&sink.calls.back().verb=="PID_START");
  CHECK(!owner.requestApprovedAction("TEMP_PAIR","200,60",100)&&!owner.maintenanceAllowed(100)&&!owner.requestFilesPage(0,100));
  pidStatus(owner,Ui1Guided::Running,true,101);CHECK(owner.pidSession().phase==PidPhase::Starting);CHECK(owner.ingest("ACK","PID_START",102));CHECK(owner.pidSession().phase==PidPhase::Running);
  CHECK(!owner.ingest("PID_STATUS","ffffffffffffffffffffffffffffffff,3,E,200,8,1,1,1,1",103));
  pidStatus(owner,Ui1Guided::Done,true,104,13,1,60);CHECK(owner.pidSession().phase==PidPhase::Ready);CHECK(!owner.applyPid(104,false));CHECK(owner.applyPid(104,true));
  CHECK(owner.ingest("ACK","PID_APPLY",105));CHECK(owner.pidSession().phase==PidPhase::Applying);pidStatus(owner,Ui1Guided::Closed,false,106,13,1,60);CHECK(owner.pidSession().phase==PidPhase::Applied);pidStatus(owner,Ui1Guided::Closed,false,106,13,1,60);CHECK(owner.pidSession().phase==PidPhase::Applied);CHECK(owner.acknowledgePid(106)&&!owner.pidExclusive());
  CHECK(owner.startPid(true,60,107));CHECK(owner.ingest("ACK","PID_START",108));pidStatus(owner,Ui1Guided::Running,true,108);owner.transportUncertain("lost");const auto count=sink.calls.size();pidStatus(owner,Ui1Guided::Done,true,109,60,10,220);CHECK(owner.pidSession().phase==PidPhase::Unknown&&sink.calls.size()==count&&!owner.applyPid(109,true));CHECK(owner.cancelPid(110));CHECK(owner.ingest("ACK","PID_CANCEL",111));pidStatus(owner,Ui1Guided::Cancelled,false,112);CHECK(owner.acknowledgePid(112));
}
void native(){Sink sink;UiController owner(sink);ApprovedUi ui(owner);ready(owner);ui.input(2,Click,100);ui.input(5,Click,100);CHECK(ui.page()==NativePage::Calibration);ui.input(2,Click,100);ui.input(0,Click,100);CHECK(ui.page()==NativePage::PidSetup);ui.input(1,Click,100);CHECK(ui.page()==NativePage::PidRun&&sink.calls.back().verb=="PID_START");
  CHECK(owner.ingest("ACK","PID_START",101));pidStatus(owner,Ui1Guided::Done,true,102,13,1,60);ui.input(0,Click,103);CHECK(ui.page()==NativePage::Confirm&&ui.selection()==0);const auto count=sink.calls.size();ui.input(0,Click,104);CHECK(sink.calls.size()==count);ui.input(0,Click,105);ui.input(1,Click,106);CHECK(sink.calls.back().verb=="PID_APPLY");CHECK(std::string(ui.scene(106).tiles[1].lines[0])!="Saved");
}
void calStatus(UiController& owner,bool leased,unsigned at){char text[50];std::snprintf(text,sizeof(text),"%s,%u",owner.calibrationSession().token,unsigned(leased));CHECK(owner.ingest("CAL_STATUS",text,at));}
void calState(UiController& owner,unsigned at,float z,bool busy=false,bool heat=true){char text[130];std::snprintf(text,sizeof(text),"0,0,0,200,%u,30,0,0,0,%.3f,0,7,%u",heat?200:0,double(z),unsigned(busy));CHECK(owner.ingest("STATE",text,at));}
void moveStatus(UiController& owner,unsigned result,unsigned at){char text[50];std::snprintf(text,sizeof(text),"%s,%u",owner.motionSession().token,result);CHECK(owner.ingest("MOVE_STATUS",text,at));}
void eStatus(UiController& owner,unsigned result,bool lease,unsigned at){char text[90];const auto& e=owner.extruderSession();std::snprintf(text,sizeof(text),"%s,%u,%u,2.000,%u",e.token,unsigned(e.segment),result,unsigned(lease));CHECK(owner.ingest("E_STATUS",text,at));calState(owner,at,80,lease);}
void calibration(){Sink sink;UiController owner(sink);ready(owner);CHECK(owner.ingest("FEATURES","1,63",100));CHECK(owner.ingest("E_LIMITS","1,2,20",100));
  CHECK(!owner.startCalibration(200,100,false)&&sink.calls.empty());CHECK(owner.startCalibration(200,100,true)&&sink.calls.back().verb=="CAL_BEGIN");
  CHECK(!owner.requestApprovedAction("TEMP","E,210",100)&&!owner.canStartPid(100)&&!owner.maintenanceAllowed(100)&&!owner.requestFilesPage(0,100));
  calStatus(owner,true,101);owner.tick(101);CHECK(sink.calls.back().verb=="CAL_BEGIN");CHECK(owner.ingest("ACK","CAL_BEGIN",102));owner.tick(102);CHECK(sink.calls.back().verb=="CAL_CMD"&&sink.calls.back().payload.find(",TEMP,E,200")!=std::string::npos);
  CHECK(owner.ingest("ACK","TEMP",103));calState(owner,103,0);owner.tick(103);CHECK(owner.calibrationSession().phase==CalibrationPhase::Homing);
  moveStatus(owner,3,104);calState(owner,104,0);owner.tick(104);CHECK(owner.pending());CHECK(owner.calibrationSession().phase==CalibrationPhase::Homing); // terminal status cannot stand in for ACK
  CHECK(owner.ingest("ACK","HOME_T",105));owner.tick(105);CHECK(owner.calibrationSession().phase==CalibrationPhase::Lifting);
  unsigned at=106;
  for(unsigned n=1;n<=16;++n){CHECK(sink.calls.back().payload.find(",MOVE_T,")!=std::string::npos);CHECK(owner.ingest("ACK","MOVE_T",at));moveStatus(owner,3,at);calState(owner,at,float(n*5));owner.tick(at++);}
  CHECK(owner.calibrationSession().phase==CalibrationPhase::Mark&&!owner.motionSession().active);
  CHECK(!owner.beginExtruder(at)&&!owner.requestApprovedAction("HOME","A",at));CHECK(owner.calibrationMark(at));CHECK(owner.ingest("ACK","E_BEGIN",at));eStatus(owner,Ui1Extruder::Ready,true,at);owner.tick(at++);
  for(unsigned n=0;n<5;++n){CHECK(sink.calls.back().payload.find(",20.000,2.000")!=std::string::npos);CHECK(owner.ingest("ACK","E_MOVE",at));eStatus(owner,Ui1Extruder::Done,true,at);owner.tick(at++);}
  CHECK(owner.calibrationSession().completed==100&&sink.calls.back().payload.find(",E_END,")!=std::string::npos);
  CHECK(owner.ingest("ACK","E_END",at));eStatus(owner,Ui1Extruder::Closed,false,at);owner.tick(at++);CHECK(sink.calls.back().payload.find(",TEMP,E,0")!=std::string::npos);
  CHECK(owner.ingest("ACK","TEMP",at));calState(owner,at,80,false,false);owner.tick(at++);CHECK(owner.calibrationSession().phase==CalibrationPhase::Measure);
  CHECK(!owner.calibrationMeasure(NAN,at)&&!owner.calibrationMeasure(120,at)&&!owner.calibrationMeasure(116,at));CHECK(owner.calibrationMeasure(30,at));CHECK(std::fabs(owner.calibrationSession().proposal-456.667f)<.002f);
  CHECK(!owner.calibrationApply(at,false));CHECK(owner.calibrationApply(at,true));CHECK(owner.ingest("ACK","MOTOR_SET",at));owner.tick(at);CHECK(owner.calibrationSession().phase==CalibrationPhase::Applying);
  CHECK(owner.ingest("MOTION_CFG","1,2,100,100,400,456.667,300,300,5,25,3000,3000,100,10000",at));owner.tick(at++);CHECK(owner.calibrationSession().phase==CalibrationPhase::Applied);
  owner.calibrationCancel();owner.tick(at);CHECK(sink.calls.back().verb=="CAL_END");CHECK(owner.ingest("ACK","CAL_END",at));calStatus(owner,false,at);owner.tick(at++);CHECK(owner.finishCalibration(at)&&!owner.calibrationExclusive());
}
void calibrationUncertain(){Sink sink;UiController owner(sink);ready(owner);CHECK(owner.ingest("FEATURES","1,63",100));CHECK(owner.ingest("E_LIMITS","1,25,20",100));CHECK(owner.startCalibration(200,100,true));owner.transportUncertain("lost CAL_BEGIN");CHECK(owner.calibrationSession().unknown);owner.tick(101);CHECK(sink.calls.back().verb=="CAL_END");const auto count=sink.calls.size();CHECK(owner.ingest("ACK","CAL_END",102));calStatus(owner,false,102);owner.tick(102);CHECK(owner.calibrationSession().phase==CalibrationPhase::Failed);for(unsigned n=count;n<sink.calls.size();++n)CHECK(sink.calls[n].verb!="CAL_CMD"&&sink.calls[n].verb!="CAL_BEGIN"&&sink.calls[n].verb!="CAL_END");CHECK(owner.finishCalibration(103));}
void nativeCalibration(){Sink sink;UiController owner(sink);ApprovedUi ui(owner);ready(owner);CHECK(owner.ingest("FEATURES","1,63",100));CHECK(owner.ingest("E_LIMITS","1,25,20",100));ui.input(2,Click,100);ui.input(5,Click,100);ui.input(1,Click,100);CHECK(ui.page()==NativePage::ECalSetup);ui.input(1,Click,100);CHECK(ui.page()==NativePage::Confirm&&ui.selection()==0);CHECK(std::string(ui.scene(100).tiles[5].lines[0]).find("Heat, home")!=std::string::npos);const auto count=sink.calls.size();ui.input(0,Click,101);CHECK(sink.calls.size()==count&&!owner.calibrationExclusive());ui.input(0,Click,102);ui.input(1,Click,103);CHECK(owner.calibrationExclusive()&&ui.page()==NativePage::ECalRun);ui.input(1,Click,104);owner.tick(104);CHECK(sink.calls.back().verb=="CAL_BEGIN");CHECK(owner.ingest("ACK","CAL_BEGIN",105));calStatus(owner,true,105);owner.tick(105);CHECK(sink.calls.back().verb=="CAL_END");CHECK(owner.ingest("ACK","CAL_END",106));calStatus(owner,false,106);owner.tick(106);ui.input(1,Click,107);CHECK(ui.page()==NativePage::ECalSetup&&!owner.calibrationExclusive());}
int main(){settings();tuner();native();calibration();calibrationUncertain();nativeCalibration();std::cout<<"PASS real settings/PID and causal E0 workflow, shared ownership, capped segments, measurement/revision/ACK/readback, heater cleanup and unknown-outcome discard. No physical tuning.\n";}
