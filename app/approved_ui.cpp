#include "approved_ui.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace mpsm_ui {
namespace {
bool active(const Model& m) { return m.state == PrintState::Printing || m.state == PrintState::Paused; }
const char* const axes[] = {"X","Y","Z","E"};
constexpr const char* titles[] = {"MPSM","Prepare","Move Axes","Home Axes","Move","Step Size",
  "Filament Controls","Preheat","Settings","Appearance","Print","Live Z Tuning",
  "Temperature Target","Cooling","Print Rate","Start Print","Firmware Info","Maintenance","Confirm Changes",
  "Filament Settings","Active Filament","Bed Leveling","Screw Tramming",
  "Load/Unload Filament","Filament Loading","Length","Length Increment","Filament Operation",
  "Active Filament","Select Filament","Preheat Settings","Preset Target","Text Entry",
  "Wi-Fi Setup","Scanning","Scan Results","Connection Details","Connecting","Saved Networks","Review Connection","DNS Settings","Web Login","Profile Storage","Selected File","Preview",
  "Calibration","Motor Settings","Motor Value","PID Tuning","PID Setup","PID Target","PID Status",
  "E0 Calibration","Guide Target","E0 Guide Status","Remaining Distance","Measurement","E0 Proposal"};
int bounded(int value, int delta, int minimum, int maximum) {
  return int(std::max<std::int64_t>(minimum,std::min<std::int64_t>(maximum,std::int64_t(value)+delta)));
}
void text(SceneTile& tile, const char* label, Icon icon, bool enabled = true) {
  tile.icon = icon; tile.label(label); if (!enabled) tile.style = TileStyle::Disabled;
}
}
void ApprovedUi::open(NativePage page) { if(page!=NativePage::NameEntry)entry_.hide();page_ = page; selected_ = 0; }
bool ApprovedUi::prepareRemoteFile(std::uint32_t index,std::uint32_t generation,std::uint32_t now){
  const auto& m=owner_.model();
  if(page_==NativePage::Files||page_==NativePage::FileReview||page_==NativePage::Preview||cache_.state()==PrintCache::State::Reading||!profileEditing()||!owner_.jobGuardFresh(now)||!owner_.linkFresh(now)||m.state!=PrintState::Idle||m.moving||!m.filesComplete||!m.fileGenerationValid||m.fileGeneration!=generation||!m.featuresValid||!(m.features&Ui1Features::FileRead)||!(m.features&Ui1Features::TaggedLaunch))return false;
  for(unsigned i=0;i<m.fileCount;++i){const auto& file=m.files[i];if(file.index==index&&file.generation==generation&&!file.directory&&Ui1Features::gcodeName(file.name)){if(!cache_.begin(file,now))return false;remotePreflight_=true;remotePreflightAt_=now;remotePreflightRevision_=owner_.jobRevision();std::strcpy(remotePreflightToken_,cache_.selectionToken());return true;}}return false;
}
bool ApprovedUi::remotePreflightValid(std::uint32_t now)const{return remotePreflight_&&!std::strcmp(remotePreflightToken_,cache_.selectionToken())&&std::uint32_t(now-remotePreflightAt_)<180000&&owner_.jobGuardFresh(now)&&owner_.jobRevision()==remotePreflightRevision_&&owner_.linkFresh(now)&&owner_.model().state==PrintState::Idle&&owner_.model().fileGenerationValid&&owner_.model().fileGeneration==cache_.file().generation;}
bool ApprovedUi::launchRemoteFile(std::uint32_t index,std::uint32_t generation,const char* ticket,std::uint32_t now){
  if(!remotePreflightValid(now)||page_==NativePage::Files||page_==NativePage::FileReview||page_==NativePage::Preview||!ticket||!Ui1Extruder::token(ticket)||cache_.state()!=PrintCache::State::Ready||cache_.file().index!=index||cache_.file().generation!=generation||std::strcmp(cache_.ticket(),ticket))return false;
  const bool sent=cache_.launch(now);if(sent)remotePreflight_=false;return sent;
}
bool ApprovedUi::profileEditing() const { return !owner_.settingsWaiting()&&!owner_.updating()&&!owner_.pending()&&!owner_.calibrationExclusive()&&!owner_.motionSession().active&&!owner_.pidExclusive()&&!owner_.extruderExclusive()&&!active(owner_.model()); }
bool ApprovedUi::storageSafe(std::uint32_t now)const{return profileEditing()&&owner_.linkFresh(now)&&owner_.model().state==PrintState::Idle&&!owner_.model().moving;}
void ApprovedUi::saveResult(bool success,std::uint32_t now) {
  if(success){saved_=true;savedAt_=now;ramOnly_=false;owner_.setStatusText("Saved");}
  else {saved_=false;owner_.setStatusText("Save failed; preserve storage and retry explicitly");}
}
void ApprovedUi::entryResult(RotaryEntry::Event event,std::uint32_t now) {
  if(event==RotaryEntry::Event::None)return;
  if(entryTarget_!=EntryTarget::Profile){
    if(event==RotaryEntry::Event::Done){bool ok=false;
      if(network_){const auto& draft=network_->draft();
        if(entryTarget_==EntryTarget::Ssid)ok=network_->ssid(entry_.value());
        else if(entryTarget_==EntryTarget::Password)ok=network_->password(entry_.value());
        else if(entryTarget_==EntryTarget::Dns1)ok=network_->dns(true,entry_.value(),*draft.dns2?draft.dns2:"8.8.8.8");
        else ok=network_->dns(true,*draft.dns1?draft.dns1:"1.1.1.1",entry_.value());
      }
      if(!ok){entry_.invalid();selected_=0;return;}
    }
    open(entryReturn_);return;
  }
  if(event==RotaryEntry::Event::Done){
    const bool same=profileEditing()&&library_.revision()==entryRevision_;
    if(!same||!(renameEntry_?library_.rename(entryId_,entry_.value()):library_.create(entry_.value()))){entry_.invalid();selected_=0;return;}
    ramOnly_=true;
    if(storage())saveResult(library_.saveAll(*store_),now);
  }
  open(NativePage::ProfileManager);
}
void ApprovedUi::networkEntry(EntryTarget target,const char* value,unsigned maximum,NativePage back){
  if(!entry_.begin(value,maximum,target==EntryTarget::Password))return;
  entryTarget_=target;entryReturn_=back;open(NativePage::NameEntry);
}
void ApprovedUi::observe() {
  const auto& m = owner_.model();
  const bool printing = active(m)||owner_.jobGuard().stopping;
  if(observedGuardRevision_!=owner_.jobRevision()){
    observedGuardRevision_=owner_.jobRevision();
    ++epoch_;
    if(page_==NativePage::Baby||(page_==NativePage::Confirm&&(accept_==Accept::Baby||accept_==Accept::Stop)))open(printing?NativePage::Print:NativePage::Main);
  }
  if(network_){
    if(page_==NativePage::WifiScan&&network_->state()!=NetworkManager::State::Scanning)open(network_->state()==NetworkManager::State::Results?NativePage::WifiResults:NativePage::WifiHome);
    if(page_==NativePage::WifiConnect&&network_->state()!=NetworkManager::State::Connecting)open(network_->state()==NetworkManager::State::Connected?NativePage::WifiReview:NativePage::WifiDraft);
  }
  if (printing != observedActive_) {
    if(printing)owner_.calibrationCancel();
    if (filament_.active()) filament_.cancel();
    observedActive_ = printing; ++epoch_;
    if(printing&&page_==NativePage::NameEntry)suspendedEntry_=true;
    if(!printing&&suspendedEntry_){open(NativePage::NameEntry);selected_=entry_.selection();suspendedEntry_=false;}
    else open(printing ? NativePage::Print : NativePage::Main);
    observedJob_[0] = 0; babyDelta_ = 0;
  }
  if (printing && m.jobValid && std::strcmp(observedJob_,m.jobName)) {
    if (observedJob_[0]) ++epoch_;
    std::snprintf(observedJob_,sizeof(observedJob_),"%s",m.jobName);
  }
  selected_ = std::min(selected_,count()-1);
}
unsigned ApprovedUi::count() const {
  switch (page_) {
    case NativePage::Main: return 3;
    case NativePage::Prepare: return 4;
    case NativePage::Move: return 5;
    case NativePage::Home: return 6;
    case NativePage::Filament: return 5;
    case NativePage::Preheat: return 5;
    case NativePage::Settings: return 8;
    case NativePage::Appearance: return 3;
    case NativePage::Print: return 9;
    case NativePage::Files: return 6+owner_.model().fileCount;
    case NativePage::Maintenance: return 4;
    case NativePage::ProfileStorage:return 5;
    case NativePage::FileReview:return 4;
    case NativePage::Calibration:return 4;
    case NativePage::Motors:return 15;
    case NativePage::PidMenu:return 3;
    case NativePage::PidSetup:return 4;
    case NativePage::PidRun:return 3;
    case NativePage::ECalSetup:case NativePage::ECalRun:case NativePage::ECalMeasureMenu:case NativePage::ECalResult:return 3;
    case NativePage::Confirm: return 2;
    case NativePage::Info: return 3;
    case NativePage::FilamentSettings: return 5;
    case NativePage::ActiveFilament: return 4;
    case NativePage::Leveling: return 4;
    case NativePage::Tram: return 6;
    case NativePage::LoadMenu: return 3;
    case NativePage::LoadingSettings: return 7;
    case NativePage::ProfileManager: return 7;
    case NativePage::ProfileSelect: return library_.count()+1;
    case NativePage::ProfilePreheat: return 4;
    case NativePage::NameEntry: return entry_.phase()==RotaryEntry::Phase::Launcher?entry_.launcherCount():entry_.phase()==RotaryEntry::Phase::Controls?entry_.controlsCount():entry_.phase()==RotaryEntry::Phase::Confirm?2:1;
    case NativePage::WifiHome:return 5;
    case NativePage::WifiResults:return network_?network_->scanCount()+1:1;
    case NativePage::WifiDraft:return savedNetwork_>=0?6:5;
    case NativePage::WifiSaved:return network_?network_->savedCount()+1:1;
    case NativePage::WifiReview:return 5;
    case NativePage::WifiDns:return 4;
    case NativePage::WebAccess:return 3;
    default: return 1;
  }
}
bool ApprovedUi::send(const char* verb, const char* payload, std::uint32_t now, bool accepted) {
  return owner_.requestApprovedAction(verb,payload,now,accepted);
}
void ApprovedUi::prompt(Accept action) {
  confirmReturn_ = page_; confirmSelection_ = selected_; accept_ = action;
  confirmedEpoch_=epoch_;libraryConfirm_=library_.revision();profileConfirm_=library_.activeId();std::copy(library_.active().lengths,library_.active().lengths+4,loadingConfirm_);open(NativePage::Confirm);
  if(action==Accept::Stop||action==Accept::Baby){std::strcpy(guardConfirm_,owner_.jobGuard().nonce);guardEpoch_=owner_.jobGuard().epoch;}
  if((action==Accept::RecoverStorage||action==Accept::RestoreProfiles)&&store_)storageConfirm_=store_->recovery();
  if(action==Accept::PidApply)std::strcpy(pidConfirm_,owner_.pidSession().token);
  if(action==Accept::ECalStart)eCalConfirmTarget_=eCalTarget_;
  if(action==Accept::ECalApply)std::strcpy(eCalConfirm_,owner_.calibrationSession().token);
  if(action==Accept::SettingsSave)motorRevision_=owner_.model().motorRevision;
}
void ApprovedUi::back(std::uint32_t now) {
  switch (page_) {
    case NativePage::Main: case NativePage::Print: return;
    case NativePage::Prepare: case NativePage::Settings: open(NativePage::Main); return;
    case NativePage::Move: open(NativePage::Prepare); return;
    case NativePage::Home: open(homeReturn_); return;
    case NativePage::Filament: open(NativePage::Prepare); selected_ = 1; return;
    case NativePage::Preheat: open(NativePage::Filament); selected_ = 1; return;
    case NativePage::FilamentSettings: open(filamentReturn_); return;
    case NativePage::ActiveFilament: open(NativePage::FilamentSettings); return;
    case NativePage::ProfileManager: open(NativePage::FilamentSettings);return;
    case NativePage::ProfileSelect: open(NativePage::ProfileManager);return;
    case NativePage::ProfilePreheat: open(NativePage::FilamentSettings);selected_=1;return;
    case NativePage::ProfileTemperature: open(NativePage::ProfilePreheat);selected_=profileHeaterBed_?1:0;return;
    case NativePage::NameEntry: entryResult(entry_.back(),now);if(page_==NativePage::NameEntry)selected_=entry_.selection();return;
    case NativePage::WifiHome:open(NativePage::Settings);selected_=1;return;
    case NativePage::WifiScan:case NativePage::WifiConnect:if(network_)network_->disconnect();open(NativePage::WifiHome);return;
    case NativePage::WifiResults:case NativePage::WifiDraft:case NativePage::WifiSaved:case NativePage::WifiReview:open(NativePage::WifiHome);return;
    case NativePage::WifiDns:case NativePage::WebAccess:open(NativePage::WifiReview);return;
    case NativePage::Leveling: open(NativePage::Prepare); selected_ = 2; return;
    case NativePage::Tram: open(NativePage::Leveling); selected_ = 1; return;
    case NativePage::LoadMenu: open(NativePage::Filament); selected_=3; return;
    case NativePage::LoadingSettings: open(NativePage::FilamentSettings); selected_=2; return;
    case NativePage::LoadingLength: open(NativePage::LoadingSettings); selected_=lengthIndex_; return;
    case NativePage::LoadingStep: open(NativePage::LoadingLength); return;
    case NativePage::FilamentRun:
      if (filament_.active() || owner_.extruderExclusive()) filament_.cancel();
      // Navigation does not release an uncertain command owner. It does keep
      // deliberate offline recovery reachable from the root after releasing hold.
      open(NativePage::LoadMenu);
      return;
    case NativePage::Appearance: open(NativePage::Settings); selected_ = 2; return;
    case NativePage::Info: open(NativePage::Settings); selected_ = 3; return;
    case NativePage::Maintenance: open(NativePage::Settings); selected_ = 4; return;
    case NativePage::ProfileStorage:open(NativePage::Maintenance);selected_=2;return;
    case NativePage::FileReview:cache_.cancel();open(NativePage::Files);return;
    case NativePage::Preview:open(previewReturn_);return;
    case NativePage::Calibration:open(NativePage::Settings);selected_=5;return;
    case NativePage::Motors:open(NativePage::Calibration);return;
    case NativePage::MotorEdit:open(NativePage::Motors);selected_=motorField_;return;
    case NativePage::PidMenu:open(NativePage::Calibration);selected_=2;return;
    case NativePage::PidSetup:open(NativePage::PidMenu);return;
    case NativePage::PidTarget:open(NativePage::PidSetup);return;
    case NativePage::PidRun:
      if(owner_.pidExclusive()){if(owner_.acknowledgePid(now))open(NativePage::PidMenu);else if(!owner_.pending()){const auto phase=owner_.pidSession().phase;if(phase==PidPhase::Ready||phase==PidPhase::Applied||phase==PidPhase::Complete)owner_.closePid(now);else owner_.cancelPid(now);}}
      else open(NativePage::PidMenu);
      return;
    case NativePage::ECalSetup:open(NativePage::Calibration);selected_=1;return;
    case NativePage::ECalTarget:open(NativePage::ECalSetup);return;
    case NativePage::ECalMeasure:open(NativePage::ECalMeasureMenu);return;
    case NativePage::ECalMeasureMenu:case NativePage::ECalResult:case NativePage::ECalRun:
      if(owner_.finishCalibration(now))open(NativePage::ECalSetup);
      else{owner_.calibrationCancel();open(NativePage::ECalRun);}return;
    case NativePage::Files: open(NativePage::Main); return;
    case NativePage::Axis: open(axis_ == 3 ? NativePage::Filament : NativePage::Move); selected_ = axis_ == 3 ? 2 : axis_+1; return;
    case NativePage::Step: open(NativePage::Axis); return;
    case NativePage::Confirm: page_ = confirmReturn_; selected_ = confirmSelection_; accept_ = Accept::None; return;
    case NativePage::Baby: open(NativePage::Print); selected_ = 5; return;
    case NativePage::Temperature: case NativePage::Fan: case NativePage::Rate:
      page_ = returnPage_; selected_ = returnSelection_; return;
  }
  (void)now;
}
void ApprovedUi::describe(unsigned index, SceneTile& tile, std::uint32_t now) const {
  char payload[32]{}, label[100]{};
  const auto& m = owner_.model();
  const bool fresh = owner_.linkFresh(now) && !owner_.updating();
  const auto& profile=library_.active();
  switch (page_) {
    case NativePage::Main:
      text(tile,index == 0 ? "Start Print" : index == 1 ? "Prepare" : "Settings",index == 0 ? Icon::Folder : index == 1 ? Icon::Move : Icon::Settings); break;
    case NativePage::Prepare:
      text(tile,index == 0 ? "Move Axes" : index == 1 ? "Filament Controls" : index == 2 ? "Bed Leveling" : "Back",index == 0 ? Icon::Move : index == 1 ? Icon::Filament : index == 2 ? Icon::Bed : Icon::Back); break;
    case NativePage::Move:
      if (index == 0) text(tile,"Home Axes",Icon::Home);
      else if (index < 4) {
        std::snprintf(payload,sizeof(payload),"%s,0.1",axes[index-1]);
        bool allowed = owner_.actionAllowed("JOG",payload,now);
        std::snprintf(payload,sizeof(payload),"%s,-0.1",axes[index-1]);
        text(tile,axes[index-1],Icon::Move,allowed || owner_.actionAllowed("JOG",payload,now));
      } else text(tile,"Back",Icon::Back);
      break;
    case NativePage::Home:
      if (index < 4) {
        std::snprintf(label,sizeof(label),"Home %s",index ? axes[index-1] : "All");
        text(tile,label,Icon::Home,owner_.actionAllowed("HOME",index ? axes[index-1] : "A",now));
      } else text(tile,index == 4 ? "Force relative home override" : "Back",index == 4 ? Icon::Lock : Icon::Back,index != 4);
      break;
    case NativePage::Filament:
      text(tile,index == 0 ? "Filament Settings" : index == 1 ? "Preheat" : index == 2 ? "Extruder Control" : index == 3 ? "Load/Unload Filament" : "Back",
            index == 4 ? Icon::Back : index == 1 ? Icon::Heat : Icon::Filament); break;
    case NativePage::Preheat:
      if (index == 0) {
        std::snprintf(label,sizeof(label),"Preheat %s %u/%u C",profile.name,unsigned(profile.hot),unsigned(profile.bed));
        std::snprintf(payload,sizeof(payload),"%u,%u",unsigned(profile.hot),unsigned(profile.bed));
        text(tile,label,Icon::Heat,owner_.actionAllowed("TEMP_PAIR",payload,now));
      } else text(tile,index == 1 ? "Heaters Off" : index == 2 ? "Nozzle Target" : index == 3 ? "Bed Target" : "Back",index == 4 ? Icon::Back : Icon::Heat,
          index == 4 || (index == 1 ? owner_.actionAllowed("TEMP_PAIR","0,0",now) : owner_.actionAllowed("TEMP",index == 2 ? "E,0" : "B,0",now)));
      break;
    case NativePage::Settings:
      text(tile,index==0?"Filament Settings":index==1?"Wi-Fi Setup":index==2?"Appearance":index==3?"Firmware Info":index==4?"Maintenance":index==5?"Calibration":index==6?"Save Settings":"Back",
           index==0?Icon::Filament:index==1?Icon::Wifi:index==2?Icon::Theme:index==3?Icon::Info:index==4?Icon::Lock:index==5?Icon::Settings:index==6?Icon::Save:Icon::Back,index==6?owner_.canSaveSettings(now):index!=1||(network_&&!owner_.updating()));break;
    case NativePage::Appearance:text(tile,index==0?(theme_==Theme::Dark?"Theme: Dark":"Theme: Light"):index==1?"Save Appearance":"Back",index==0?Icon::Theme:index==1?Icon::Save:Icon::Back,index!=1||(storage()&&storageSafe(now)));break;
    case NativePage::Print:
      if (index == 0) text(tile,m.state == PrintState::Paused ? "Resume Print" : "Pause Print",Icon::Print,owner_.actionAllowed(m.state == PrintState::Paused ? "RESUME" : "PAUSE","",now));
      else if (index == 1) text(tile,"Stop Print",Icon::Trash,(m.capabilities&Ui1Controls::JobGuard)?owner_.guardedStopAllowed(now):owner_.actionAllowed("PSTOP","",now));
      else if (index == 2) text(tile,"Preview",Icon::None,cache_.active(now)&&cache_.selected().previewValid);
      else if (index == 3) text(tile,"Print Rate",Icon::Print,owner_.actionAllowed("FEED","100",now) &&
        (!(m.capabilities & Ui1Controls::Rates) || owner_.ratesFresh(now)));
      else if (index == 4) text(tile,"Flow Rate",Icon::Filament,owner_.actionAllowed("FLOW","100",now) && owner_.ratesFresh(now));
      else if (index == 5) text(tile,"Babystepping",Icon::Offset,(m.capabilities&Ui1Controls::JobGuard)?owner_.guardedZAllowed(now):owner_.actionAllowed("BABYSTEP","Z,0.01",now));
      else if (index == 6 || index == 7) text(tile,index == 6 ? "Nozzle Target" : "Bed Target",Icon::Heat,owner_.actionAllowed("TEMP",index == 6 ? "E,0" : "B,0",now));
      else text(tile,"Cooling",Icon::Fan,owner_.actionAllowed("FAN","0,0",now));
      break;
    case NativePage::Maintenance:
      text(tile,index==0?"Display UART Update":index==1?"Display OTA Update":index==2?"Profile Storage":"Back",index==3?Icon::Back:Icon::Chip,index==3||(index==2?store_&&!owner_.updating():owner_.maintenanceAllowed(now)));break;
    case NativePage::ProfileStorage:
      if(index==0){static const char* const status[]={"Not supported","Storage ready","Blank; no saved profiles","Verified unfinished commit","Unknown data preserved","Storage read failed","Wrong flash size","Outcome unknown; recheck"};
        text(tile,store_?status[unsigned(store_->recovery().state)]:status[0],Icon::Info,false);
      }else text(tile,index==1?"Recheck Storage":index==2?"Recover Commit":index==3?"Restore Saved Profiles":"Back",index==4?Icon::Back:Icon::Save,
        index==4||(store_&&(index==1?profileEditing():storageSafe(now)&&(index==2?store_->recovery().state==FilamentStore::State::Prepared:storage()&&!store_->empty()))));
      break;
    case NativePage::FileReview:
      text(tile,index==0?"Start Print":index==1?"Preview":index==2?"Refresh Metadata":"Back",index==1?Icon::None:index==3?Icon::Back:Icon::File,
        index==3||(index==0?cache_.launchAllowed(now):index==1?cache_.state()==PrintCache::State::Ready&&cache_.selected().previewValid:owner_.linkFresh(now)&&!owner_.pending()&&!owner_.model().moving&&owner_.model().state==PrintState::Idle));break;
    case NativePage::Preview:text(tile,"Back",Icon::Back);break;
    case NativePage::Calibration:
      text(tile,index==0?"Motor Settings":index==1?(owner_.calibrationExclusive()?"E0 Guide Status":"Guided E0 Calibration"):index==2?(owner_.pidExclusive()?"PID Status":"PID Tuning"):"Back",index==3?Icon::Back:Icon::Settings,index==3||(index==1&&owner_.calibrationExclusive())||(index==2&&owner_.pidExclusive())||(m.featuresValid&&(m.features&(index==0?Ui1Guided::MotionSettings:index==1?Ui1Guided::CalibrationOwner:Ui1Guided::PidTune))));break;
    case NativePage::ECalSetup:
      std::snprintf(label,sizeof(label),"Nozzle Target %u C",eCalTarget_);text(tile,index==0?label:index==1?"Start Guide":"Back",index==1?Icon::Move:index==2?Icon::Back:Icon::Heat,index==2||(index==0&&!owner_.calibrationExclusive())||(index==1&&owner_.canStartCalibration(eCalTarget_,now)));break;
    case NativePage::ECalTarget:std::snprintf(label,sizeof(label),"%u C / click Back",eCalTarget_);text(tile,label,Icon::Heat);break;
    case NativePage::ECalRun:{const auto phase=owner_.calibrationSession().phase;const bool mark=phase==CalibrationPhase::Mark,measure=phase==CalibrationPhase::Measure,proposal=phase==CalibrationPhase::Proposal;
      text(tile,index==0?(mark?"Marked 120mm / Extrude":measure?"Enter Measurement":proposal?"Review Proposal":"Waiting for Completion"):index==1?"Cancel Guide":"Back / Finish",index==0?Icon::Filament:Icon::Back,index!=0||mark||measure||proposal);break;}
    case NativePage::ECalMeasure:std::snprintf(label,sizeof(label),"%.2f mm remaining\nClick Calculate",double(eCalRemaining_)/100);text(tile,label,Icon::Filament);break;
    case NativePage::ECalMeasureMenu:text(tile,index==0?"Calculate":index==1?"Edit Measurement":"Cancel Guide",index==2?Icon::Back:Icon::Filament);break;
    case NativePage::ECalResult:
      text(tile,index==0?"Apply E Steps (unsaved)":index==1?"Edit Measurement":"Cancel / Finish",index==0?Icon::Save:Icon::Back,index!=0||owner_.calibrationSession().phase==CalibrationPhase::Proposal);break;
    case NativePage::Motors:
      if(index<12){static const char* const groups[]={"Steps/mm","Max mm/s","Accel mm/s2"};if(owner_.motorsFresh(now))std::snprintf(label,sizeof(label),"%s %s\n%.3f",axes[index%4],groups[index/4],double(m.motors[index]));else std::snprintf(label,sizeof(label),"%s %s\nActual unknown",axes[index%4],groups[index/4]);text(tile,label,Icon::Settings,owner_.motorsFresh(now)&&storageSafe(now));}
      else if(index==12){if(owner_.homeOffsetFresh(now))std::snprintf(label,sizeof(label),"Z Print-zero\n+%.3f mm physical",double(m.motors[12]));else std::snprintf(label,sizeof(label),"Z Print-zero\nActual unsupported / unknown");text(tile,label,Icon::Offset,owner_.homeOffsetEditable(now));}
      else text(tile,index==13?"Refresh Actual Values":"Back",index==13?Icon::Info:Icon::Back,index==14||!owner_.pending());
      break;
    case NativePage::MotorEdit:std::snprintf(label,sizeof(label),"%s %.3f\nClick: apply (unsaved)",motorField_==12?"Z Print-zero +mm":axes[motorField_%4],double(motorDraft_));text(tile,label,Icon::Settings,owner_.motorsFresh(now)&&storageSafe(now)&&motorRevision_==m.motorRevision&&(motorField_!=12||owner_.homeOffsetEditable(now)));break;
    case NativePage::PidMenu:text(tile,index==0?"Hotend PID":index==1?"Bed PID":"Back",index==2?Icon::Back:Icon::Heat);break;
    case NativePage::PidSetup:
      if(index==0){std::snprintf(label,sizeof(label),"Target %u C",pidTarget_);text(tile,label,Icon::Heat);}
      else text(tile,index==1?"Start Tuning":index==2?"Cool Down":"Back",index==3?Icon::Back:Icon::Heat,index==3||(index==1?owner_.canStartPid(now):owner_.actionAllowed("TEMP_PAIR","0,0",now)));
      break;
    case NativePage::PidTarget:std::snprintf(label,sizeof(label),"Target %u C\nClick to return",pidTarget_);text(tile,label,Icon::Heat);break;
    case NativePage::PidRun:text(tile,index==0?"Apply Measured PID":index==1?"Abort / Discard":"Back / Finish",index==0?Icon::Save:Icon::Back,index==2||(!owner_.pending()&&(index!=0||owner_.pidSession().phase==PidPhase::Ready)));break;
    case NativePage::Confirm:
      text(tile,index == 0 ? "Cancel" : accept_ == Accept::Stop ? "Confirm Stop" : (accept_ == Accept::Baby||accept_==Accept::ECalStart) ? "Accept risk" : "Confirm Changes",index == 0 ? Icon::Back : Icon::Lock,index == 0 || (confirmedEpoch_ == epoch_&&
        (accept_!=Accept::SettingsSave||(owner_.canSaveSettings(now)&&motorRevision_==m.motorRevision))&&
        ((accept_!=Accept::RecoverStorage&&accept_!=Accept::RestoreProfiles)||(store_&&storageSafe(now)&&store_->recovery().inspection==storageConfirm_.inspection&&library_.revision()==libraryConfirm_))));break;
    case NativePage::Files:
      if (index < 3) text(tile,index == 0 ? "Refresh" : index == 1 ? "Previous page" : "Next page",Icon::Folder,
        fresh && !owner_.pending() && (index == 0 || (m.filesComplete && (index == 1 ? m.filePage > 0 : (std::uint64_t(m.filePage)+1)*FilePageSize < m.fileTotal))));
      else if (index < 3u+m.fileCount) {
        const auto& file = m.files[index-3];
        std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file.index),static_cast<unsigned long>(file.generation));
        text(tile,file.name,file.directory ? Icon::Folder : Icon::File,owner_.actionAllowed("PSTART",payload,now));
      } else text(tile,index == 3u+m.fileCount ? "Parent" : index == 4u+m.fileCount ? "Root" : "Back",Icon::Back,
        index == 5u+m.fileCount || owner_.actionAllowed("CD",index == 3u+m.fileCount ? "UP" : "ROOT",now));
      break;
    case NativePage::Info:
      if (index == 0) text(tile,FirmwareRevision,Icon::Chip,false);
      else text(tile,index == 1 ? "Refresh Marlin Info" : "Back",index == 1 ? Icon::Info : Icon::Back,
                index == 2 || (fresh && (m.capabilities & RevisionCap) && !owner_.pending()));
      break;
    case NativePage::Axis:
      std::snprintf(label,sizeof(label),"%s %+.2f mm\nStep %.1f mm",axes[axis_],double(axis_ == 3 ? m.position[3]-eOrigin_ : m.position[axis_]),double(stepTenths_[axis_])/10);
      text(tile,label,Icon::Move,fresh); break;
    case NativePage::Step: std::snprintf(label,sizeof(label),"Increment %.1f mm\nClick to return",double(stepTenths_[axis_])/10); text(tile,label,Icon::Settings); break;
    case NativePage::Temperature: std::snprintf(label,sizeof(label),"%s %d C\nClick to set",heater_ ? "Bed" : "Nozzle",target_); text(tile,label,Icon::Heat,fresh); break;
    case NativePage::Fan: std::snprintf(label,sizeof(label),"Request %d%%\nEffective %u%%",fan_,unsigned(m.fanTarget[1])); text(tile,label,Icon::Fan,fresh && m.fanValid[1]); break;
    case NativePage::Rate: std::snprintf(label,sizeof(label),"%s Rate %d%%\nClick to set",flowEditing_ ? "Flow" : "Print",rate_); text(tile,label,flowEditing_ ? Icon::Filament : Icon::Print,fresh); break;
    case NativePage::Baby: std::snprintf(label,sizeof(label),"Z %+.2f mm\nClick to finish",double(babyDelta_)); text(tile,label,Icon::Offset,fresh); break;
    case NativePage::FilamentSettings:
      text(tile,index == 0 ? "Active Filament" : index == 1 ? "Preheat Settings" : index == 2 ? "Filament Loading" : index == 3 ? "Linear Advance" : "Back",index == 4 ? Icon::Back : Icon::Filament,index==4||(index!=3&&profileEditing()));break;
    case NativePage::ActiveFilament:
      if(index<library_.count()){const auto& r=library_.at(index);std::snprintf(label,sizeof(label),"%s %u/%u C%s",r.name,unsigned(r.hot),unsigned(r.bed),library_.activeId()==r.id?" Active":"");text(tile,label,Icon::Filament,profileEditing());}
      else text(tile,"Back",Icon::Back);
      break;
    case NativePage::Leveling:
      text(tile,index == 0 ? "Home Axes" : index == 1 ? "Screw Tramming" : index == 2 ? "Auto Bed Leveling" : "Back",index == 0 ? Icon::Home : index == 1 ? Icon::Bed : index == 2 ? Icon::Probe : Icon::Back,index != 2 && (index != 1 || (m.capabilities & TramCap))); break;
    case NativePage::Tram:
      if(index==0)text(tile,"Home All Axes",Icon::Home,owner_.actionAllowed("HOME","A",now));
      else if (index < 5) {
        static const char* const corners[] = {"Front Left","Front Right","Rear Right","Rear Left"};
        std::snprintf(payload,sizeof(payload),"%u",index-1);
        text(tile,corners[index-1],Icon::Bed,owner_.actionAllowed("TRAM",payload,now));
      } else text(tile,"Back",Icon::Back);
      break;
    case NativePage::LoadMenu:
      text(tile,index==0?(owner_.extruderExclusive()?"Operation Status":"Load Filament"):index==1?"Unload Filament":"Back",index==2?Icon::Back:Icon::Filament,
           index==2 || (index==0 && owner_.extruderExclusive()) || owner_.canBeginExtruder(now)); break;
    case NativePage::LoadingSettings:
      if (index<4) {
        static const char* const names[]={"Fast Load","Slow Load","Slow Unload","Fast Unload"};
        std::snprintf(label,sizeof(label),"%s %.1f mm",names[index],double(profile.lengths[index])/10);
        text(tile,label,Icon::Filament,profileEditing());
      } else text(tile,index==4?"Save to active profile":index==5?(storage()?"Save to all profiles":"Copy RAM to all"):"Back",index==6?Icon::Back:Icon::Save,index==6||(profileEditing()&&(index==5||storage())));
      break;
    case NativePage::LoadingLength:
      std::snprintf(label,sizeof(label),"Length %.1f mm\nClick: RAM setting",double(lengthDraft_)/10); text(tile,label,Icon::Filament); break;
    case NativePage::LoadingStep:
      std::snprintf(label,sizeof(label),"Increment %.1f mm\nClick to return",double(lengthStep_)/10); text(tile,label,Icon::Settings); break;
    case NativePage::FilamentRun:
      text(tile,filament_.active()?"Cancel Sequence":owner_.extruderExclusive()?"Release / Finish":"Back",Icon::Back); break;
    case NativePage::ProfileManager:
      text(tile,index==0?"Select Filament":index==1?"Create Filament":index==2?"Rename Filament":index==3?"Delete Filament":index==4?"Reset Profiles":index==5?"Save Library":"Back",index==6?Icon::Back:index==3?Icon::Trash:Icon::Filament,index==6||(profileEditing()&&(index!=1||library_.count()<5)&&(index!=3||library_.count()>1)&&(index!=5||storage())));break;
    case NativePage::ProfileSelect:
      if(index<library_.count()){const auto& r=library_.at(index);std::snprintf(label,sizeof(label),"%s %u/%u C%s",r.name,unsigned(r.hot),unsigned(r.bed),r.id==library_.activeId()?" Active":"");text(tile,label,Icon::Filament,profileEditing());}else text(tile,"Back",Icon::Back);
      break;
    case NativePage::ProfilePreheat:
      if(index<2){std::snprintf(label,sizeof(label),"%s %d C",index?"Bed":"Nozzle",index?preheatBed_:preheatHot_);text(tile,label,Icon::Heat,profileEditing());}
      else text(tile,index==2?(storage()?"Save Settings":"Apply (unsaved)"):"Back",index==3?Icon::Back:Icon::Save,index==3||profileEditing());
      break;
    case NativePage::ProfileTemperature:
      std::snprintf(label,sizeof(label),"%s %d C\nClick: set draft",profileHeaterBed_?"Bed":"Nozzle",profileHeaterBed_?preheatBed_:preheatHot_);text(tile,label,Icon::Heat,profileEditing());break;
    case NativePage::NameEntry:
      if(entry_.phase()==RotaryEntry::Phase::Launcher)text(tile,index==0?"Edit field":index==1?"Done":entry_.password()&&index==2?(entry_.revealed()?"Hide Password":"Show Password"):"Cancel",index==0?Icon::Keyboard:index==2&&entry_.password()?Icon::Lock:Icon::Back,index!=1||*entry_.value());
      else if(entry_.phase()==RotaryEntry::Phase::Confirm)text(tile,index==0?"Cancel":"Confirm Changes",Icon::Back);
      else text(tile,entry_.control(index),Icon::None);
      break;
    case NativePage::WifiHome:text(tile,index==0?"Scan Networks":index==1?"Hidden SSID":index==2?"Saved Networks":index==3?"Review Connection":"Back",index==4?Icon::Back:Icon::Wifi,index==4||network_);break;
    case NativePage::WifiScan:case NativePage::WifiConnect:text(tile,"Cancel",Icon::Back);break;
    case NativePage::WifiResults:
      if(network_&&index<network_->scanCount()){const auto& row=network_->scanAt(index);std::snprintf(label,sizeof(label),"%s\n%d dBm %s",row.ssid,row.rssi,row.open?"Open":"Secured");text(tile,label,Icon::Wifi,row.supported);}
      else text(tile,"Back",Icon::Back);
      break;
    case NativePage::WifiDraft:
      if(!network_)break;
      if(index==0){std::snprintf(label,sizeof(label),"SSID: %s",network_->draft().ssid);text(tile,label,Icon::Keyboard);}
      else if(index==1)text(tile,network_->draft().open?"Open network":"Password: ********",Icon::Keyboard,!network_->draft().open);
      else if(index==3)text(tile,"Save Network (RAM)",Icon::Save,network_->canSave());
      else text(tile,index==2?"Connect":index==4&&savedNetwork_>=0?"Delete Saved Network":"Back",index==2?Icon::Network:Icon::Back);
      break;
    case NativePage::WifiSaved:if(network_&&index<network_->savedCount())text(tile,network_->savedSsid(index),Icon::Wifi);else text(tile,"Back",Icon::Back);break;
    case NativePage::WifiReview:
      if(index==0&&network_){const auto d=network_->diagnostics();std::snprintf(label,sizeof(label),"SDK %d E%d heap %lu/%lu\nMAC %s",network_->sdkStatus(),network_->eventCode(),static_cast<unsigned long>(d.heap),static_cast<unsigned long>(d.largestBlock),*d.mac?d.mac:"unavailable");text(tile,label,Icon::Network,false);}
      else text(tile,index==0?"Offline":index==1?"Disconnect":index==2?"DNS Settings":index==3?"Web Access":"Back",index==4?Icon::Back:Icon::Network,index!=0);
      break;
    case NativePage::WifiDns:
      if(!network_)break;
      if(index==0)text(tile,network_->draft().manualDns?"DNS: Manual":"DNS: Automatic",Icon::Network);
      else if(index==1||index==2){std::snprintf(label,sizeof(label),"DNS%u: %s",index,index==1?network_->draft().dns1:network_->draft().dns2);text(tile,label,Icon::Keyboard);}
      else text(tile,"Back",Icon::Back);
      break;
    case NativePage::WebAccess:if(index<2)text(tile,index==0?(webUser_?webUser_:"Not configured"):(webPassword_?webPassword_:"Not configured"),Icon::None,false);else text(tile,"Back",Icon::Back);break;
  }
}
void ApprovedUi::activate(std::uint32_t now) {
  // Finishing a live control must remain reachable on link/fault loss.
  if (page_ == NativePage::Axis || page_ == NativePage::Step || page_ == NativePage::Baby) { back(now); return; }
  SceneTile tile; describe(selected_,tile,now);
  if (tile.style == TileStyle::Disabled) return;
  char payload[40]{};
  const auto& m = owner_.model();
  const auto& profile=library_.active();
  switch (page_) {
    case NativePage::Main:
      if (selected_ == 0) { open(NativePage::Files); owner_.requestFilesPage(0,now); }
      else {open(selected_ == 1 ? NativePage::Prepare : NativePage::Settings);if(page_==NativePage::Settings)owner_.requestMotorConfig(now);}
      return;
    case NativePage::Prepare:
      if (selected_ < 3) open(selected_ == 0 ? NativePage::Move : selected_ == 1 ? NativePage::Filament : NativePage::Leveling); else back(now); return;
    case NativePage::Move:
      if (selected_ == 0) { homeReturn_ = NativePage::Move; open(NativePage::Home); }
      else if (selected_ < 4) { axis_ = selected_-1; open(NativePage::Axis); }
      else back(now);
      return;
    case NativePage::Home:
      if (selected_ < 4) send("HOME",selected_ ? axes[selected_-1] : "A",now); else back(now); return;
    case NativePage::Filament:
      if (selected_ == 0) { filamentReturn_ = page_; open(NativePage::FilamentSettings); }
      else if (selected_ == 1) open(NativePage::Preheat);
      else if (selected_ == 2) { axis_ = 3; eOrigin_ = m.position[3]; open(NativePage::Axis); }
      else if (selected_ == 3) open(NativePage::LoadMenu);
      else back(now);
      return;
    case NativePage::Preheat:
      if (selected_ < 2) {
        std::snprintf(payload,sizeof(payload),"%u,%u",selected_?0:unsigned(profile.hot),selected_?0:unsigned(profile.bed));
        send("TEMP_PAIR",payload,now);
      } else if (selected_ == 2 || selected_ == 3) {
        returnPage_ = page_; returnSelection_ = selected_; heater_ = selected_-2;
        target_ = int(heater_ ? m.bedTarget : m.hotTarget); open(NativePage::Temperature);
      } else back(now);
      return;
    case NativePage::Settings:
      if (selected_ == 0) { filamentReturn_ = page_; open(NativePage::FilamentSettings); }
      else if(selected_==1&&network_)open(NativePage::WifiHome);
      else if (selected_ == 2) open(NativePage::Appearance);
      else if (selected_ == 3) open(NativePage::Info);
      else if (selected_ == 4) open(NativePage::Maintenance);
      else if(selected_==5)open(NativePage::Calibration);
      else if(selected_==6)prompt(Accept::SettingsSave);
      else back(now);
      return;
    case NativePage::Appearance:if(selected_==0)theme_=theme_==Theme::Dark?Theme::Light:Theme::Dark;else if(selected_==1&&store_){const bool dirtyProfiles=ramOnly_;saveResult(Appearance::save(*store_,theme_==Theme::Dark),now);ramOnly_=dirtyProfiles;}else back(now);return;
    case NativePage::Print:
      if (selected_ == 0) send(m.state == PrintState::Paused ? "RESUME" : "PAUSE","",now);
      else if (selected_ == 1) prompt(Accept::Stop);
      else if(selected_==2){previewReturn_=NativePage::Print;open(NativePage::Preview);}
      else if (selected_ == 3 || selected_ == 4) {
        returnPage_ = page_; returnSelection_ = selected_; flowEditing_ = selected_ == 4;
        rate_ = bounded(m.ratesValid ? (flowEditing_ ? m.flowPercent : m.feedPercent) : 100,0,10,flowEditing_ ? 200 : 300);
        owner_.requestRates(now); open(NativePage::Rate);
      }
      else if (selected_ == 5) prompt(Accept::Baby);
      else if (selected_ >= 6) {
        returnPage_ = page_; returnSelection_ = selected_;
        if (selected_ < 8) { heater_ = selected_-6; target_ = int(heater_ ? m.bedTarget : m.hotTarget); open(NativePage::Temperature); }
        else { fan_ = m.fanValid[0] ? m.fanTarget[0] : 0; owner_.open(Screen::Fans,now); open(NativePage::Fan); }
      }
      return;
    case NativePage::Confirm: {
      const auto action = accept_;
      if (!selected_) { back(now); return; }
      if (confirmedEpoch_ != epoch_) { back(now); return; }
      back(now);
      if (action == Accept::Stop){if(m.capabilities&Ui1Controls::JobGuard)owner_.guardedStop(guardConfirm_,guardEpoch_,true,now);else send("PSTOP","",now,true);}
      else if(action==Accept::Baby){const bool strong=m.capabilities&Ui1Controls::JobGuard;
        if(strong?owner_.guardedZAllowed(now)&&guardEpoch_==owner_.jobGuard().epoch&&!std::strcmp(guardConfirm_,owner_.jobGuard().nonce):owner_.actionAllowed("BABYSTEP","Z,0.01",now))open(NativePage::Baby);}
      else if (action == Accept::Uart || action == Accept::Ota) send(action == Accept::Uart ? "LOCAL_UART_UPDATE" : "LOCAL_OTA_UPDATE","",now,true);
      else if(action==Accept::MotorApply){if(storageSafe(now)&&owner_.motorsFresh(now)&&owner_.model().motorRevision==motorRevision_&&owner_.setMotor(motorField_,motorDraft_,motorRevision_,now,true)){open(NativePage::Motors);selected_=motorField_;}}
      else if(action==Accept::SettingsSave){saved_=false;owner_.saveSettings(motorRevision_,now,true);}
      else if(action==Accept::PidApply){if(!std::strcmp(pidConfirm_,owner_.pidSession().token))owner_.applyPid(now,true);}
      else if(action==Accept::ECalStart){if(eCalTarget_==eCalConfirmTarget_&&owner_.startCalibration(eCalConfirmTarget_,now,true)){eCalRemaining_=2000;open(NativePage::ECalRun);}}
      else if(action==Accept::ECalApply){if(!std::strcmp(eCalConfirm_,owner_.calibrationSession().token)&&owner_.calibrationApply(now,true))open(NativePage::ECalRun);}
      else if(action==Accept::RecoverStorage||action==Accept::RestoreProfiles){
        saved_=false;
        if(!store_||!storageSafe(now)||library_.revision()!=libraryConfirm_||library_.activeId()!=profileConfirm_||store_->recovery().inspection!=storageConfirm_.inspection){owner_.setStatusText("Storage/library changed; review again");return;}
        if(action==Accept::RecoverStorage){const bool ok=store_->recoverPrepared(storageConfirm_);owner_.setStatusText(ok?"Commit recovered; restore saved profiles explicitly":"Recovery refused or uncertain; recheck, no replay");}
        else {const bool ok=restoreFilaments();owner_.setStatusText(ok?"Saved profiles restored; RAM edits replaced":"Restore failed; RAM edits preserved");}
      }
      else if(profileEditing()&&library_.revision()==libraryConfirm_&&library_.activeId()==profileConfirm_){
        bool changed=false;
        if(action==Accept::DeleteProfile)changed=library_.remove(profileConfirm_);
        else if(action==Accept::ResetProfiles){library_.reset();changed=true;}
        else if(action==Accept::LoadingAll)changed=library_.loadingAll(loadingConfirm_,libraryConfirm_);
        if(changed)ramOnly_=true;
        if((changed||action==Accept::SaveLibrary)&&storage())saveResult(library_.saveAll(*store_),now);
      }
      return;
    }
    case NativePage::Maintenance:if(selected_<2)prompt(selected_==0?Accept::Uart:Accept::Ota);else if(selected_==2)open(NativePage::ProfileStorage);else back(now);return;
    case NativePage::ProfileStorage:
      if(selected_==1&&store_){saved_=false;store_->recheck();owner_.setStatusText("Storage rechecked read-only; RAM profiles unchanged");}
      else if(selected_==2)prompt(Accept::RecoverStorage);
      else if(selected_==3)prompt(Accept::RestoreProfiles);
      else if(selected_==4)back(now);
      return;
    case NativePage::FileReview:
      if(selected_==0)cache_.launch(now);
      else if(selected_==1){previewReturn_=NativePage::FileReview;open(NativePage::Preview);}
      else if(selected_==2)cache_.begin(cache_.file(),now);
      else back(now);
      return;
    case NativePage::Preview:back(now);return;
    case NativePage::Calibration:
      if(selected_==0){owner_.requestMotorConfig(now);open(NativePage::Motors);}
      else if(selected_==1){if(owner_.calibrationExclusive())open(NativePage::ECalRun);else{eCalTarget_=profile.hot?profile.hot:200;owner_.requestMotorConfig(now);open(NativePage::ECalSetup);}}
      else if(selected_==2)open(owner_.pidExclusive()?NativePage::PidRun:NativePage::PidMenu);
      else back(now);
      return;
    case NativePage::Motors:
      if(selected_<13){motorField_=selected_;motorDraft_=m.motors[selected_];motorRevision_=m.motorRevision;open(NativePage::MotorEdit);}
      else if(selected_==13)owner_.requestMotorConfig(now);else back(now);
      return;
    case NativePage::MotorEdit:prompt(Accept::MotorApply);return;
    case NativePage::PidMenu:if(selected_<2){pidBed_=selected_==1;pidTarget_=pidBed_?profile.bed:profile.hot;open(NativePage::PidSetup);}else back(now);return;
    case NativePage::PidSetup:
      if(selected_==0)open(NativePage::PidTarget);
      else if(selected_==1){if(owner_.startPid(pidBed_,pidTarget_,now))open(NativePage::PidRun);}
      else if(selected_==2)send("TEMP_PAIR","0,0",now);else back(now);
      return;
    case NativePage::PidTarget:back(now);return;
    case NativePage::PidRun:if(selected_==0)prompt(Accept::PidApply);else if(selected_==1)owner_.cancelPid(now);else back(now);return;
    case NativePage::ECalSetup:if(selected_==0)open(NativePage::ECalTarget);else if(selected_==1)prompt(Accept::ECalStart);else back(now);return;
    case NativePage::ECalTarget:back(now);return;
    case NativePage::ECalRun:
      if(selected_==0){const auto phase=owner_.calibrationSession().phase;if(phase==CalibrationPhase::Mark)owner_.calibrationMark(now);else if(phase==CalibrationPhase::Measure)open(NativePage::ECalMeasure);else if(phase==CalibrationPhase::Proposal)open(NativePage::ECalResult);}
      else if(selected_==1)owner_.calibrationCancel();else back(now);
      return;
    case NativePage::ECalMeasure:if(owner_.calibrationMeasure(float(eCalRemaining_)/100,now))open(NativePage::ECalResult);else owner_.setStatusText("Invalid or stale measurement; edit / cancel");return;
    case NativePage::ECalMeasureMenu:if(selected_==0){if(owner_.calibrationMeasure(float(eCalRemaining_)/100,now))open(NativePage::ECalResult);}else if(selected_==1)open(NativePage::ECalMeasure);else back(now);return;
    case NativePage::ECalResult:if(selected_==0)prompt(Accept::ECalApply);else if(selected_==1)open(NativePage::ECalMeasure);else back(now);return;
    case NativePage::Axis: case NativePage::Step: case NativePage::Baby: back(now); return;
    case NativePage::Temperature:
      std::snprintf(payload,sizeof(payload),"%s,%d",heater_ ? "B" : "E",target_);
      if (send("TEMP",payload,now)) back(now);
      return;
    case NativePage::Rate: std::snprintf(payload,sizeof(payload),"%d",rate_); if (send(flowEditing_ ? "FLOW" : "FEED",payload,now)) back(now); return;
    case NativePage::Fan: std::snprintf(payload,sizeof(payload),"0,%d",fan_); if (send("FAN",payload,now)) back(now); return;
    case NativePage::Files:
      if (selected_ < 3) {
        owner_.requestFilesPage(selected_ == 1 ? m.filePage-1 : selected_ == 2 ? m.filePage+1 : m.filePage,now);
      } else if (selected_ < 3u+m.fileCount) {
        const auto& file = m.files[selected_-3];
        std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file.index),static_cast<unsigned long>(file.generation));
        if(file.directory)send("PSTART",payload,now);else if(cache_.begin(file,now))open(NativePage::FileReview);
      } else if (selected_ < 5u+m.fileCount) send("CD",selected_ == 3u+m.fileCount ? "UP" : "ROOT",now);
      else back(now);
      return;
    case NativePage::Info: if (selected_ == 1) owner_.requestMotionInfo(now); else back(now); return;
    case NativePage::FilamentSettings:
      if (selected_==0) open(NativePage::ProfileManager);
      else if(selected_==1){preheatHot_=profile.hot;preheatBed_=profile.bed;open(NativePage::ProfilePreheat);}
      else if (selected_==2) open(NativePage::LoadingSettings);
      else back(now);
      return;
    case NativePage::ActiveFilament:
      if(selected_<library_.count()){library_.select(library_.at(selected_).id);ramOnly_=true;if(storage())saveResult(library_.saveActive(*store_),now);}
      back(now); return;
    case NativePage::Leveling:
      if (selected_ == 0) { homeReturn_ = page_; open(NativePage::Home); }
      else if (selected_ == 1) open(NativePage::Tram);
      else back(now);
      return;
    case NativePage::Tram: if(selected_==0)send("HOME","A",now);else if (selected_ < 5) { std::snprintf(payload,sizeof(payload),"%u",selected_-1); send("TRAM",payload,now); } else back(now); return;
    case NativePage::LoadMenu:
      if (selected_==0 && owner_.extruderExclusive()) open(NativePage::FilamentRun);
      else if (selected_<2) {
        const bool unload=selected_==1;
        const unsigned first=unload?2:0;
        filament_.start(unload,float(profile.lengths[first])/10,float(profile.lengths[first+1])/10,now);
        open(NativePage::FilamentRun);
      } else back(now);
      return;
    case NativePage::LoadingSettings:
      if(selected_<4){lengthIndex_=selected_;lengthDraft_=profile.lengths[lengthIndex_];open(NativePage::LoadingLength);}
      else if(selected_==4&&storage())saveResult(library_.saveActive(*store_),now);
      else if(selected_==5)prompt(Accept::LoadingAll);
      else back(now);
      return;
    case NativePage::LoadingLength: library_.loading(profile.id,lengthIndex_,unsigned(lengthDraft_));ramOnly_=true;back(now);return;
    case NativePage::LoadingStep: back(now); return;
    case NativePage::FilamentRun:
      if (filament_.active()) filament_.cancel();
      else if (!owner_.extruderExclusive() || filament_.finish(now)) open(NativePage::LoadMenu);
      else filament_.cancel();
      return;
    case NativePage::ProfileManager:
      if(selected_==0)open(NativePage::ProfileSelect);
      else if(selected_==1||selected_==2){entryTarget_=EntryTarget::Profile;renameEntry_=selected_==2;entryId_=profile.id;entryRevision_=library_.revision();entry_.begin(renameEntry_?profile.name:"",7);open(NativePage::NameEntry);}
      else if(selected_==3)prompt(Accept::DeleteProfile);
      else if(selected_==4)prompt(Accept::ResetProfiles);
      else if(selected_==5)prompt(Accept::SaveLibrary);
      else back(now);
      return;
    case NativePage::ProfileSelect:
      if(selected_<library_.count()){library_.select(library_.at(selected_).id);ramOnly_=true;if(storage())saveResult(library_.saveActive(*store_),now);open(NativePage::ProfileManager);}
      else back(now);
      return;
    case NativePage::ProfilePreheat:
      if(selected_<2){profileHeaterBed_=selected_==1;open(NativePage::ProfileTemperature);}
      else if(selected_==2){FilamentLibrary draft=library_;draft.preheat(profile.id,unsigned(preheatHot_),unsigned(preheatBed_));
        if(storage()){const bool ok=draft.saveActive(*store_);if(ok)library_=draft;saveResult(ok,now);}else{library_=draft;ramOnly_=true;}}
      else back(now);
      return;
    case NativePage::ProfileTemperature: back(now);return;
    case NativePage::NameEntry:
      {const auto event=entry_.click();entryResult(event,now);if(page_==NativePage::NameEntry)selected_=entry_.selection();}
      return;
    case NativePage::WifiHome:
      if(!network_)return;
      if(selected_==0){if(network_->scan(now))open(NativePage::WifiScan);}
      else if(selected_==1){network_->hidden();savedNetwork_=-1;open(NativePage::WifiDraft);}
      else if(selected_==2)open(NativePage::WifiSaved);
      else if(selected_==3)open(NativePage::WifiReview);
      else back(now);
      return;
    case NativePage::WifiResults:if(network_&&selected_<network_->scanCount()){if(network_->select(selected_)){savedNetwork_=-1;open(NativePage::WifiDraft);}}else back(now);return;
    case NativePage::WifiDraft:
      if(!network_)return;
      if(selected_==0)networkEntry(EntryTarget::Ssid,network_->draft().ssid,32,NativePage::WifiDraft);
      else if(selected_==1)networkEntry(EntryTarget::Password,network_->draft().password,63,NativePage::WifiDraft);
      else if(selected_==2){if(network_->connect(now))open(NativePage::WifiConnect);}
      else if(selected_==3){const int slot=network_->saveDraft();if(slot>=0)savedNetwork_=slot;}
      else if(selected_==4&&savedNetwork_>=0){network_->forget(unsigned(savedNetwork_));savedNetwork_=-1;open(NativePage::WifiDraft);}
      else back(now);
      return;
    case NativePage::WifiSaved:if(network_&&selected_<network_->savedCount()){savedNetwork_=int(selected_);network_->recall(selected_);open(NativePage::WifiDraft);}else back(now);return;
    case NativePage::WifiReview:if(selected_==1&&network_){network_->disconnect();open(NativePage::WifiHome);}else if(selected_==2)open(NativePage::WifiDns);else if(selected_==3)open(NativePage::WebAccess);else back(now);return;
    case NativePage::WifiDns:
      if(!network_)return;
      if(selected_==0)network_->dns(!network_->draft().manualDns,"1.1.1.1","8.8.8.8");
      else if(selected_<3)networkEntry(selected_==1?EntryTarget::Dns1:EntryTarget::Dns2,selected_==1?network_->draft().dns1:network_->draft().dns2,15,NativePage::WifiDns);
      else back(now);
      return;
    case NativePage::WifiScan:case NativePage::WifiConnect:case NativePage::WebAccess:back(now);return;
  }
}
void ApprovedUi::input(int delta, std::uint8_t buttons, std::uint32_t now) {
  observe();
  if (owner_.updating()) return;
  // Driver's legacy 1.5s hold is not the approved 2s scoped hold. Reuse its
  // debounced Pressed/Released events, leaving 8/12s recovery in the parent.
  if (buttons & 1u) {
    buttonHeld_ = true; holdHandled_ = false; pressedAt_ = now;
    pressedPage_ = page_; pressedSelection_ = selected_; pressedEpoch_ = epoch_;
    pressedLibrary_=library_.revision();
    pressedPaused_ = owner_.model().state == PrintState::Paused;
    pressedGeneration_ = page_ == NativePage::Files && selected_ >= 3 && selected_ < 3u+owner_.model().fileCount
      ? owner_.model().fileGeneration : 0;
    SceneTile control; describe(selected_,control,now);
    pressedEnabled_ = control.style != TileStyle::Disabled || page_ == NativePage::Axis || page_ == NativePage::Step || page_ == NativePage::Baby;
    scopedHold_ = page_ == NativePage::Axis || page_ == NativePage::Step || page_ == NativePage::Baby ||
      page_ == NativePage::Temperature || page_ == NativePage::Rate || page_ == NativePage::Fan ||
       page_ == NativePage::LoadingLength || page_ == NativePage::LoadingStep || page_ == NativePage::FilamentRun || page_==NativePage::NameEntry || page_==NativePage::ProfileTemperature || page_==NativePage::ECalMeasure || page_==NativePage::ECalTarget;
  }
  const bool heldTwoSeconds = buttonHeld_ && !holdHandled_ && std::uint32_t(now-pressedAt_) >= 2000;
  if (buttons & 2u) {
    // Synthesize from debounced release, because the legacy driver suppresses
    // Click after 1.5s. A 1.8s press is still a short press in the approved UI.
    const bool sameContext = pressedPage_ == page_ && pressedSelection_ == selected_ && pressedEpoch_ == epoch_ && pressedLibrary_==library_.revision() &&
      (!pressedGeneration_ || pressedGeneration_ == owner_.model().fileGeneration) &&
      (page_ != NativePage::Print || selected_ != 0 || pressedPaused_ == (owner_.model().state == PrintState::Paused));
    const bool shortRelease = buttonHeld_ && !holdHandled_ && !heldTwoSeconds && pressedEnabled_ && sameContext;
    buttons = std::uint8_t(buttons & ~Click);
    if (shortRelease) buttons = std::uint8_t(buttons | Click);
    buttonHeld_ = false;
  }
  if (heldTwoSeconds) {
    holdHandled_ = true;
    if (page_ == NativePage::Axis) open(NativePage::Step);
    else if (page_==NativePage::LoadingLength) open(NativePage::LoadingStep);
    else if(page_==NativePage::NameEntry&&entry_.phase()==RotaryEntry::Phase::Characters){entry_.hold();selected_=0;}
    else if(page_==NativePage::ECalMeasure)open(NativePage::ECalMeasureMenu);
    else back(now);
    return;
  }
  if (buttonHeld_ && !holdHandled_) delta = 0;
  char payload[40];
  if (page_ == NativePage::Axis && delta) {
    // One bounded motion per event. Extra detents are dropped while awaiting
    // feedback; never queue/replay relative moves or silently split them on ACK.
    const float distance = float(delta > 0 ? 1 : -1)*stepTenths_[axis_]/10;
    if ((axis_ == 2 && std::fabs(distance) > 5) || std::fabs(distance) > 20) return;
    std::snprintf(payload,sizeof(payload),"%s,%.2f",axes[axis_],double(distance)); send("JOG",payload,now);
  } else if (page_ == NativePage::Step && delta) {
    // Scoped increment editing never moves equipment. Process bounded detents.
    const unsigned n = unsigned(std::min<std::int64_t>(200,std::llabs(std::int64_t(delta))));
    for (unsigned i = 0; i < n; ++i)
      stepTenths_[axis_] = std::max(1,std::min(200,stepTenths_[axis_]+(delta > 0 ? (stepTenths_[axis_] >= 10 ? 10 : 1) : (stepTenths_[axis_] > 10 ? -10 : -1))));
  } else if (page_ == NativePage::Temperature) target_ = bounded(target_,delta,0,int(heater_ ? std::min(100.f,owner_.model().maxBed) : std::min(260.f,owner_.model().maxHotend)));
  else if(page_==NativePage::MotorEdit){const float minimum=motorField_==12?0.f:motorField_<4?(motorField_==3?20.f:1.f):motorField_<8?.1f:1.f;const float maximum=motorField_==12?10.f:motorField_<4?20000.f:owner_.model().motors[motorField_];motorDraft_=std::max(minimum,std::min(maximum,motorDraft_+float(delta)*(motorField_==12?.01f:motorField_<8?.1f:1.f)));}
  else if(page_==NativePage::PidTarget)pidTarget_=unsigned(bounded(int(pidTarget_),delta,1,int(pidBed_?std::min(100.f,owner_.model().maxBed):std::min(260.f,owner_.model().maxHotend))));
  else if(page_==NativePage::ECalTarget)eCalTarget_=unsigned(bounded(int(eCalTarget_),delta,int(owner_.model().minExtrude),int(std::min(260.f,owner_.model().maxHotend))));
  else if(page_==NativePage::ECalMeasure)eCalRemaining_=bounded(eCalRemaining_,delta,0,12000);
  else if(page_==NativePage::ProfileTemperature){int& draft=profileHeaterBed_?preheatBed_:preheatHot_;draft=bounded(draft,delta,0,profileHeaterBed_?100:260);}
  else if(page_==NativePage::NameEntry){entry_.turn(delta);selected_=entry_.selection();}
  else if (page_==NativePage::LoadingLength) lengthDraft_=bounded(lengthDraft_,int(std::max<std::int64_t>(-10000,std::min<std::int64_t>(10000,std::int64_t(delta)*lengthStep_))),0,10000);
  else if (page_==NativePage::LoadingStep && delta) {
    const unsigned n=unsigned(std::min<std::int64_t>(200,std::llabs(std::int64_t(delta))));
    for (unsigned i=0;i<n;++i) lengthStep_=std::max(1,std::min(200,lengthStep_+(delta>0?(lengthStep_>=10?10:1):(lengthStep_>10?-10:-1))));
  }
  else if (page_ == NativePage::Rate) rate_ = bounded(rate_,delta,10,flowEditing_ ? 200 : 300);
  else if (page_ == NativePage::Fan) fan_ = bounded(fan_,delta,0,100);
  else if (page_ == NativePage::Baby && delta) {
    const float distance = delta > 0 ? 0.01f : -0.01f;
    if (std::fabs(babyDelta_+distance) > 2.001f) return;
    std::snprintf(payload,sizeof(payload),"Z,%.2f",double(distance));
    const bool sent=owner_.model().capabilities&Ui1Controls::JobGuard?owner_.guardedZ(guardConfirm_,guardEpoch_,distance,now):send("BABYSTEP",payload,now);
    if(sent)babyDelta_=std::round((babyDelta_+distance)*100)/100;
  } else if (delta) selected_ = unsigned(bounded(int(selected_),delta,0,int(count()-1)));
  if ((buttons & Click) && !holdHandled_) activate(now);
}
ApprovedScene ApprovedUi::scene(std::uint32_t now) const {
  ApprovedScene scene;
  for (auto& tile : scene.tiles) tile.theme = theme_;
  scene.tiles[1].label(titles[unsigned(page_)]);
  if (page_ == NativePage::Rate && flowEditing_) scene.tiles[1].label("Flow Rate");
  if (page_ == NativePage::Confirm && accept_ == Accept::Baby) scene.tiles[1].label("Bed/hotend damage risk");
  const unsigned perPage=rowsPerPage(),first = selected_/perPage*perPage;
  // Keyboard/carousel controls are one semantic panel, not menu viewports.
  // Crossing control index4 must not retire/redraw the unrelated title/footer.
  scene.pageKey=std::uint16_t(page_); // menu identity, not the scrolled option viewport
  for (unsigned i = 0; i < perPage && first+i < count(); ++i) {
    auto& tile = scene.tiles[i==3?7:2+i]; describe(first+i,tile,now);
    tile.focused = first+i == selected_;
  }
  char footer[100];
  const auto& m = owner_.model();
  char hot[32],bed[32];std::snprintf(hot,sizeof(hot),"%03d/%03d\xB0" "C",int(std::round(m.hot)),int(std::round(m.hotTarget)));std::snprintf(bed,sizeof(bed),"%03d/%03d\xB0" "C",int(std::round(m.bed)),int(std::round(m.bedTarget)));
  scene.tiles[5].footer(hot,bed,library_.active().name);
  if (!owner_.linkFresh(now)) scene.tiles[5].style = TileStyle::Warning;
  if (page_ == NativePage::Confirm && accept_ == Accept::Baby) scene.tiles[5].label("Moves Z immediately\nCancel or accept risk");
  if(page_==NativePage::Confirm&&accept_==Accept::ECalStart){scene.tiles[1].label("Automatic E0 procedure");scene.tiles[5].label("Heat, home XYZ, lift Z80\nThen mark and extrude100");scene.tiles[5].style=TileStyle::Warning;}
  if(page_==NativePage::Confirm&&accept_==Accept::ECalApply)scene.tiles[5].label("Apply measured E steps\nUnsaved; use Save Settings");
  if(page_==NativePage::ECalSetup)scene.tiles[5].label("Home XYZ / Z80 / E100\nInlet-reference mark120mm");
  if(page_==NativePage::ECalMeasure||page_==NativePage::ECalMeasureMenu)scene.tiles[5].label("Same inlet reference\nHold2s: calculate/edit/cancel");
  if(page_==NativePage::ECalResult){const auto& c=owner_.calibrationSession();std::snprintf(footer,sizeof(footer),"Old %.3f -> %.3f steps/mm\nUser measurement, not pulses",double(c.oldSteps),double(c.proposal));scene.tiles[5].label(footer);}
  if(page_==NativePage::ECalRun){const auto& c=owner_.calibrationSession();const char* status=c.phase==CalibrationPhase::Acquiring?"Acquiring Ownership":c.phase==CalibrationPhase::Heating?"Heating":c.phase==CalibrationPhase::Homing?"Homing XYZ":c.phase==CalibrationPhase::Lifting?"Lifting to Z80":c.phase==CalibrationPhase::Mark?"Mark120mm at Inlet":c.phase==CalibrationPhase::Extruding?"Extruding100mm":c.phase==CalibrationPhase::Measure?"Enter Remaining mm":c.phase==CalibrationPhase::Proposal?"Review E Steps":c.phase==CalibrationPhase::Applied?"Applied (RAM)":c.phase==CalibrationPhase::Failed?"Discarded / Failed":c.phase==CalibrationPhase::Unknown?"Outcome Unknown":c.phase==CalibrationPhase::Complete?"Guide Closed":"Cooling / Closing";scene.tiles[1].label(status);if(c.phase==CalibrationPhase::Extruding){std::snprintf(footer,sizeof(footer),"%.1f /100mm emitted\nNot measured filament travel",double(c.completed));scene.tiles[5].label(footer);}}
  if(page_==NativePage::Confirm&&(accept_==Accept::MotorApply||accept_==Accept::PidApply))scene.tiles[5].label("Apply to running firmware\nUnsaved; use Save Settings");
  if(page_==NativePage::Confirm&&accept_==Accept::SettingsSave)scene.tiles[5].label("Save all Marlin settings\nNo job / targets / positions");
  if(page_==NativePage::PidSetup)scene.tiles[5].label(owner_.canStartPid(now)?"Both readings <=35 C\nReady; explicit Start":"Cool both readings <=35 C\nTargets must be off");
  if(page_==NativePage::Motors)scene.tiles[5].label(owner_.motorsFresh(now)?"Reported firmware settings\nLimit increases disabled":"Actual settings unavailable\nRefresh; no guessed values");
  if(page_==NativePage::MotorEdit&&motorField_==12)scene.tiles[5].label("Physical print-zero 0..10mm\nM206 Z=-value; survives home");
  if(page_==NativePage::PidRun){const auto& p=owner_.pidSession();const char* status=p.phase==PidPhase::Ready?"Measured Results":p.phase==PidPhase::Unknown?"Outcome Unknown":p.phase==PidPhase::Failed?"Failed":p.phase==PidPhase::Cancelled?"Cancelled":p.phase==PidPhase::Applied?"Applied (RAM)":"Tuning / Closing";scene.tiles[1].label(status);std::snprintf(footer,sizeof(footer),"Cycle %u  P %.3f\nI %.3f  D %.3f",unsigned(p.cycle),double(p.p),double(p.i),double(p.d));scene.tiles[5].label(footer);}
  if(page_==NativePage::Confirm&&accept_==Accept::RecoverStorage)scene.tiles[5].label("Finish verified commit\nNo erase; RAM unchanged");
  if(page_==NativePage::Confirm&&accept_==Accept::RestoreProfiles)scene.tiles[5].label("Replace RAM profiles\nUnsaved RAM edits lost");
  if(page_==NativePage::ProfileStorage)scene.tiles[5].label("Sectors 1016 / 1017 only\nUnknown data preserved");
  if (page_ == NativePage::Info) scene.tiles[5].label(m.infoValid ? m.motionRevision : "Awaiting Marlin INFO");
  if (page_ == NativePage::Tram) {
    std::snprintf(footer,sizeof(footer),"X %.1f Y %.1f Z %.2f\n%s",double(m.position[0]),double(m.position[1]),double(m.position[2]),m.moving || owner_.pending() ? "Wait for completion" : m.homed!=7?"Home All Axes before tramming":"Lift 5 / Paper Z0.20");
    scene.tiles[5].label(footer);
  }
  if (page_ == NativePage::Rate) {
    if (owner_.ratesFresh(now)) {
      std::snprintf(footer,sizeof(footer),"Reported Print %u%%\nReported Flow %u%%",unsigned(m.feedPercent),unsigned(m.flowPercent)); scene.tiles[5].label(footer);
    } else scene.tiles[5].label("Actual rates unknown\nEdit is a new target");
  }
  if(page_==NativePage::FileReview){
    const auto& meta=cache_.selected();const char* status=cache_.state()==PrintCache::State::Reading?"Reading metadata":cache_.state()==PrintCache::State::Ready?"Slicer metadata cached":"Metadata unavailable";
    std::snprintf(footer,sizeof(footer),"%s\n%s",cache_.file().name,status);scene.tiles[5].label(footer);
    if(meta.seconds&&cache_.state()==PrintCache::State::Ready){std::snprintf(footer,sizeof(footer),"Slicer %luh %lum\n%s",static_cast<unsigned long>(meta.seconds/3600),static_cast<unsigned long>((meta.seconds/60)%60),cache_.file().name);scene.tiles[5].label(footer);}
  }
  if(page_==NativePage::Print&&cache_.active(now)&&cache_.selected().seconds){std::snprintf(footer,sizeof(footer),"Print ~%lum (slicer)",static_cast<unsigned long>((cache_.remaining(now)+59)/60));scene.tiles[1].label(footer);} // preserve H -> B -> filament footer/targets
  if(page_==NativePage::Preview){const bool valid=(previewReturn_==NativePage::Print?cache_.active(now):cache_.state()==PrintCache::State::Ready)&&cache_.selected().previewValid;
    if(valid){for(unsigned i=2;i<5;++i)scene.tiles[i].preview(cache_.selected().preview);scene.tiles[7].preview(cache_.selected().preview);}
    else scene.tiles[3].label("Preview unavailable");
    scene.tiles[5].label("Back (click)");}
  if (page_==NativePage::FilamentRun) {
    const auto phase=filament_.phase();
    const char* status=phase==FilamentPhase::Complete?"Complete":phase==FilamentPhase::Cancelled?"Cancelled":phase==FilamentPhase::Failed?"Failed":phase==FilamentPhase::Unknown?"Outcome Unknown":phase==FilamentPhase::Cancelling?"Cancelling":"Moving";
    scene.tiles[1].label(status);
    char effective[12]="--";
    if (filament_.effectiveSpeed()>0) std::snprintf(effective,sizeof(effective),"%.3f",double(filament_.effectiveSpeed()));
    std::snprintf(footer,sizeof(footer),"Reported %.1f/%.1f mm\n%.3f -> %s mm/s",double(filament_.completed()),double(filament_.total()),double(filament_.requestedSpeed()),effective);
    scene.tiles[5].label(footer);
  }
  if(saved_&&std::uint32_t(now-savedAt_)<2000&&owner_.linkFresh(now)&&m.state!=PrintState::Fault)scene.tiles[1].label("Saved");
  if(page_==NativePage::NameEntry){
    const auto phase=entry_.phase();const char* label=entryTarget_==EntryTarget::Profile?"Name":entryTarget_==EntryTarget::Ssid?"SSID":entryTarget_==EntryTarget::Password?"Password":"DNS";
    char shown[64];entry_.displayed(shown);const char* value=*shown?shown:"(empty)";
    // Show the newest characters, not a silently clipped prefix of a long key.
    if(std::strlen(value)>26)value+=std::strlen(value)-26;
    std::snprintf(footer,sizeof(footer),"%s: %s",label,value);scene.tiles[5].label(footer);
    if(phase==RotaryEntry::Phase::Characters||phase==RotaryEntry::Phase::Controls){
      scene.tiles[2]=SceneTile{};scene.tiles[3]=SceneTile{};scene.tiles[4]=SceneTile{};scene.tiles[7]=SceneTile{};
      for(unsigned i:{2u,3u,4u,7u})scene.tiles[i].theme=theme_;
      scene.tiles[2].label(footer);
      if(phase==RotaryEntry::Phase::Characters){char c[2]{entry_.character(),0};scene.tiles[3].label(c);scene.tiles[3].layout=TileLayout::Character;scene.tiles[3].focused=true;scene.tiles[4]=scene.tiles[3];scene.tiles[7]=scene.tiles[3];}
      else {const unsigned n=entry_.controlsCount(),s=entry_.selection();scene.tiles[3].carousel(entry_.control((s+n-1)%n),entry_.control(s),entry_.control((s+1)%n));
        if(!*entry_.value()&&(!std::strcmp(entry_.control(s),"Done")||!std::strcmp(entry_.control(s),"Backspace")))scene.tiles[3].style=TileStyle::Disabled;
        scene.tiles[4]=scene.tiles[3];scene.tiles[7]=scene.tiles[3];}
    } else if(phase==RotaryEntry::Phase::Confirm){
      scene.tiles[2].icon=Icon::None;scene.tiles[2].label(footer);scene.tiles[2].focused=false;
      scene.tiles[3].icon=Icon::Back;scene.tiles[3].label("Cancel");scene.tiles[3].focused=entry_.selection()==0;
      scene.tiles[4].icon=Icon::Check;scene.tiles[4].label("Confirm Changes");scene.tiles[4].focused=entry_.selection()==1;
    }
    if(entry_.error()!=RotaryEntry::Error::None){std::snprintf(footer,sizeof(footer),"%s: %s\n%s",label,value,entry_.error()==RotaryEntry::Error::Full?"Entry length limit":"Invalid entry");scene.tiles[5].label(footer);}
  }
  if(network_&&(page_>=NativePage::WifiHome&&page_<=NativePage::WebAccess)){
    if(*network_->address())std::snprintf(footer,sizeof(footer),"IP %s\n%s",network_->address(),network_->message());else std::snprintf(footer,sizeof(footer),"%s\n%s",network_->message(),network_->associated()?"No DHCP address yet":"Not associated; no IP");scene.tiles[5].label(footer);
    if(page_==NativePage::WifiDns)scene.tiles[5].label("DHCP stays enabled\nDNS applies on connect");
    if(page_==NativePage::WifiReview&&*network_->address()){std::snprintf(footer,sizeof(footer),"IP %s\n%s",network_->address(),network_->webReason());scene.tiles[5].label(footer);}
    if(page_==NativePage::WebAccess){if(network_->webReady())std::snprintf(footer,sizeof(footer),"http://%s\n%s",network_->address(),network_->mdns()?"mpsm.local available":"Use reported IP address");else std::snprintf(footer,sizeof(footer),"%s\nIP %s",network_->webReason(),*network_->address()?network_->address():"unavailable");scene.tiles[5].label(footer);}
  }
  // Preserve dynamic Saved/warning headings, then attach the approved header
  // status badge and pagination without covering Hotend -> Bed -> Filament.
  char heading[64];std::strcpy(heading,scene.tiles[1].lines[0]);char subtitle[48]="";
  if(page_==NativePage::Confirm){SceneTile dialog=scene.tiles[5];if(dialog.layout==TileLayout::Footer)dialog.label("Confirm these changes?\nCancel keeps current values");dialog.layout=TileLayout::Confirmation;dialog.icon=Icon::None;dialog.page=std::uint8_t(selected_);dialog.pages=accept_==Accept::Stop?1:accept_==Accept::Baby||accept_==Accept::ECalStart?2:0;dialog.style=dialog.pages==2?TileStyle::Warning:TileStyle::Normal;for(unsigned i:{2u,3u,4u,7u,5u})scene.tiles[i]=dialog;}
  const bool numeric=page_==NativePage::Axis||page_==NativePage::Step||page_==NativePage::Baby||page_==NativePage::Temperature||page_==NativePage::Fan||page_==NativePage::Rate||page_==NativePage::ProfileTemperature||page_==NativePage::LoadingLength||page_==NativePage::LoadingStep||page_==NativePage::ECalMeasure||page_==NativePage::PidTarget||page_==NativePage::ECalTarget;
  if(numeric){char value[32],hint[32]="",unit[32]="mm";unsigned mode=2;
    if(page_==NativePage::Axis){std::snprintf(value,sizeof(value),"%.2f",double(axis_==3?m.position[3]-eOrigin_:m.position[axis_]));std::snprintf(hint,sizeof(hint),"Step %.1f mm",double(stepTenths_[axis_])/10);std::snprintf(heading,sizeof(heading),"Move %s",axes[axis_]);if(axis_==3)std::strcpy(unit,"relative mm");mode=0;}
    else if(page_==NativePage::Baby){std::snprintf(value,sizeof(value),"%+.2f",double(babyDelta_));std::strcpy(unit,"live Z - mm");std::strcpy(hint,"0.01 mm / detent");mode=0;}
    else if(page_==NativePage::Step){std::snprintf(value,sizeof(value),"%.1f",double(stepTenths_[axis_])/10);std::strcpy(unit,"mm / detent");mode=1;}
    else if(page_==NativePage::LoadingLength){std::snprintf(value,sizeof(value),"%.1f",double(lengthDraft_)/10);std::snprintf(hint,sizeof(hint),"Step %.1f mm",double(lengthStep_)/10);}
    else if(page_==NativePage::LoadingStep){std::snprintf(value,sizeof(value),"%.1f",double(lengthStep_)/10);std::strcpy(unit,"mm / detent");mode=1;}
    else if(page_==NativePage::ECalMeasure){std::snprintf(value,sizeof(value),"%.2f",double(eCalRemaining_)/100);std::strcpy(unit,"remaining mm");std::strcpy(hint,"0.01 mm / detent; hold tools");mode=3;}
    else{const int n=page_==NativePage::Temperature?target_:page_==NativePage::Fan?fan_:page_==NativePage::Rate?rate_:page_==NativePage::ProfileTemperature?(profileHeaterBed_?preheatBed_:preheatHot_):int(page_==NativePage::PidTarget?pidTarget_:eCalTarget_);std::snprintf(value,sizeof(value),"%d",n);std::strcpy(unit,page_==NativePage::Fan||page_==NativePage::Rate?"%":"\xB0" "C");}
    for(unsigned index:{2u,3u,4u,7u,5u})scene.tiles[index].number(value,unit,hint,mode);
  }
  if(page_==NativePage::Print){std::snprintf(heading,sizeof(heading),"Print - %u%%",unsigned(m.progress));if(cache_.active(now)&&cache_.selected().seconds)std::snprintf(subtitle,sizeof(subtitle),"ETA ~%lum",static_cast<unsigned long>((cache_.remaining(now)+59)/60));else std::strcpy(subtitle,"ETA unavailable");}
  const char* status=!owner_.linkFresh(now)?"Offline":m.state==PrintState::Fault?"Fault":owner_.calibrationExclusive()?"E0 tune":owner_.pidExclusive()?"PID tune":filament_.active()?"Filament":m.state==PrintState::Paused?"Paused":m.state==PrintState::Printing?"Printing":owner_.settingsWaiting()?"Saving":owner_.settingsSession().phase==SettingsPhase::Unknown?"Save unknown":owner_.settingsSession().phase==SettingsPhase::Failed?"Save failed":owner_.pending()?"Waiting":"Ready";
   if(network_&&page_>=NativePage::WifiHome&&page_<=NativePage::WebAccess)status=network_->state()==NetworkManager::State::Connected?"Connected":network_->state()==NetworkManager::State::Connecting?"Connecting":network_->state()==NetworkManager::State::Scanning?"Scanning":network_->state()==NetworkManager::State::Failed?"Failed":"Wi-Fi off";
    scene.tiles[1].header(heading,status,page_==NativePage::Main||page_==NativePage::Print?Icon::Print:Icon::Back,page_==NativePage::NameEntry?0:selected_/perPage,page_==NativePage::NameEntry?1:(count()+perPage-1)/perPage,subtitle);
  for(auto& tile:scene.tiles)tile.printPage=page_==NativePage::Print;
  return scene;
}
}
