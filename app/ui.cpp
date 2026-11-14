#include "ui.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mpsm_ui {
namespace {
const float jogSteps[] = {0.1f, 1.f, 10.f};
const float babySteps[] = {0.01f, 0.05f, 0.1f};
const float extrudeSteps[] = {1.f, 5.f, 10.f, 20.f};
float jogDistance(unsigned axisIndex, unsigned step) {
  return axisIndex == 2 && step == 2 ? 5.f : jogSteps[step];
}
const char* const axes[] = {"X", "Y", "Z", "E"};
const char* const states[] = {"IDLE", "PRINTING", "PAUSED", "FAULT"};
bool eq(const char* a, const char* b) { return a && b && std::strcmp(a,b) == 0; }
void copy(char* out, std::size_t size, const char* in) {
  if (size) std::snprintf(out, size, "%s", in ? in : "");
}
struct Fields {
  char storage[141]{};
  char* f[16]{};
  unsigned count = 0;
  explicit Fields(const char* value) {
    if (!value) return;
    std::size_t n = 0;
    while (n <= 140 && value[n]) ++n;
    if (n > 140) return;
    for (std::size_t i = 0; i < n; ++i)
      if (value[i] < 32 || value[i] > 126 || value[i] == '|') return;
    std::memcpy(storage, value, n+1);
    f[count++] = storage;
    for (std::size_t i = 0; i < n; ++i) if (storage[i] == ',') {
      if (count == 16) { count = 0; return; }
      storage[i] = 0; f[count++] = storage+i+1;
    }
  }
};
bool number(const char* s, float& result, float low, float high) {
  if (!s || !*s) return false;
  // Decimal only: libc strtod also accepts hex, whitespace and special values.
  const char* cursor = s;
  if (*cursor == '+' || *cursor == '-') ++cursor;
  bool digits = false;
  while (*cursor >= '0' && *cursor <= '9') { digits = true; ++cursor; }
  if (*cursor == '.') {
    ++cursor;
    while (*cursor >= '0' && *cursor <= '9') { digits = true; ++cursor; }
  }
  if (!digits) return false;
  if (*cursor == 'e' || *cursor == 'E') {
    ++cursor;
    if (*cursor == '+' || *cursor == '-') ++cursor;
    bool exponent = false;
    while (*cursor >= '0' && *cursor <= '9') { exponent = true; ++cursor; }
    if (!exponent) return false;
  }
  if (*cursor) return false;
  char* end = nullptr;
  errno = 0;
  const double v = std::strtod(s, &end);
  if (*end || errno == ERANGE || !std::isfinite(v) || v < low || v > high) return false;
  result = float(v);
  return std::isfinite(result) && (v == 0 || result != 0);
}
bool integer(const char* s, std::uint32_t& result, std::uint32_t max) {
  if (!s || !*s) return false;
  std::uint32_t n = 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9') return false;
    const unsigned digit = unsigned(*s - '0');
    if (digit > max || n > (max-digit)/10) return false;
    n = n*10+digit;
  }
  result = n; return true;
}
int hex(char c) { return c >= '0' && c <= '9' ? c-'0' : c >= 'A' && c <= 'F' ? c-'A'+10 : -1; }
bool decode(const char* input, char* output, std::size_t size) {
  if (!input || !size) return false;
  std::size_t n = 0;
  for (; *input; ++input) {
    unsigned char c = static_cast<unsigned char>(*input);
    if (c == '%') {
      if (!input[1] || !input[2] || hex(input[1]) < 0 || hex(input[2]) < 0) return false;
      c = static_cast<unsigned char>(hex(input[1])*16+hex(input[2])); input += 2;
    } else if (c == '|' || c == ',') return false;
    // Control bytes never become UI text (including NUL). The small ASCII font
    // shows a placeholder for encoded non-ASCII bytes; file actions use index.
    if (c < 32 || c == 127) return false;
    if (c > 126) c = '?';
    if (n+1 < size) output[n++] = char(c); // names are deliberately truncated
  }
  output[n] = 0; return true;
}
bool axis(const char* s, unsigned& index, bool extruder) {
  if (!s || !s[0] || s[1]) return false;
  for (unsigned i = 0; i < (extruder ? 4u : 3u); ++i)
    if (*s == *axes[i]) { index = i; return true; }
  return false;
}
bool motionVerb(const char* v) { return eq(v,"HOME") || eq(v,"JOG") || eq(v,"TRAM"); }
bool needsConfirmation(const char* verb, const char* payload) {
  return eq(verb,"HOME") || eq(verb,"TRAM") || eq(verb,"TEMP") ||
    eq(verb,"SETTINGS_SAVE")||eq(verb,"MOTOR_SET")||eq(verb,"PSTART") || eq(verb,"PSTOP") || eq(verb,"PSTOP_G") || eq(verb,"PAUSE") || eq(verb,"RESUME") ||
    eq(verb,"CD") || eq(verb,"FAN") ||
    eq(verb,"LOCAL_UART_UPDATE") || eq(verb,"LOCAL_OTA_UPDATE") ||
    (eq(verb,"JOG") && payload && payload[0] == 'E');
}
}

void UiController::notice(const char* text) { copy(message_, sizeof(message_), text); }
bool UiController::linkFresh(std::uint32_t now) const {
  return model_.capsValid && model_.stateValid && (model_.capabilities & StateCap) &&
    std::uint32_t(now-model_.lastStateAt) < StaleMs;
}
bool UiController::idleActionAllowed(std::uint32_t now) const {
  return !settingsWaiting()&&!calibrationExclusive()&&!motion_.active&&!pidExclusive()&&!extruderExclusive()&&linkFresh(now)&&!pending_&&!motionFeedback_&&model_.state==PrintState::Idle&&!model_.moving;
}
bool UiController::maintenanceStateSafe(std::uint32_t now) const {
  return idleActionAllowed(now)&&model_.hotTarget==0&&model_.bedTarget==0;
}
bool UiController::maintenanceAllowed(std::uint32_t now) const {
  return !updating_ && maintenanceStateSafe(now);
}
void UiController::setUpdating(bool value) {
  if (value == updating_) return;
  updating_ = value;
  if (value) { pending_ = false; editing_ = false; screen_ = Screen::Status; selection_ = 0; notice("MAINTENANCE: normal UART/motion disabled"); }
  else { invalidateLink(); notice("Maintenance ended; awaiting fresh bridge telemetry"); }
}
void UiController::invalidateLink() {
  if(settingsWaiting())settings_.phase=SettingsPhase::Unknown;
  if(calibrationExclusive()){calibration_.unknown=true;calibration_.phase=CalibrationPhase::Unknown;}
  if(motion_.active)motion_.unknown=true;
  model_.motorsValid=false;if(pidExclusive())pid_.phase=PidPhase::Unknown;
  model_.featuresValid=false;model_.features=0;featuresRequested_=false;cancelFileRead();
  ++guardRevision_;
  guard_=JobGuard{};
  if (extruderExclusive()) e_.phase=EPhase::Unknown;
  model_.capsValid = model_.stateValid = model_.infoValid = false;
  invalidateFiles(); model_.jobValid = false;
  model_.fanValid[0] = model_.fanValid[1] = false;
  model_.ratesValid = false;
  model_.eLimitsValid = false;
  pending_ = false; motionFeedback_ = false; queriesStarted_ = false;
  pendingDirectory_ = directoryRefresh_ = false;
  fansRefresh_ = false;
  ratesRefresh_ = false;
  confirmVerb_[0] = 0;
  if (screen_ == Screen::Confirm) screen_ = Screen::Main;
}
bool UiController::ingest(const char* verb, const char* payload, std::uint32_t now) {
  // Maintenance still needs fresh read-only telemetry, especially while OTA's
  // transfer loop blocks the ordinary UI loop. Never dispatch action replies or
  // file-list changes in this mode.
  if (updating_ && !eq(verb,"CAPS") && !eq(verb,"STATE") && !eq(verb,"INFO")) return false;
  Fields fields(payload);
  if(eq(verb,"CAL_STATUS")){
    std::uint32_t lease=0;if(!calibrationExclusive()||fields.count!=2||!eq(fields.f[0],calibration_.token)||!integer(fields.f[1],lease,1))return false;
    calibration_.leased=lease!=0;calibration_.lastStatus=now;
    if(!lease&&calibration_.phase!=CalibrationPhase::Acquiring&&calibration_.phase!=CalibrationPhase::Closing&&calibration_.phase!=CalibrationPhase::Complete){calibration_.failed=true;calibration_.cancel=true;}
    return true;
  }
  if(eq(verb,"MOVE_STATUS")){
    std::uint32_t result=0;if(!motion_.active||fields.count!=2||!eq(fields.f[0],motion_.token)||!integer(fields.f[1],result,4))return false;
    if((motion_.result==3||motion_.result==4)&&(result==1||result==2))return false;
    if((result==3||result==4)&&motion_.result!=3&&motion_.result!=4)motion_.completedAt=now;
    motion_.result=std::uint8_t(result);motion_.lastStatus=now;if(!result)motion_.unknown=true;return true;
  }
  if(eq(verb,"MOTION_CFG")){
    model_.motorsValid=model_.homeOffsetValid=false;std::uint32_t schema=0,revision=0;float values[13]{},zmax=0;
    if(!model_.featuresValid||!(model_.features&Ui1Guided::MotionSettings)||!integer(fields.f[0],schema,2)||!schema||fields.count!=(schema==1?14u:16u)||!integer(fields.f[1],revision,UINT32_MAX)||!revision)return false;
    for(unsigned i=0;i<12;++i)if(!number(fields.f[i+2],values[i],i<4?1.f:i<8?.001f:1.f,i<4?20000.f:i<8?10000.f:1000000.f))return false;
    if(schema==2&&(!number(fields.f[14],values[12],0,10)||!number(fields.f[15],zmax,.001f,10000)))return false;
    std::copy(values,values+13,model_.motors);model_.effectiveZmax=zmax;model_.homeOffsetValid=schema==2;model_.motorRevision=revision;model_.lastMotorsAt=now;model_.motorsValid=true;return true;
  }
  if(eq(verb,"SETTINGS_RESULT")){
    std::uint32_t success=0,generation=0;
    if(!settingsWaiting()||!linkFresh(now)||std::uint32_t(now-settings_.at)>=5000||settings_.replied||fields.count!=3||!eq(fields.f[0],settings_.token)||!integer(fields.f[1],success,1)||!integer(fields.f[2],generation,UINT32_MAX)||(success&&!generation))return false;
    settings_.replied=true;settings_.success=success!=0;settings_.generation=generation;settingsResolve(now);return true;
  }
  if(eq(verb,"PID_STATUS")){
    std::uint32_t result=0,target=0,cycle=0,lease=0;float p=0,i=0,d=0;
    if(!pidExclusive()||fields.count!=9||!eq(fields.f[0],pid_.token)||!integer(fields.f[1],result,6)||std::strlen(fields.f[2])!=1||!std::strchr("EB",*fields.f[2])||!integer(fields.f[3],target,260)||!integer(fields.f[4],cycle,9)||!number(fields.f[5],p,0,10000)||!number(fields.f[6],i,0,10000)||!number(fields.f[7],d,0,100000)||!integer(fields.f[8],lease,1))return false;
    if(result!=Ui1Guided::Unknown&&((*fields.f[2]=='B')!=pid_.bed||target!=pid_.target))return false;
    if((result==Ui1Guided::Pending||result==Ui1Guided::Running||result==Ui1Guided::Done)!=bool(lease)||(result==Ui1Guided::Done&&(p<=0||i<=0)))return false;
    pid_.result=std::uint8_t(result);pid_.cycle=std::uint8_t(cycle);pid_.leased=lease!=0;pid_.p=p;pid_.i=i;pid_.d=d;pid_.lastStatusAt=now;
    if(result==Ui1Guided::Unknown)pid_.phase=PidPhase::Unknown;else pidResolve();return true;
  }
  if(eq(verb,"FEATURES")){
    std::uint32_t schema=0,features=0;
    if(fields.count!=2||!integer(fields.f[0],schema,1)||schema!=1||!integer(fields.f[1],features,UINT32_MAX))return false;
    model_.features=features;model_.featuresValid=true;return true;
  }
  if(eq(verb,"F_DATA")){
    std::uint32_t offset=0,total=0;
    if(!chunk_.waiting||fields.count!=4||!eq(fields.f[0],chunk_.token)||!integer(fields.f[1],offset,UINT32_MAX)||offset!=chunk_.offset||!integer(fields.f[2],total,UINT32_MAX)||offset>total)return false;
    const auto length=std::strlen(fields.f[3]);if(length>64||(length&1)||length/2!=std::min(std::uint32_t(32),total-offset))return false;
    for(unsigned i=0;i<length/2;++i){const auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;};const int a=digit(fields.f[3][2*i]),b=digit(fields.f[3][2*i+1]);if(a<0||b<0)return false;chunk_.bytes[i]=std::uint8_t(a*16+b);}
    chunk_.total=total;chunk_.count=std::uint8_t(length/2);chunk_.waiting=false;chunk_.valid=true;chunk_.at=now;return true;
  }
  if (!fields.count) return false;
  if (eq(verb,"CAPS")) {
    if (fields.count != 8 || !eq(fields.f[0],"1")) return false;
    Model candidate = model_;
    std::uint32_t caps = 0;
    if (!integer(fields.f[1],caps,65535)) return false;
    for (unsigned i = 0; i < 3; ++i)
      if (!number(fields.f[i+2],candidate.axisMax[i],1,10000)) return false;
    if (!number(fields.f[5],candidate.minExtrude,0,500) ||
        !number(fields.f[6],candidate.maxHotend,0,500) ||
        !number(fields.f[7],candidate.maxBed,0,200)) return false;
    const bool firstCaps=!model_.capsValid;
    candidate.capabilities = std::uint16_t(caps); candidate.capsValid = true;
    if (!(candidate.capabilities & Ui1Controls::Rates)) candidate.ratesValid = false;
    model_ = candidate;
    if(!(model_.capabilities&Ui1Controls::JobGuard))guard_=JobGuard{};
    if(firstCaps && !updating_)notice("UI1 negotiated; waiting for fresh motion state");
    return true;
  }
  if (eq(verb,"STATE")) {
    if (fields.count != 13) return false;
    Model candidate = model_;
    std::uint32_t state = 0, progress = 0, elapsed = 0, homed = 0, moving = 0;
    if (!integer(fields.f[0],state,3) || !integer(fields.f[1],progress,100) ||
        !integer(fields.f[2],elapsed,UINT32_MAX) || !integer(fields.f[11],homed,7) ||
        !integer(fields.f[12],moving,1)) return false;
    if (!number(fields.f[3],candidate.hot,-50,600) || !number(fields.f[4],candidate.hotTarget,0,500) ||
        !number(fields.f[5],candidate.bed,-50,300) || !number(fields.f[6],candidate.bedTarget,0,200)) return false;
    for (unsigned i = 0; i < 4; ++i)
      if (!number(fields.f[i+7],candidate.position[i],-10000000,10000000)) return false;
    candidate.state = PrintState(state); candidate.progress = std::uint8_t(progress);
    candidate.elapsed = elapsed; candidate.homed = std::uint8_t(homed); candidate.moving = moving != 0;
    const bool firstState=!model_.stateValid;
    candidate.lastStateAt = now; candidate.stateValid = true;
    model_ = candidate;
    if(firstState && model_.capsValid && !updating_)notice("Link ready; no automatic heat, motion or print replay");
    if (!pending_) motionFeedback_ = false;
    return true;
  }
  if (eq(verb,"INFO")) {
    if (fields.count != 1) return false;
    char revision[141]{};
    if (!decode(fields.f[0],revision,sizeof(revision))) return false;
    copy(model_.motionRevision,sizeof(model_.motionRevision),revision);
    model_.infoValid = true; return true;
  }
  if (eq(verb,"JOB")) {
    char name[65]{};
    std::uint32_t total = 0, read = 0;
    if (fields.count != 3 || !decode(fields.f[0],name,sizeof(name)) ||
        !integer(fields.f[1],total,UINT32_MAX) || !integer(fields.f[2],read,UINT32_MAX) ||
        read > total || (!*name && (total || read))) return false;
    copy(model_.jobName,sizeof(model_.jobName),name);
    model_.jobTotalBytes = total; model_.jobReadPos = read;
    model_.lastJobAt = now; model_.jobValid = true; return true;
  }
  if(eq(verb,"JOB_REKEY")){
    if(fields.count!=1||!Ui1Extruder::token(fields.f[0])||!eq(fields.f[0],guard_.nonce)||!(model_.capabilities&Ui1Controls::JobGuard))return false;
    char fresh[33]{};
    guard_.valid=false;
    model_.featuresValid=false;featuresRequested_=false;
    ++guardRevision_;
    if(!freshIntent(fresh)||eq(fresh,fields.f[0])){guard_.nonce[0]=guard_.challenge[0]=0;return false;}
    copy(guard_.challenge,sizeof(guard_.challenge),fields.f[0]);copy(guard_.nonce,sizeof(guard_.nonce),fresh);guardBindingAt_=now;return true;
  }
  if(eq(verb,"JOB_GUARD")){
    std::uint32_t epoch=0,state=0,media=0,stopping=0;
    if(fields.count!=5||!(model_.capabilities&Ui1Controls::JobGuard)||!Ui1Extruder::token(fields.f[0])||!eq(fields.f[0],guard_.nonce)||!integer(fields.f[1],epoch,UINT32_MAX)||
       !integer(fields.f[2],state,3)||!integer(fields.f[3],media,1)||!integer(fields.f[4],stopping,1)||((state==1||state==2)&&!epoch))return false;
    if(guard_.valid&&epoch<guard_.epoch)return false;
    if(!guard_.valid||std::uint32_t(now-guard_.lastAt)>=1500||guard_.epoch!=epoch||guard_.stopping!=(stopping!=0)||guard_.media!=(media!=0)){++guardRevision_;guard_.fileTag[0]=0;}
    guard_.epoch=epoch;guard_.state=PrintState(state);guard_.media=media!=0;guard_.stopping=stopping!=0;guard_.valid=true;guard_.lastAt=now;guard_.challenge[0]=0;return true;
  }
  if(eq(verb,"JOB_TAG")){
    std::uint32_t epoch=0;
    if(fields.count!=3||!jobGuardFresh(now)||!eq(fields.f[0],guard_.nonce)||!integer(fields.f[1],epoch,UINT32_MAX)||epoch!=guard_.epoch||(*fields.f[2]&&!Ui1Extruder::token(fields.f[2])))return false;
    copy(guard_.fileTag,sizeof(guard_.fileTag),fields.f[2]);return true;
  }
  if (eq(verb,"FANS")) {
    // requested-percent,effective-percent for PB8, NOT two controllable fans.
    // Effective duty comes only from motion telemetry, never from UI prediction.
    std::uint32_t requested = 0, effective = 0;
    if (fields.count != 2 || !integer(fields.f[0],requested,100) ||
        !integer(fields.f[1],effective,100)) return false;
    model_.fanTarget[0] = std::uint8_t(requested); model_.fanTarget[1] = std::uint8_t(effective);
    model_.fanValid[0] = model_.fanValid[1] = true; fansRefresh_ = false;
    lastFans_ = now;
    return true;
  }
  if (eq(verb,"RATES")) {
    std::uint32_t feed = 0, flow = 0;
    if (!model_.capsValid || !(model_.capabilities & Ui1Controls::Rates) || fields.count != 2 ||
        !integer(fields.f[0],feed,65535) || !integer(fields.f[1],flow,65535)) return false;
    model_.feedPercent = std::uint16_t(feed); model_.flowPercent = std::uint16_t(flow);
    model_.ratesValid = true; model_.lastRatesAt = now; ratesRefresh_ = false;
    return true;
  }
  if (eq(verb,"E_LIMITS")) {
    model_.eLimitsValid=false; // a rejected new report is not permission to use old limits
    float feed=0, segment=0;
    if (!model_.capsValid || !(model_.capabilities & Ui1Controls::ExtruderSession) || fields.count!=3 ||
        !eq(fields.f[0],"1") || !number(fields.f[1],feed,0.001f,10000) || !number(fields.f[2],segment,0.1f,20)) return false;
    model_.maxEFeed=feed; model_.maxESegment=segment; model_.eLimitsValid=true; model_.lastELimitsAt=now;
    return true;
  }
  if (eq(verb,"E_STATUS")) {
    std::uint32_t segment=0, result=0, leased=0; float speed=0;
    if (!extruderExclusive() || fields.count!=5 || !Ui1Extruder::token(fields.f[0]) || !eq(fields.f[0],e_.token) ||
        !integer(fields.f[1],segment,65535) || !integer(fields.f[2],result,7) || !number(fields.f[3],speed,0,100) || !integer(fields.f[4],leased,1)) return false;
    if (segment!=e_.segment) {
      if (!e_.rejectedMove || segment+1!=e_.segment) return false;
    }
    const bool activeResult=result>=Ui1Extruder::Ready && result<=Ui1Extruder::Cancelling;
    if (activeResult != bool(leased)) return false;
    // A delayed running snapshot cannot downgrade an already terminal receipt.
    if ((e_.result==Ui1Extruder::Done || e_.result>=Ui1Extruder::Cancelled) && activeResult && result!=Ui1Extruder::Done) return false;
    e_.segment=std::uint16_t(segment); e_.rejectedMove=false;
    e_.result=std::uint8_t(result); e_.effective=speed; e_.leased=leased!=0; e_.lastStatusAt=now;
    if (result==Ui1Extruder::Unknown) e_.phase=EPhase::Unknown;
    else if (e_.phase!=EPhase::Unknown) eResolve();
    return true;
  }
  if (eq(verb,"FILE")) {
    if (!listRequested_ || fields.count != 4) return false;
    FileEntry file;
    std::uint32_t directory = 0;
    if (!integer(fields.f[0],file.index,65535) || !integer(fields.f[1],directory,1) ||
        !integer(fields.f[2],file.generation,MaxFileGeneration) || !file.generation ||
        !decode(fields.f[3],file.name,sizeof(file.name)) || !*file.name) return false;
    if (model_.fileGenerationValid && file.generation != model_.fileGeneration) {
      invalidateFiles(); notice("SD generation changed; refresh listing before selection"); return false;
    }
    model_.fileGeneration = file.generation; model_.fileGenerationValid = true;
    for (unsigned i = 0; i < model_.fileCount; ++i) if (model_.files[i].index == file.index) return false;
    if (model_.fileCount == FileCapacity) { model_.filesTruncated = true; return true; }
    file.directory = directory != 0;
    model_.files[model_.fileCount++] = file; return true;
  }
  if (eq(verb,"LIST_END")) {
    std::uint32_t page = 0, total = 0, generation = 0;
    if (!listRequested_ || fields.count != 3 || !integer(fields.f[0],page,65535) ||
        !integer(fields.f[1],total,65535) || !integer(fields.f[2],generation,MaxFileGeneration) || !generation ||
        page != model_.filePage) return false;
    if (model_.fileGenerationValid && generation != model_.fileGeneration) {
      invalidateFiles(); notice("SD generation changed; refresh listing before selection"); return false;
    }
    model_.fileGeneration = generation; model_.fileGenerationValid = true; model_.lastFilesAt = now;
    model_.fileTotal = total; model_.filesComplete = true; listRequested_ = false;
    notice(model_.filesTruncated ? "File page truncated: use next page" : "Motion SD listing received");
    return true;
  }
  if (eq(verb,"ACK")) {
    if (fields.count != 1 || !pending_ || !eq(fields.f[0],pendingVerb_)) return false;
    pending_ = false;
    if(eq(pendingVerb_,"SETTINGS_SAVE")){settings_.acknowledged=true;settingsResolve(now);return true;}
    if(calibrationExclusive()&&(eq(pendingVerb_,"CAL_BEGIN")||eq(pendingVerb_,"CAL_END")||eq(pendingVerb_,"MOTOR_SET")))calibration_.acknowledged=true;
    if(motion_.active&&(eq(pendingVerb_,"HOME_T")||eq(pendingVerb_,"MOVE_T")))motion_.acknowledged=true;
    if(!std::strncmp(pendingVerb_,"PID_",4)&&pidExclusive()){pid_.acknowledged=true;pidResolve();}
    if (!std::strncmp(pendingVerb_,"E_",2) && extruderExclusive()) { e_.acknowledged=true; eResolve(); }
    if (eq(pendingVerb_,"FAN")) fansRefresh_ = true;
    if (eq(pendingVerb_,"FEED") || eq(pendingVerb_,"FLOW")) ratesRefresh_ = true;
    if (eq(pendingVerb_,"TRAM")) tramCorner_ = (tramSentCorner_+1)%4;
    if (eq(pendingVerb_,"CD") || (eq(pendingVerb_,"PSTART") && pendingDirectory_)) {
      directoryRefresh_ = true; model_.filesComplete = false;
    }
    notice(motionFeedback_ ? "Accepted only; waiting for actual STATE feedback" : "Accepted; completion is shown by STATE only");
    return true;
  }
  if (eq(verb,"ERROR")) {
    char text[71]{};
    if (fields.count != 2 || !*fields.f[0] || std::strlen(fields.f[0]) > 20 || !decode(fields.f[1],text,sizeof(text))) return false;
    for (const char* code = fields.f[0]; *code; ++code)
      if (!(*code >= 'A' && *code <= 'Z') && !(*code >= '0' && *code <= '9') && *code != '_') return false;
    if (pending_ && !std::strncmp(pendingVerb_,"E_",2) && extruderExclusive()) {
      e_.rejectedMove=eq(pendingVerb_,"E_MOVE"); e_.phase=EPhase::Failed;
    }
    if(pidExclusive()&&!std::strncmp(pendingVerb_,"PID_",4)){if(eq(pendingVerb_,"PID_START")){pid_.phase=PidPhase::Failed;pid_.leased=false;}else pid_.phase=PidPhase::Unknown;}
    if(motion_.active&&(eq(pendingVerb_,"HOME_T")||eq(pendingVerb_,"MOVE_T"))){motion_.result=4;motion_.acknowledged=true;}
    if(calibrationExclusive()&&pending_){calibration_.failed=true;calibration_.cancel=true;if(eq(pendingVerb_,"CAL_END"))calibration_.unknown=true;}
    if(settingsWaiting())settings_.phase=SettingsPhase::Failed;
    pending_ = false; listRequested_ = false; pendingDirectory_ = false;
    std::snprintf(message_,sizeof(message_),"%.20s: %.48s",fields.f[0],text); return true;
  }
  return false;
}

bool UiController::query(const char* verb, const char* payload) {
  return !updating_ && !pending_ && sink_.submit(verb,payload);
}
bool UiController::submitMutation(const char* verb,const char* payload){
  if(!calibrationExclusive())return sink_.submit(verb,payload);
  if(!calibrationDispatch_)return false;
  char wrapped[141];const int n=std::snprintf(wrapped,sizeof(wrapped),"%s,%s,%s",calibration_.token,verb,payload);
  if(n<0||unsigned(n)>=sizeof(wrapped))return false;
  if(!sink_.submit("CAL_CMD",wrapped)){calibration_.unknown=true;return false;}return true;
}
bool UiController::canStartCalibration(unsigned target,std::uint32_t now)const{
  const std::uint32_t required=Ui1Guided::MotionSettings|Ui1Guided::MotionReceipt|Ui1Guided::CalibrationOwner;
  return !updating_&&idleActionAllowed(now)&&model_.hotTarget==0&&motorsFresh(now)&&extruderLimitsFresh(now)&&
    model_.featuresValid&&(model_.features&required)==required&&(model_.capabilities&JogCap)&&(model_.capabilities&TemperatureCap)&&(model_.capabilities&Ui1Controls::RawEJog)&&zTravelMax(now)>=80&&target>0&&target>=model_.minExtrude&&target<=model_.maxHotend&&target<=260&&cappedExtruderSpeed(5,now)>=.1f;
}
bool UiController::startCalibration(unsigned target,std::uint32_t now,bool accepted){
  if(!accepted||!canStartCalibration(target,now))return false;
  CalibrationSession next;if(!freshIntent(next.token))return false;next.target=target;next.started=now;next.oldSteps=model_.motors[3];next.revision=model_.motorRevision;next.phase=CalibrationPhase::Acquiring;calibration_=next;
  if(!sink_.submit("CAL_BEGIN",calibration_.token)){calibration_.unknown=true;calibration_.phase=CalibrationPhase::Unknown;return false;}
  copy(pendingVerb_,sizeof(pendingVerb_),"CAL_BEGIN");pending_=true;pendingAt_=now;return true;
}
bool UiController::calibrationMark(std::uint32_t now){
  if(calibration_.phase!=CalibrationPhase::Mark||calibration_.cancel||calibration_.failed||!calibration_.leased||calibration_.unknown||pending_||!linkFresh(now)||!motorsFresh(now)||model_.motorRevision!=calibration_.revision||model_.hotTarget!=calibration_.target)return false;
  calibrationDispatch_=true;const bool sent=beginExtruder(now);calibrationDispatch_=false;
  if(sent)calibration_.phase=CalibrationPhase::Extruding;else{calibration_.failed=true;calibration_.cancel=true;}return sent;
}
bool UiController::calibrationMeasure(float remaining,std::uint32_t now){
  if((calibration_.phase!=CalibrationPhase::Measure&&calibration_.phase!=CalibrationPhase::Proposal)||calibration_.cancel||calibration_.failed||!calibration_.leased||calibration_.unknown||pending_||!linkFresh(now)||!motorsFresh(now)||model_.motorRevision!=calibration_.revision||!std::isfinite(remaining)||remaining<0||remaining>115)return false;
  const float proposal=calibration_.oldSteps*100/(120-remaining);
  if(!std::isfinite(proposal)||proposal<20||proposal>20000)return false;
  calibration_.proposal=std::round(proposal*1000)/1000;calibration_.phase=CalibrationPhase::Proposal;return true;
}
bool UiController::calibrationApply(std::uint32_t now,bool accepted){
  if(!accepted||calibration_.phase!=CalibrationPhase::Proposal||calibration_.cancel||calibration_.failed||calibration_.unknown||!calibration_.leased||std::uint32_t(now-calibration_.lastStatus)>=1500||!motorsFresh(now)||model_.motorRevision!=calibration_.revision)return false;
  calibrationDispatch_=true;const bool sent=setMotor(3,calibration_.proposal,calibration_.revision,now,true);calibrationDispatch_=false;
  if(sent){calibration_.phase=CalibrationPhase::Applying;calibration_.acknowledged=false;}return sent;
}
void UiController::calibrationTick(std::uint32_t now){
  if(!linkFresh(now)||pending_)return;
  auto& c=calibration_;
  if(model_.state!=PrintState::Idle||std::uint32_t(now-c.started)>=Ui1Guided::CalibrationLeaseMs){c.failed=true;c.cancel=true;}
  if(c.unknown)c.cancel=true;
  if(c.phase!=CalibrationPhase::Applying&&c.phase!=CalibrationPhase::Applied&&c.phase!=CalibrationPhase::Closing&&model_.motorsValid&&(model_.motorRevision!=c.revision||model_.motors[3]!=c.oldSteps)){c.failed=true;c.cancel=true;}
  if(c.cancel&&c.phase!=CalibrationPhase::Closing&&c.phase!=CalibrationPhase::Complete&&c.phase!=CalibrationPhase::Failed){
    c.phase=CalibrationPhase::Closing;c.acknowledged=false;if(c.endSent)return;c.endSent=true;
    if(!sink_.submit("CAL_END",c.token)){c.unknown=true;return;}
    copy(pendingVerb_,sizeof(pendingVerb_),"CAL_END");pending_=true;pendingAt_=now;return;
  }
  struct Scoped {bool& flag;Scoped(bool& f):flag(f){flag=true;}~Scoped(){flag=false;}} scoped(calibrationDispatch_);
  if(c.phase==CalibrationPhase::Closing){
    if(c.leased||!c.lastStatus||std::uint32_t(now-c.lastStatus)>=1500||model_.moving||model_.hotTarget!=0)return;
    if(motion_.active&&!finishMotionReceipt(now))return;
    if(extruderExclusive()&&!acknowledgeExtruder(now))return;
    // Unknown remains a discarded outcome even when exclusive ownership reconciles.
    c.phase=(c.failed||c.unknown)?CalibrationPhase::Failed:CalibrationPhase::Complete;return;
  }
  if(c.phase==CalibrationPhase::Complete||c.phase==CalibrationPhase::Failed)return;
  if(c.phase==CalibrationPhase::Acquiring){
    if(!c.acknowledged||!c.leased)return;
    char payload[20];std::snprintf(payload,sizeof(payload),"E,%u",c.target);
    c.phase=CalibrationPhase::Heating;if(!send("TEMP",payload,now)){c.failed=true;c.cancel=true;}return;
  }
  if(!c.leased)return;
  if((c.phase==CalibrationPhase::Heating||c.phase==CalibrationPhase::Mark||c.phase==CalibrationPhase::Extruding)&&std::uint32_t(now-lastELimitsQuery_)>=1500){if(query("E_LIMITS",""))lastELimitsQuery_=now;return;}
  if(c.phase==CalibrationPhase::Heating){
    if(model_.hotTarget!=c.target||model_.hot<model_.minExtrude||model_.hot<float(c.target)-5)return;
    if(beginHomeReceipt(now))c.phase=CalibrationPhase::Homing;else{c.failed=true;c.cancel=true;}return;
  }
  if(c.phase==CalibrationPhase::Homing||c.phase==CalibrationPhase::Lifting){
    if(motion_.active){
      if(motion_.unknown){c.unknown=true;return;}
      if(motion_.result==4){c.failed=true;c.cancel=true;return;}
      if(motion_.result!=3||!motion_.acknowledged||!finishMotionReceipt(now))return;
      if(model_.homed!=7){c.failed=true;c.cancel=true;return;}
    }
    if(std::fabs(model_.position[2]-80)<=.01f){c.phase=CalibrationPhase::Mark;return;}
    const float delta=std::max(-5.f,std::min(5.f,80-model_.position[2]));
    if(beginMoveReceipt('Z',delta,now))c.phase=CalibrationPhase::Lifting;else{c.failed=true;c.cancel=true;}return;
  }
  if(c.phase==CalibrationPhase::Extruding){
    if(e_.phase==EPhase::Unknown){c.unknown=true;return;}
    if(e_.phase==EPhase::Failed||e_.phase==EPhase::Cancelled){c.failed=true;c.cancel=true;return;}
    if(e_.phase==EPhase::Complete){
      if(!acknowledgeExtruder(now))return;
      c.phase=CalibrationPhase::Cooling;if(!send("TEMP","E,0",now)){c.failed=true;c.cancel=true;}return;
    }
    if(e_.phase!=EPhase::Ready)return;
    if(c.segmentWaiting){if(e_.result!=Ui1Extruder::Done)return;c.completed+=c.dispatched;c.segmentWaiting=false;}
    if(c.completed>=99.999f){if(!endExtruder(now)){c.failed=true;c.cancel=true;}return;}
    const float speed=cappedExtruderSpeed(5,now);
    c.dispatched=std::floor(std::min(100-c.completed,std::min(20.f,std::min(model_.maxESegment,speed*60)))*1000)/1000;
    if(c.dispatched<.1f||!moveExtruder(c.dispatched,speed,now)){c.failed=true;c.cancel=true;return;}c.segmentWaiting=true;return;
  }
  if(c.phase==CalibrationPhase::Cooling){if(model_.hotTarget==0&&!model_.moving)c.phase=CalibrationPhase::Measure;return;}
  if(c.phase==CalibrationPhase::Applying&&c.acknowledged&&motorsFresh(now)&&std::fabs(model_.motors[3]-c.proposal)<.0015f&&(model_.motorRevision!=c.revision||c.proposal==c.oldSteps))c.phase=CalibrationPhase::Applied;
}
bool UiController::finishCalibration(std::uint32_t now){
  if((calibration_.phase!=CalibrationPhase::Complete&&calibration_.phase!=CalibrationPhase::Failed)||pending_||!linkFresh(now)||model_.moving||model_.hotTarget!=0||calibration_.leased||std::uint32_t(now-calibration_.lastStatus)>=1500)return false;
  calibration_=CalibrationSession{};return true;
}
void UiController::tick(std::uint32_t now) {
  if (updating_) return;
  if(settingsWaiting()&&(!linkFresh(now)||std::uint32_t(now-settings_.at)>=5000)){settings_.phase=SettingsPhase::Unknown;notice("Save outcome unknown; no replay");}
  if (model_.stateValid && std::uint32_t(now-model_.lastStateAt) >= StaleMs) {
    if(calibrationExclusive()){calibration_.unknown=true;calibration_.phase=CalibrationPhase::Unknown;}
    if(motion_.active)motion_.unknown=true;
    model_.motorsValid=false;if(pidExclusive())pid_.phase=PidPhase::Unknown;
    model_.featuresValid=false;featuresRequested_=false;cancelFileRead();
    ++guardRevision_;
    guard_=JobGuard{};
    if (extruderExclusive()) e_.phase=EPhase::Unknown;
    // Re-negotiate capabilities after silence/reboot, not just stale positions.
    model_.capsValid = model_.stateValid = model_.infoValid = false;
    invalidateFiles(); model_.jobValid = false;
    model_.fanValid[0] = model_.fanValid[1] = false;
    model_.ratesValid = false;
    model_.eLimitsValid = false;
  }
  if (listRequested_ && std::uint32_t(now-listAt_) >= 5000) {
    listRequested_ = false; model_.filesComplete = false;
    notice("SD listing timed out; refresh manually");
  }
  if (pending_ && std::uint32_t(now-pendingAt_) >= 5000) {
    if(calibrationExclusive()){calibration_.unknown=true;calibration_.phase=CalibrationPhase::Unknown;}
    if(motion_.active)motion_.unknown=true;
    if(pidExclusive())pid_.phase=PidPhase::Unknown;
    ++guardRevision_;
    if (extruderExclusive()) e_.phase=EPhase::Unknown;
    pending_ = false;
    notice("Action reply timeout: outcome unknown; NO automatic replay");
  }
  if(calibrationExclusive()&&!pending_)calibrationTick(now);
  if (pending_) return;
  if(calibrationExclusive()&&linkFresh(now)&&std::uint32_t(now-lastCalibrationQuery_)>=500){if(query("CAL_STATUS",calibration_.token))lastCalibrationQuery_=now;return;}
  if(calibrationExclusive()&&linkFresh(now)&&std::uint32_t(now-lastCalibrationMotor_)>=1000){if(query("MOTION_CFG",""))lastCalibrationMotor_=now;return;}
  if(motion_.active&&linkFresh(now)){
    if(std::uint32_t(now-motion_.started)>180000)motion_.unknown=true;
    if(std::uint32_t(now-lastMotionQuery_)>=500&&query("MOVE_STATUS",motion_.token))lastMotionQuery_=now;
    return;
  }
  if(pidExclusive()&&linkFresh(now)){
    if(std::uint32_t(now-lastPidQuery_)>=500){if(query("PID_STATUS",pid_.token))lastPidQuery_=now;}
    return;
  }
  if(chunk_.waiting&&std::uint32_t(now-chunk_.at)>=3000)cancelFileRead();
  if (extruderExclusive() && (e_.phase==EPhase::Beginning || e_.phase==EPhase::Moving || e_.phase==EPhase::Ending || e_.phase==EPhase::Cancelling) && std::uint32_t(now-e_.startedAt)>=Ui1Extruder::SegmentMs) e_.phase=EPhase::Unknown;
  if (extruderExclusive() && linkFresh(now) && std::uint32_t(now-lastEQuery_)>=250) {
    char payload[48]; std::snprintf(payload,sizeof(payload),"%s,%u",e_.token,unsigned(e_.segment));
    if (query("E_STATUS",payload)) lastEQuery_=now;
    return;
  }
  if (model_.ratesValid && std::uint32_t(now-model_.lastRatesAt) >= 5000) model_.ratesValid = false;
  if (directoryRefresh_ && !listRequested_ && linkFresh(now) && (model_.capabilities & SdCap)) {
    if (list(0,now)) directoryRefresh_ = false;
    return;
  }
  if (!queriesStarted_) {
    if (query("HELLO","1")) { queriesStarted_ = true; lastHello_ = lastQuery_ = lastInfo_ = lastJob_ = lastFans_ = now; }
    return;
  }
  if(linkFresh(now)&&(model_.capabilities&Ui1Controls::JobGuard)&&std::uint32_t(now-lastGuardQuery_)>=500){
    if(requestJobGuard(now))lastGuardQuery_=now;
    return;
  }
  if(linkFresh(now)&&(model_.capabilities&Ui1Controls::JobGuard)&&!featuresRequested_){if(query("FEATURES",""))featuresRequested_=true;return;}
  if (!model_.capsValid && std::uint32_t(now-lastHello_) >= 2000) {
    if (query("HELLO","1")) lastHello_ = now;
  } else if (linkFresh(now) && (model_.capabilities & PrintCap) &&
             (model_.state == PrintState::Printing || model_.state == PrintState::Paused) &&
             std::uint32_t(now-lastJob_) >= 2000) {
    if (query("JOB","")) lastJob_ = now;
  } else if (linkFresh(now) && (model_.capabilities & FanCap) &&
             (fansRefresh_ || (screen_ == Screen::Fans && std::uint32_t(now-lastFans_) >= 2000))) {
    if (query("FANS","")) { lastFans_ = now; fansRefresh_ = false; }
  } else if (linkFresh(now) && (model_.capabilities & Ui1Controls::Rates) &&
             (ratesRefresh_ || std::uint32_t(now-lastRatesQuery_) >= 1500)) {
    if (query("RATES","")) { lastRatesQuery_ = now; ratesRefresh_ = false; }
  } else if (linkFresh(now) && (model_.capabilities & Ui1Controls::ExtruderSession) &&
             std::uint32_t(now-lastELimitsQuery_)>=2000) {
    if (query("E_LIMITS","")) lastELimitsQuery_=now;
  } else if (std::uint32_t(now-lastQuery_) >= 1000) {
    if (query("STATE","")) lastQuery_ = now;
  } else if (model_.capsValid && (model_.capabilities & RevisionCap) && !model_.infoValid &&
             std::uint32_t(now-lastInfo_) >= 1500) {
    if (query("INFO","")) lastInfo_ = now;
  }
}
bool UiController::list(std::uint32_t page, std::uint32_t now) {
  char argument[16]; std::snprintf(argument,sizeof(argument),"%lu",static_cast<unsigned long>(page));
  if (!query("LIST",argument)) { notice("Link busy; listing not requested"); return false; }
  model_.fileCount = 0; model_.filePage = page; model_.fileGenerationValid = false;
  model_.filesComplete = model_.filesTruncated = false; listRequested_ = true;
  listAt_ = now;
  notice("Waiting for motion SD listing"); return true;
}
void UiController::invalidateFiles() {
  model_.filesComplete = model_.fileGenerationValid = false;
  model_.fileCount = 0; listRequested_ = false;
}
bool UiController::isDirectory(const char* payload) const {
  Fields fields(payload);
  std::uint32_t index = 0, generation = 0;
  if (fields.count != 2 || !integer(fields.f[0],index,65535) ||
      !integer(fields.f[1],generation,MaxFileGeneration) || !generation) return false;
  for (unsigned i = 0; i < model_.fileCount; ++i)
    if (model_.files[i].index == index && model_.files[i].generation == generation) return model_.files[i].directory;
  return false;
}
bool UiController::actionAllowed(const char* verb, const char* payload, std::uint32_t now) const {
  if (settingsWaiting()||(calibrationExclusive()&&!calibrationDispatch_)||motion_.active||pidExclusive()||extruderExclusive() || !linkFresh(now) || pending_ || updating_) return false;
  Fields f(payload);
  if (!f.count) return false;
  const auto caps = model_.capabilities;
  const bool idle = model_.state == PrintState::Idle;
  const bool manual = idle && !model_.moving && !motionFeedback_;
  if(eq(verb,"SETTINGS_SAVE")){
    std::uint32_t revision=0;return canSaveSettings(now)&&f.count==2&&Ui1Extruder::token(f.f[0])&&integer(f.f[1],revision,UINT32_MAX)&&revision==model_.motorRevision;
  }
  if(eq(verb,"MOTOR_SET")){
    std::uint32_t revision=0,field=0;float value=0;
    if(!(manual&&motorsFresh(now)&&f.count==4&&Ui1Extruder::token(f.f[0])&&integer(f.f[1],revision,UINT32_MAX)&&revision==model_.motorRevision&&integer(f.f[2],field,12)))return false;
    if(field==12)return homeOffsetEditable(now)&&number(f.f[3],value,0,10);
    return
      number(f.f[3],value,field<4?(field==3?20.f:1.f):field<8?.1f:1.f,field<4?20000.f:model_.motors[field])&&(field<8||value==std::floor(value));
  }
  if(eq(verb,"PSTART_T")){
    std::uint32_t index=0,generation=0;
    if(!model_.featuresValid||!(model_.features&Ui1Features::TaggedLaunch)||!jobGuardFresh(now)||f.count!=3||!Ui1Extruder::token(f.f[0])||!integer(f.f[1],index,65535)||!integer(f.f[2],generation,65535))return false;
    char plain[32];std::snprintf(plain,sizeof(plain),"%lu,%lu",static_cast<unsigned long>(index),static_cast<unsigned long>(generation));return actionAllowed("PSTART",plain,now)&&!isDirectory(plain);
  }
  if(eq(verb,"PSTOP_G")||eq(verb,"ZSTEP_G")){
    std::uint32_t epoch=0;
    if(!jobGuardFresh(now)||f.count!=(eq(verb,"PSTOP_G")?2u:3u)||!Ui1Extruder::token(f.f[0])||!eq(f.f[0],guard_.nonce)||!integer(f.f[1],epoch,UINT32_MAX)||!epoch||epoch!=guard_.epoch)return false;
    if(eq(verb,"PSTOP_G"))return guardedStopAllowed(now);
    float delta=0;return guardedZAllowed(now)&&number(f.f[2],delta,-.1f,.1f)&&delta!=0;
  }
  if (eq(verb,"LOCAL_UART_UPDATE") || eq(verb,"LOCAL_OTA_UPDATE"))
    return f.count == 1 && !*f.f[0] && maintenanceAllowed(now);
  if (eq(verb,"HOME")) {
    unsigned a = 0;
    return (caps & JogCap) && manual && f.count == 1 && (eq(f.f[0],"A") || axis(f.f[0],a,false));
  }
  if (eq(verb,"JOG") || eq(verb,"BABYSTEP")) {
    unsigned a = 0; float distance = 0;
    const bool baby = eq(verb,"BABYSTEP");
    if (f.count != 2 || !axis(f.f[0],a,!baby) ||
        !number(f.f[1],distance,baby ? -0.1f : -20.f,baby ? 0.1f : 20.f) || distance == 0) return false;
    if (baby) return (caps & BabystepCap) && model_.homed == 7 &&
      (((idle || model_.state == PrintState::Paused) && !model_.moving) ||
       model_.state == PrintState::Printing) && !motionFeedback_;
    if (!(caps & JogCap) || !manual) return false;
    if (a == 3) return model_.hot >= model_.minExtrude && model_.minExtrude <= model_.maxHotend &&
      (!(caps & Ui1Controls::Flow) || (caps & Ui1Controls::RawEJog));
    const float target = model_.position[a]+distance;
    const bool trusted = (caps & Ui1Controls::PerAxisJog) ? (model_.homed & (1u << a)) != 0 : model_.homed == 7;
    return trusted && (a != 2 || std::fabs(distance) <= 5.f) && target >= 0 && target <= (a==2?zTravelMax(now):model_.axisMax[a]);
  }
  if (eq(verb,"TRAM")) {
    std::uint32_t corner = 0;
    return (caps & TramCap) && manual && model_.homed == 7 && f.count == 1 &&
      integer(f.f[0],corner,3) && model_.axisMax[0] > 30 && model_.axisMax[1] > 30 &&
      zTravelMax(now) >= 5.2f && model_.position[2]+5.f <= zTravelMax(now);
  }
  if (eq(verb,"TEMP")) {
    float target = 0;
    return (caps & TemperatureCap) && model_.state != PrintState::Fault && !motionFeedback_ &&
      (!idle || !model_.moving) && f.count == 2 &&
      (eq(f.f[0],"E") || eq(f.f[0],"B")) &&
      number(f.f[1],target,0,eq(f.f[0],"E") ? model_.maxHotend : model_.maxBed);
  }
  if (eq(verb,"TEMP_PAIR")) {
    std::uint32_t hot = 0, bed = 0;
    return (caps & TemperatureCap) && (caps & Ui1Controls::ThermalPair) &&
      model_.state != PrintState::Fault && !motionFeedback_ && (!idle || !model_.moving) &&
      f.count == 2 && integer(f.f[0],hot,260) && integer(f.f[1],bed,100) &&
      hot <= model_.maxHotend && bed <= model_.maxBed;
  }
  if (eq(verb,"FLOW")) {
    std::uint32_t percent = 0;
    return (caps & Ui1Controls::Flow) && model_.state != PrintState::Fault && !motionFeedback_ &&
      (!idle || !model_.moving) && f.count == 1 && integer(f.f[0],percent,200) && percent >= 10;
  }
  if (eq(verb,"FEED")) {
    std::uint32_t percent = 0;
    return (caps & PrintCap) && model_.state != PrintState::Fault && !motionFeedback_ &&
      (!idle || !model_.moving) && f.count == 1 &&
      integer(f.f[0],percent,300) && percent >= 10;
  }
  if (eq(verb,"FAN")) {
    std::uint32_t percent = 0;
    return (caps & FanCap) && model_.state != PrintState::Fault && !motionFeedback_ &&
      (!idle || !model_.moving) && f.count == 2 && eq(f.f[0],"0") && integer(f.f[1],percent,100);
  }
  if (eq(verb,"CD")) return (caps & SdCap) && manual && !listRequested_ &&
    f.count == 1 && (eq(f.f[0],"UP") || eq(f.f[0],"ROOT"));
  if (eq(verb,"PSTART")) {
    std::uint32_t index = 0, generation = 0;
    if (!(caps & SdCap) || !(caps & PrintCap) || !manual ||
        !model_.filesComplete || !model_.fileGenerationValid || listRequested_ || f.count != 2 ||
        !integer(f.f[0],index,65535) || !integer(f.f[1],generation,MaxFileGeneration) || !generation ||
        generation != model_.fileGeneration) return false;
    for (unsigned i = 0; i < model_.fileCount; ++i)
      if (model_.files[i].index == index && model_.files[i].generation == generation)
        return model_.files[i].directory || Ui1Features::gcodeName(model_.files[i].name);
    return false;
  }
  if (!(caps & PrintCap) || f.count != 1 || *f.f[0]) return false;
  if (eq(verb,"PAUSE")) return model_.state == PrintState::Printing;
  if (eq(verb,"RESUME")) return model_.state == PrintState::Paused;
  if (eq(verb,"PSTOP")) return model_.state == PrintState::Printing || model_.state == PrintState::Paused;
  return false;
}
bool UiController::send(const char* verb, const char* payload, std::uint32_t now) {
  if (!actionAllowed(verb,payload,now)) { notice("Disabled: stale, busy, capability or safety gate"); return false; }
  // Parent intercepts local maintenance verbs; they are never sent to Marlin.
  if(eq(verb,"SETTINGS_SAVE")){settings_=SettingsSession{};std::memcpy(settings_.token,payload,32);settings_.revision=model_.motorRevision;settings_.at=now;settings_.phase=SettingsPhase::Waiting;}
  if(eq(verb,"MOTOR_SET"))model_.motorsValid=false; // reacquire actual revision/limits; ACK is not readback
  if (!submitMutation(verb,payload)) { if(settingsWaiting())settings_.phase=SettingsPhase::Unknown;notice("Not sent: transport busy or unavailable"); return false; }
  if (eq(verb,"LOCAL_UART_UPDATE") || eq(verb,"LOCAL_OTA_UPDATE")) {
    setUpdating(true); return true;
  }
  copy(pendingVerb_,sizeof(pendingVerb_),verb); pending_ = true; pendingAt_ = now;
  pendingDirectory_ = eq(verb,"PSTART") && isDirectory(payload);
  if (eq(verb,"PSTART") || eq(verb,"PSTART_T") || eq(verb,"CD")) {model_.filesComplete = false;cancelFileRead();} // one-use cache, even if ACK is lost
  if (eq(verb,"TRAM")) {
    std::uint32_t corner = 0; integer(payload,corner,3); tramSentCorner_ = corner;
  }
  motionFeedback_ = motionFeedback_ || motionVerb(verb);
  notice("Request sent; awaiting acceptance, not completion"); return true;
}
bool UiController::requestAction(const char* verb, const char* payload, std::uint32_t now) {
  if (!actionAllowed(verb,payload,now)) { notice("Disabled: stale, busy, capability or safety gate"); return false; }
  if (!needsConfirmation(verb,payload)) return send(verb,payload,now);
  if (screen_ != Screen::Confirm) { returnScreen_ = screen_; returnSelection_ = selection_; }
  copy(confirmVerb_,sizeof(confirmVerb_),verb); copy(confirmPayload_,sizeof(confirmPayload_),payload);
  screen_ = Screen::Confirm; selection_ = 0; editing_ = false;
  notice("Confirm explicitly; default is CANCEL"); return true;
}
bool UiController::requestApprovedAction(const char* verb, const char* payload,
                                         std::uint32_t now, bool accepted) {
  if ((eq(verb,"SETTINGS_SAVE")||eq(verb,"MOTOR_SET")||eq(verb,"PSTOP") || eq(verb,"PSTOP_G") || eq(verb,"LOCAL_UART_UPDATE") || eq(verb,"LOCAL_OTA_UPDATE")) && !accepted) {
    notice("Explicit confirmation required; nothing sent"); return false;
  }
  return send(verb,payload,now);
}
bool UiController::requestFilesPage(std::uint32_t page, std::uint32_t now) {
  return !settingsWaiting()&&!calibrationExclusive()&&!motion_.active&&!pidExclusive()&&!extruderExclusive() && page <= 65535 && linkFresh(now) && !pending_ && !updating_ &&
    (model_.capabilities & SdCap) && list(page,now);
}
bool UiController::requestMotionInfo(std::uint32_t now) {
  return linkFresh(now) && (model_.capabilities & RevisionCap) && query("INFO","");
}
bool UiController::requestMotorConfig(std::uint32_t now){return linkFresh(now)&&model_.featuresValid&&(model_.features&Ui1Guided::MotionSettings)&&query("MOTION_CFG","");}
bool UiController::beginHomeReceipt(std::uint32_t now){if(!model_.featuresValid||!(model_.features&Ui1Guided::MotionReceipt)||!actionAllowed("HOME","A",now))return false;
  MotionSession next;if(!freshIntent(next.token))return false;next.started=now;next.active=true;motion_=next;
  if(!submitMutation("HOME_T",motion_.token)){motion_.unknown=true;return false;}copy(pendingVerb_,sizeof(pendingVerb_),"HOME_T");pending_=true;pendingAt_=now;return true;
}
bool UiController::beginMoveReceipt(char axis,float delta,std::uint32_t now){char plain[32];std::snprintf(plain,sizeof(plain),"%c,%.3f",axis,double(delta));
  if(!model_.featuresValid||!(model_.features&Ui1Guided::MotionReceipt)||!std::strchr("XYZ",axis)||!actionAllowed("JOG",plain,now))return false;
  MotionSession next;if(!freshIntent(next.token))return false;next.started=now;next.active=true;motion_=next;char payload[96];std::snprintf(payload,sizeof(payload),"%s,%s",motion_.token,plain);
  if(!submitMutation("MOVE_T",payload)){motion_.unknown=true;return false;}copy(pendingVerb_,sizeof(pendingVerb_),"MOVE_T");pending_=true;pendingAt_=now;return true;
}
bool UiController::finishMotionReceipt(std::uint32_t now){if((calibrationExclusive()&&!calibrationDispatch_)||!motion_.active||pending_||!linkFresh(now)||model_.moving||model_.state!=PrintState::Idle||(motion_.completedAt&&std::int32_t(model_.lastStateAt-motion_.completedAt)<0))return false;
  if(motion_.unknown){if(!motion_.lastStatus||std::uint32_t(now-motion_.lastStatus)>=3000||(motion_.result!=0&&motion_.result!=3&&motion_.result!=4))return false;}
  else if(!motion_.acknowledged||(motion_.result!=3&&motion_.result!=4))return false;
  motion_=MotionSession{};return true;
}
bool UiController::motorsFresh(std::uint32_t now)const{return linkFresh(now)&&model_.featuresValid&&(model_.features&Ui1Guided::MotionSettings)&&model_.motorsValid&&std::uint32_t(now-model_.lastMotorsAt)<5000;}
bool UiController::setMotor(unsigned field,float value,std::uint32_t revision,std::uint32_t now,bool accepted){
  if(!accepted||field>=13||!std::isfinite(value))return false;
  char token[33];if(!freshIntent(token))return false;char payload[96];std::snprintf(payload,sizeof(payload),"%s,%lu,%u,%.3f",token,static_cast<unsigned long>(revision),field,double(value));return requestApprovedAction("MOTOR_SET",payload,now,true);
}
bool UiController::coldIdleAllowed(std::uint32_t now)const{return maintenanceAllowed(now)&&model_.hot>=0&&model_.hot<=35&&model_.bed>=0&&model_.bed<=35;}
bool UiController::homeOffsetEditable(std::uint32_t now)const{return homeOffsetFresh(now)&&coldIdleAllowed(now);}
float UiController::zTravelMax(std::uint32_t now)const{
  if(model_.featuresValid&&(model_.features&Ui1Guided::HomeOffset))return homeOffsetFresh(now)?model_.effectiveZmax:-1;
  return model_.axisMax[2];
}
bool UiController::canSaveSettings(std::uint32_t now)const{return coldIdleAllowed(now)&&motorsFresh(now)&&(model_.features&Ui1Guided::PersistentSettings);}
bool UiController::saveSettings(std::uint32_t revision,std::uint32_t now,bool accepted){
  if(!accepted||!canSaveSettings(now)||revision!=model_.motorRevision)return false;
  char token[33],payload[64];if(!freshIntent(token))return false;
  std::snprintf(payload,sizeof(payload),"%s,%lu",token,static_cast<unsigned long>(revision));return requestApprovedAction("SETTINGS_SAVE",payload,now,true);
}
void UiController::settingsResolve(std::uint32_t now){
  if(!settingsWaiting()||!settings_.acknowledged||!settings_.replied)return;
  if(!linkFresh(now)||std::uint32_t(now-settings_.at)>=5000){settings_.phase=SettingsPhase::Unknown;return;}
  settings_.phase=settings_.success?SettingsPhase::Saved:SettingsPhase::Failed;settings_.at=now;
  notice(settings_.success?"Saved":"Save failed; retry explicitly");
}
bool UiController::canStartPid(std::uint32_t now)const{return coldIdleAllowed(now)&&model_.featuresValid&&(model_.features&Ui1Guided::PidTune);}
bool UiController::pidSend(const char* verb,const char* payload,PidPhase phase,std::uint32_t now){
  pid_.phase=phase;pid_.acknowledged=false;pid_.at=now;if(eq(verb,"PID_APPLY"))model_.motorsValid=false;if(!sink_.submit(verb,payload)){pid_.phase=PidPhase::Unknown;notice("PID outcome unknown; no replay");return false;}copy(pendingVerb_,sizeof(pendingVerb_),verb);pending_=true;pendingAt_=now;return true;
}
bool UiController::startPid(bool bed,unsigned target,std::uint32_t now){if(!canStartPid(now)||!target||target>(bed?model_.maxBed:model_.maxHotend)||target>(bed?100u:260u))return false;
  PidSession next;if(!freshIntent(next.token))return false;next.bed=bed;next.target=target;pid_=next;char payload[64];std::snprintf(payload,sizeof(payload),"%s,%c,%u",pid_.token,bed?'B':'E',target);return pidSend("PID_START",payload,PidPhase::Starting,now);
}
bool UiController::cancelPid(std::uint32_t now){return pidExclusive()&&!pending_&&!updating_&&linkFresh(now)&&pidSend("PID_CANCEL",pid_.token,PidPhase::Closing,now);}
bool UiController::applyPid(std::uint32_t now,bool accepted){return accepted&&pid_.phase==PidPhase::Ready&&pid_.leased&&!pending_&&!updating_&&linkFresh(now)&&std::uint32_t(now-pid_.lastStatusAt)<3000&&pidSend("PID_APPLY",pid_.token,PidPhase::Applying,now);}
bool UiController::closePid(std::uint32_t now){return pidExclusive()&&pid_.phase!=PidPhase::Starting&&pid_.phase!=PidPhase::Running&&!pending_&&!updating_&&linkFresh(now)&&pidSend("PID_END",pid_.token,PidPhase::Closing,now);}
bool UiController::acknowledgePid(std::uint32_t now){if(!pidExclusive()||pending_||!linkFresh(now)||model_.state!=PrintState::Idle||model_.moving||pid_.leased||(pid_.phase!=PidPhase::Cancelled&&pid_.phase!=PidPhase::Failed&&pid_.phase!=PidPhase::Applied&&pid_.phase!=PidPhase::Complete&&pid_.phase!=PidPhase::Unknown))return false;
  if(pid_.phase==PidPhase::Unknown&&(!pid_.lastStatusAt||std::uint32_t(now-pid_.lastStatusAt)>=3000||pid_.result!=Ui1Guided::Unknown))return false; // reconcile ownership, never guess from an old idle STATE
  pid_=PidSession{};return true;}
void UiController::pidResolve(){if(!pid_.acknowledged||pid_.phase==PidPhase::Unknown)return;
  if(pid_.result==Ui1Guided::Done&&(pid_.phase==PidPhase::Starting||pid_.phase==PidPhase::Running))pid_.phase=PidPhase::Ready;
  else if((pid_.result==Ui1Guided::Running||pid_.result==Ui1Guided::Pending)&&(pid_.phase==PidPhase::Starting||pid_.phase==PidPhase::Running))pid_.phase=PidPhase::Running;
  else if(pid_.result==Ui1Guided::Cancelled)pid_.phase=PidPhase::Cancelled;
  else if(pid_.result==Ui1Guided::Failed)pid_.phase=PidPhase::Failed;
  else if(pid_.result==Ui1Guided::Closed&&pid_.phase!=PidPhase::Applied)pid_.phase=pid_.phase==PidPhase::Applying?PidPhase::Applied:PidPhase::Complete;
}
bool UiController::requestRates(std::uint32_t now) {
  return linkFresh(now) && (model_.capabilities & Ui1Controls::Rates) && query("RATES","");
}
bool UiController::requestFileChunk(std::uint32_t index,std::uint32_t generation,std::uint32_t offset,const char* token,std::uint32_t now){
   if(calibrationExclusive()||motion_.active||!model_.featuresValid||!(model_.features&Ui1Features::FileRead)||!(model_.capabilities&SdCap)||!linkFresh(now)||updating_||pending_||pidExclusive()||extruderExclusive()||motionFeedback_||chunk_.waiting||model_.state!=PrintState::Idle||model_.moving||!model_.filesComplete||!model_.fileGenerationValid||generation!=model_.fileGeneration||!Ui1Extruder::token(token))return false;
  bool found=false;for(unsigned i=0;i<model_.fileCount;++i)found=found||(model_.files[i].index==index&&model_.files[i].generation==generation&&!model_.files[i].directory);if(!found)return false;
  char payload[96];std::snprintf(payload,sizeof(payload),"%s,%lu,%lu,%lu",token,static_cast<unsigned long>(index),static_cast<unsigned long>(generation),static_cast<unsigned long>(offset));
  FileChunk next;copy(next.token,sizeof(next.token),token);next.index=index;next.generation=generation;next.offset=offset;next.at=now;next.waiting=true;
  if(!query("F_READ",payload))return false;
  chunk_=next;return true;
}
bool UiController::extruderLimitsFresh(std::uint32_t now) const {
  return linkFresh(now) && (model_.capabilities & Ui1Controls::ExtruderSession) && model_.eLimitsValid &&
    std::uint32_t(now-model_.lastELimitsAt)<5000;
}
bool UiController::canBeginExtruder(std::uint32_t now) const {
  return !settingsWaiting()&&(!calibrationExclusive()||calibrationDispatch_)&&!motion_.active&&!pidExclusive()&&!extruderExclusive() && !pending_ && !updating_ && !motionFeedback_ && extruderLimitsFresh(now) &&
    (model_.capabilities & Ui1Controls::RawEJog) && model_.state==PrintState::Idle && !model_.moving &&
    model_.hot>=model_.minExtrude && model_.minExtrude<=model_.maxHotend&&cappedExtruderSpeed(model_.maxEFeed,now)>=0.1f;
}
float UiController::cappedExtruderSpeed(float desired,std::uint32_t now)const{
  if(!extruderLimitsFresh(now)||!std::isfinite(desired)||desired<=0)return 0;
  // Floor to the wire's 0.001mm/s precision: rounding must never exceed a limit.
  return std::floor(std::min(100.f,std::min(desired,model_.maxEFeed))*1000.f)/1000.f;
}
bool UiController::eSend(const char* verb, const char* payload, EPhase phase, std::uint32_t now) {
  e_.phase=phase; e_.acknowledged=false; e_.result=Ui1Extruder::Unknown; e_.startedAt=now;
  if (!submitMutation(verb,payload)) { e_.phase=EPhase::Unknown; notice("Extrusion outcome unknown; no replay"); return false; }
  copy(pendingVerb_,sizeof(pendingVerb_),verb); pending_=true; pendingAt_=now; return true;
}
void UiController::eResolve() {
  if (!e_.acknowledged || e_.phase==EPhase::Unknown) return;
  if (e_.result==Ui1Extruder::Ready || e_.result==Ui1Extruder::Done) {
    if (e_.phase!=EPhase::Cancelling && e_.phase!=EPhase::Ending) e_.phase=EPhase::Ready;
  } else if (e_.result==Ui1Extruder::Cancelled) e_.phase=EPhase::Cancelled;
  else if (e_.result==Ui1Extruder::Failed) e_.phase=EPhase::Failed;
  else if (e_.result==Ui1Extruder::Closed) e_.phase=EPhase::Complete;
}
bool UiController::beginExtruder(std::uint32_t now) {
  if (!canBeginExtruder(now)) return false;
  ESession next;
  if (!sink_.motionIntent(next.token) || !Ui1Extruder::token(next.token)) { notice("No fresh extrusion intent available"); return false; }
  e_=next;
  return eSend("E_BEGIN",e_.token,EPhase::Beginning,now);
}
bool UiController::moveExtruder(float distance, float speed, std::uint32_t now) {
  if ((calibrationExclusive()&&!calibrationDispatch_)||e_.phase!=EPhase::Ready || !e_.leased || pending_ || updating_ || !linkFresh(now) || model_.state!=PrintState::Idle ||
      model_.hot<model_.minExtrude || !std::isfinite(distance) || !std::isfinite(speed) || std::fabs(distance)<0.1f ||
       std::fabs(distance)>20 || speed<0.1f || speed>100 || e_.segment==65535) return false;
  speed=cappedExtruderSpeed(speed,now);
  if(speed<0.1f||std::fabs(distance)>model_.maxESegment||std::fabs(distance)/speed>60)return false;
  char payload[80]; ++e_.segment;
  e_.dispatchedSpeed=speed;
  std::snprintf(payload,sizeof(payload),"%s,%u,%.3f,%.3f",e_.token,unsigned(e_.segment),double(distance),double(speed));
  return eSend("E_MOVE",payload,EPhase::Moving,now);
}
bool UiController::endExtruder(std::uint32_t now) {
  return (!calibrationExclusive()||calibrationDispatch_)&&e_.phase==EPhase::Ready && e_.leased && !pending_ && !updating_ && linkFresh(now) && eSend("E_END",e_.token,EPhase::Ending,now);
}
bool UiController::cancelExtruder(std::uint32_t now) {
  if ((calibrationExclusive()&&!calibrationDispatch_)||!extruderExclusive() || pending_ || updating_ || !linkFresh(now) || e_.phase==EPhase::Cancelling) return false;
  return eSend("E_CANCEL",e_.token,EPhase::Cancelling,now);
}
bool UiController::acknowledgeExtruder(std::uint32_t now) {
  if ((calibrationExclusive()&&!calibrationDispatch_)||pending_ || !linkFresh(now) || model_.state!=PrintState::Idle || model_.moving || e_.leased ||
      (e_.phase!=EPhase::Complete && e_.phase!=EPhase::Cancelled && e_.phase!=EPhase::Failed && e_.phase!=EPhase::Unknown)) return false;
  e_=ESession{}; return true;
}
void UiController::transportUncertain(const char* text) {
  if(settingsWaiting()){settings_.phase=SettingsPhase::Unknown;pending_=false;}
  if(calibrationExclusive()){calibration_.unknown=true;calibration_.phase=CalibrationPhase::Unknown;pending_=false;}
  if(motion_.active){motion_.unknown=true;pending_=false;}
  if(pidExclusive()){pid_.phase=PidPhase::Unknown;pending_=false;}
  ++guardRevision_;guard_.valid=false;
  if (extruderExclusive()) { e_.phase=EPhase::Unknown; pending_=false; }
  notice(text);
}
bool UiController::jobGuardFresh(std::uint32_t now)const{
  return linkFresh(now)&&(model_.capabilities&Ui1Controls::JobGuard)&&guard_.valid&&Ui1Extruder::token(guard_.nonce)&&std::uint32_t(now-guard_.lastAt)<1500;
}
bool UiController::requestJobGuard(std::uint32_t now){
  if(!linkFresh(now)||!(model_.capabilities&Ui1Controls::JobGuard)||updating_||pending_)return false;
  if(*guard_.challenge&&std::uint32_t(now-guardBindingAt_)>=2000){guard_=JobGuard{};++guardRevision_;} // reboot during handshake: restart binding, never replay a mutation
  if(!*guard_.nonce&&!freshIntent(guard_.nonce))return false;
  char payload[80];const bool bind=*guard_.challenge;
  if(bind)std::snprintf(payload,sizeof(payload),"%s,%s",guard_.challenge,guard_.nonce);else copy(payload,sizeof(payload),guard_.nonce);
  return query(bind?"JOB_BIND":"JOB_GUARD",payload);
}
bool UiController::guardedStopAllowed(std::uint32_t now)const{
  return jobGuardFresh(now)&&(model_.capabilities&PrintCap)&&guard_.media&&!guard_.stopping&&!pending_&&!updating_&&!extruderExclusive()&&
    (guard_.state==PrintState::Printing||guard_.state==PrintState::Paused)&&(model_.state==PrintState::Printing||model_.state==PrintState::Paused);
}
bool UiController::guardedZAllowed(std::uint32_t now)const{
  return jobGuardFresh(now)&&(model_.capabilities&BabystepCap)&&!guard_.stopping&&!pending_&&!updating_&&!extruderExclusive()&&!motionFeedback_&&model_.homed==7&&
    (guard_.state==PrintState::Printing||guard_.state==PrintState::Paused)&&(model_.state==PrintState::Printing||(model_.state==PrintState::Paused&&!model_.moving));
}
bool UiController::guardedStop(const char* nonce,std::uint32_t epoch,bool accepted,std::uint32_t now){
  if(!nonce||!Ui1Extruder::token(nonce)||!accepted)return false;
  char payload[64];std::snprintf(payload,sizeof(payload),"%s,%lu",nonce,static_cast<unsigned long>(epoch));return requestApprovedAction("PSTOP_G",payload,now,true);
}
bool UiController::guardedZ(const char* nonce,std::uint32_t epoch,float delta,std::uint32_t now){
  if(!nonce||!Ui1Extruder::token(nonce)||!std::isfinite(delta))return false;
  char payload[80];std::snprintf(payload,sizeof(payload),"%s,%lu,%.3f",nonce,static_cast<unsigned long>(epoch),double(delta));return requestApprovedAction("ZSTEP_G",payload,now);
}
bool UiController::confirm(bool yes, std::uint32_t now) {
  if (screen_ != Screen::Confirm || !*confirmVerb_) return false;
  screen_ = returnScreen_; selection_ = returnSelection_;
  const bool result = yes ? send(confirmVerb_,confirmPayload_,now) : true;
  confirmVerb_[0] = 0;
  if (!yes) notice("Cancelled; nothing sent");
  return result;
}

void UiController::open(Screen screen, std::uint32_t now) {
  if (screen == Screen::Confirm) return;
  screen_ = screen; selection_ = 0; editing_ = false;
  if (screen == Screen::Temperature) {
    hotEdit_ = std::min(int(model_.hotTarget),int(model_.maxHotend));
    bedEdit_ = std::min(int(model_.bedTarget),int(model_.maxBed));
  }
  if (screen == Screen::Fans) fanEdit_ = model_.fanValid[0] ? model_.fanTarget[0] : 0;
  if (screen == Screen::Files && linkFresh(now) && (model_.capabilities & SdCap)) list(0,now);
}
void UiController::back(std::uint32_t now) {
  Screen parent = Screen::Main;
  unsigned selected = 0;
  switch (screen_) {
    case Screen::Main: parent = Screen::Status; break;
    case Screen::Status: selected = 3; break;
    case Screen::Prepare: break;
    case Screen::PrintMenu: selected = 1; break;
    case Screen::Settings: selected = 2; break;
    case Screen::Home: parent = Screen::Prepare; break;
    case Screen::Jog: parent = Screen::Prepare; selected = 1; break;
    case Screen::Temperature: parent = Screen::Prepare; selected = 2; break;
    case Screen::Extrude: parent = Screen::Prepare; selected = 3; break;
    case Screen::Tram: parent = Screen::Prepare; selected = 4; break;
    case Screen::Files: parent = Screen::PrintMenu; break;
    case Screen::Print: parent = Screen::PrintMenu; selected = 1; break;
    case Screen::Babystep: parent = Screen::PrintMenu; selected = 2; break;
    case Screen::Fans: parent = Screen::Settings; break;
    case Screen::Info: parent = Screen::Settings; selected = 1; break;
    case Screen::Maintenance: parent = Screen::Settings; selected = 2; break;
    case Screen::Confirm: confirm(false,now); return;
  }
  open(parent,now); selection_ = selected;
}
unsigned UiController::itemCount() const {
  switch (screen_) {
    case Screen::Status: return 1;
    case Screen::Main: return 4;
    case Screen::Prepare: return 6;
    case Screen::PrintMenu: return 4;
    case Screen::Settings: return 4;
    case Screen::Home: return 5;
    case Screen::Jog: return 5;
    case Screen::Temperature: return 5;
    case Screen::Extrude: return 6;
    case Screen::Babystep: return 5;
    case Screen::Tram: return 6;
    case Screen::Files: return 6+model_.fileCount;
    case Screen::Print: return 5;
    case Screen::Info: return 2;
    case Screen::Maintenance: return 3;
    case Screen::Confirm: return 2;
    case Screen::Fans: return 5;
  }
  return 0;
}
void UiController::item(unsigned index, char* label, std::size_t size, bool& enabled,
                        std::uint32_t now) const {
  enabled = true;
  char payload[32]{};
  const char* verb = nullptr;
  const char* name = nullptr;
  switch (screen_) {
    case Screen::Status: name = "Open menu"; break;
    case Screen::Main: {
      static const char* const names[] = {"Prepare >", "Print >", "Settings >", "Status / Back"};
      if (index < 4) name = names[index];
      break;
    }
    case Screen::Prepare: {
      static const char* const names[] = {"Home axes", "Jog axes", "Temperatures", "Filament load / unload / jog",
        "Four-corner screw leveling", "Back to Main"};
      if (index < 6) name = names[index];
      break;
    }
    case Screen::PrintMenu: {
      static const char* const names[] = {"Motion SD files", "Current print / pause / resume / speed", "True XYZ babystep", "Back to Main"};
      if (index < 4) name = names[index];
      break;
    }
    case Screen::Settings: {
      static const char* const names[] = {"Fans / thermal floor", "Revision information", "Maintenance / updates", "Back to Main"};
      if (index < 4) name = names[index];
      break;
    }
    case Screen::Home:
      if (index < 4) { std::snprintf(label,size,"Home %s",index == 0 ? "ALL" : axes[index-1]); verb = "HOME"; copy(payload,sizeof(payload),index == 0 ? "A" : axes[index-1]); }
      else name = "Back to Prepare";
      break;
    case Screen::Jog:
      if (index == 0) std::snprintf(label,size,"Axis: %s",axes[jogAxis_]);
      else if (index == 1) std::snprintf(label,size,"Step: %.2f mm",double(jogDistance(jogAxis_,jogStep_)));
      else if (index < 4) { const float d = jogDistance(jogAxis_,jogStep_)*(index == 2 ? -1 : 1); std::snprintf(label,size,"Jog %s %+.2f mm",axes[jogAxis_],double(d)); std::snprintf(payload,sizeof(payload),"%s,%.2f",axes[jogAxis_],double(d)); verb = "JOG"; }
      else name = "Back to Prepare";
      break;
    case Screen::Temperature:
      if (index < 2) std::snprintf(label,size,"%s target: %d C%s",index ? "Bed" : "Hotend",index ? bedEdit_ : hotEdit_,editing_ && selection_ == index ? " [TURN, CLICK APPLY]" : " [CLICK EDIT]");
      else if (index < 4) { name = index == 2 ? "Hotend OFF" : "Bed OFF"; verb = "TEMP"; copy(payload,sizeof(payload),index == 2 ? "E,0" : "B,0"); }
      else name = "Back to Prepare";
      if (index < 2) { verb = "TEMP"; std::snprintf(payload,sizeof(payload),"%s,%d",index ? "B" : "E",index ? bedEdit_ : hotEdit_); }
      break;
    case Screen::Extrude:
      if (index == 0) std::snprintf(label,size,"Distance: %.0f mm (max 20/request)",double(extrudeSteps[extrudeStep_]));
      else if (index < 5) {
        const float distance = index == 1 ? extrudeSteps[extrudeStep_] : index == 2 ? -extrudeSteps[extrudeStep_] : index == 3 ? -1.f : 1.f;
        std::snprintf(label,size,"%s: %+.0f mm",index == 1 ? "Load" : index == 2 ? "Unload" : "Jog E",double(distance));
        std::snprintf(payload,sizeof(payload),"E,%.2f",double(distance)); verb = "JOG";
      } else name = "Back to Prepare";
      break;
    case Screen::Babystep:
      if (index == 0) std::snprintf(label,size,"Axis: %s (true physical babystep)",axes[babyAxis_]);
      else if (index == 1) std::snprintf(label,size,"Increment: %.2f mm",double(babySteps[babyStep_]));
      else if (index < 4) { const float d = babySteps[babyStep_]*(index == 2 ? -1 : 1); std::snprintf(label,size,"Babystep %s %+.2f mm",axes[babyAxis_],double(d)); std::snprintf(payload,sizeof(payload),"%s,%.2f",axes[babyAxis_],double(d)); verb = "BABYSTEP"; }
      else name = "Back to Print";
      break;
    case Screen::Tram:
      if (index < 4) {
        static const char* const corners[] = {"Front left", "Front right", "Rear right", "Rear left"};
        std::snprintf(label,size,"Corner %u: %s%s",index,corners[index],index == tramCorner_ ? " [NEXT]" : "");
        std::snprintf(payload,sizeof(payload),"%u",index); verb = "TRAM";
      } else name = index == 4 ? "Start / next corner (lift 5, inset 15, Z0.20)" : "Back to Prepare";
      if (index == 4) { verb = "TRAM"; std::snprintf(payload,sizeof(payload),"%u",tramCorner_); }
      break;
    case Screen::Files:
      if (index < 3) {
        name = index == 0 ? "Refresh page" : index == 1 ? "Previous page" : "Next page";
        enabled = linkFresh(now) && (model_.capabilities & SdCap) && !pending_ && !updating_ && !listRequested_;
        if (index == 1) enabled = enabled && model_.filePage > 0;
        if (index == 2) enabled = enabled && model_.filesComplete && model_.filePage < 65535 &&
          (std::uint64_t(model_.filePage)+1)*FilePageSize < model_.fileTotal;
      } else if (index < 3u+model_.fileCount) {
        const auto& file = model_.files[index-3];
        std::snprintf(label,size,"%s%s",file.directory ? "Open [DIR]: " : "Print: ",file.name);
        std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file.index),static_cast<unsigned long>(file.generation)); verb = "PSTART";
      } else if (index < 5u+model_.fileCount) {
        name = index == 3u+model_.fileCount ? "Parent directory" : "SD root directory";
        verb = "CD"; copy(payload,sizeof(payload),index == 3u+model_.fileCount ? "UP" : "ROOT");
      } else name = "Back to Print";
      break;
    case Screen::Print:
      if (index < 3) { name = index == 0 ? "Pause print" : index == 1 ? "Resume print" : "STOP print"; verb = index == 0 ? "PAUSE" : index == 1 ? "RESUME" : "PSTOP"; }
      else if (index == 3) { std::snprintf(label,size,"Set speed: %d%%%s",feedEdit_,editing_ ? " [TURN, CLICK APPLY]" : " [CLICK EDIT]"); verb = "FEED"; std::snprintf(payload,sizeof(payload),"%d",feedEdit_); }
      else name = "Back to Print menu";
      break;
    case Screen::Info: name = index == 0 ? "Query motion revision" : "Back to Settings"; if (index == 0) enabled = linkFresh(now) && (model_.capabilities & RevisionCap) && !pending_ && !updating_; break;
    case Screen::Maintenance:
      name = index == 0 ? "Enable authenticated UART update" : index == 1 ? "Enable authenticated OTA update" : "Back to Settings";
      if (index < 2) verb = index == 0 ? "LOCAL_UART_UPDATE" : "LOCAL_OTA_UPDATE";
      break;
    case Screen::Confirm:
      name = index == 0 ? "CANCEL (nothing sent)" : "YES, send once";
      if (index == 1) enabled = actionAllowed(confirmVerb_,confirmPayload_,now);
      break;
    case Screen::Fans:
      if (index == 0) {
        std::snprintf(label,size,"Set combined PB8 request: %d%%%s",fanEdit_,editing_ ? " [TURN, CLICK APPLY]" : " [CLICK EDIT]");
        verb = "FAN"; std::snprintf(payload,sizeof(payload),"0,%d",fanEdit_);
      } else if (index == 1) { name = "Request OFF (0%); 40% hot floor remains"; verb = "FAN"; copy(payload,sizeof(payload),"0,0"); }
      else if (index == 2) { name = "Thermostat: 40% minimum at 50 C [READ ONLY]"; enabled = false; }
      else if (index == 3) { name = "Chassis: PB3 controller fan [NO UI CONTROL]"; enabled = false; }
      else name = "Back to Settings";
      break;
  }
  if (name) copy(label,size,name);
  if (verb) enabled = enabled && actionAllowed(verb,payload,now);
}

void UiController::adjust(int delta) {
  const std::int64_t amount = std::int64_t(delta)*5;
  if (screen_ == Screen::Temperature) {
    int& target = selection_ == 0 ? hotEdit_ : bedEdit_;
    target = int(std::max<std::int64_t>(0,std::min<std::int64_t>(
      selection_ == 0 ? int(model_.maxHotend) : int(model_.maxBed),std::int64_t(target)+amount)));
  } else if (screen_ == Screen::Print) {
    feedEdit_ = int(std::max<std::int64_t>(10,std::min<std::int64_t>(300,std::int64_t(feedEdit_)+amount)));
  } else if (screen_ == Screen::Fans && selection_ == 0) {
    fanEdit_ = int(std::max<std::int64_t>(0,std::min<std::int64_t>(100,std::int64_t(fanEdit_)+amount)));
  }
}
void UiController::activate(std::uint32_t now) {
  char label[71]{}; bool enabled;
  item(selection_,label,sizeof(label),enabled,now);
  if (!enabled) { notice("Disabled: stale, busy, capability or safety gate"); return; }
  char payload[32]{};
  switch (screen_) {
    case Screen::Status: open(Screen::Main,now); return;
    case Screen::Main: {
      static const Screen screens[] = {Screen::Prepare,Screen::PrintMenu,Screen::Settings,Screen::Status};
      open(screens[selection_],now); return;
    }
    case Screen::Prepare: {
      static const Screen screens[] = {Screen::Home,Screen::Jog,Screen::Temperature,Screen::Extrude,Screen::Tram};
      if (selection_ < 5) open(screens[selection_],now); else back(now);
      return;
    }
    case Screen::PrintMenu: {
      static const Screen screens[] = {Screen::Files,Screen::Print,Screen::Babystep};
      if (selection_ < 3) open(screens[selection_],now); else back(now);
      return;
    }
    case Screen::Settings: {
      static const Screen screens[] = {Screen::Fans,Screen::Info,Screen::Maintenance};
      if (selection_ < 3) open(screens[selection_],now); else back(now);
      return;
    }
    case Screen::Home:
      if (selection_ < 4) requestAction("HOME",selection_ == 0 ? "A" : axes[selection_-1],now);
      else back(now);
      return;
    case Screen::Jog:
      if (selection_ == 0) jogAxis_ = (jogAxis_+1)%3;
      else if (selection_ == 1) jogStep_ = (jogStep_+1)%3;
      else if (selection_ < 4) { std::snprintf(payload,sizeof(payload),"%s,%.2f",axes[jogAxis_],double(jogDistance(jogAxis_,jogStep_)*(selection_ == 2 ? -1 : 1))); requestAction("JOG",payload,now); }
      else back(now);
      return;
    case Screen::Temperature:
      if (selection_ < 2 && !editing_) { editing_ = true; return; }
      if (selection_ < 4) { std::snprintf(payload,sizeof(payload),"%s,%d",selection_ == 0 || selection_ == 2 ? "E" : "B",selection_ < 2 ? (selection_ ? bedEdit_ : hotEdit_) : 0); editing_ = false; requestAction("TEMP",payload,now); }
      else back(now);
      return;
    case Screen::Extrude:
      if (selection_ == 0) extrudeStep_ = (extrudeStep_+1)%4;
      else if (selection_ < 5) { const float d = selection_ == 1 ? extrudeSteps[extrudeStep_] : selection_ == 2 ? -extrudeSteps[extrudeStep_] : selection_ == 3 ? -1.f : 1.f; std::snprintf(payload,sizeof(payload),"E,%.2f",double(d)); requestAction("JOG",payload,now); }
      else back(now);
      return;
    case Screen::Babystep:
      if (selection_ == 0) babyAxis_ = (babyAxis_+1)%3;
      else if (selection_ == 1) babyStep_ = (babyStep_+1)%3;
      else if (selection_ < 4) { std::snprintf(payload,sizeof(payload),"%s,%.2f",axes[babyAxis_],double(babySteps[babyStep_]*(selection_ == 2 ? -1 : 1))); requestAction("BABYSTEP",payload,now); }
      else back(now);
      return;
    case Screen::Tram:
      if (selection_ < 5) { std::snprintf(payload,sizeof(payload),"%u",selection_ == 4 ? tramCorner_ : selection_); requestAction("TRAM",payload,now); }
      else back(now);
      return;
    case Screen::Files:
      if (selection_ < 3) list(selection_ == 0 ? model_.filePage : selection_ == 1 ? model_.filePage-1 : model_.filePage+1,now);
      else if (selection_ < 3u+model_.fileCount) {
        const auto& file = model_.files[selection_-3];
        std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file.index),static_cast<unsigned long>(file.generation));
        requestAction("PSTART",payload,now);
      } else if (selection_ < 5u+model_.fileCount) requestAction("CD",selection_ == 3u+model_.fileCount ? "UP" : "ROOT",now);
      else back(now);
      return;
    case Screen::Print:
      if (selection_ < 3) requestAction(selection_ == 0 ? "PAUSE" : selection_ == 1 ? "RESUME" : "PSTOP","",now);
      else if (selection_ == 3) {
        if (!editing_) { editing_ = true; return; }
        editing_ = false; std::snprintf(payload,sizeof(payload),"%d",feedEdit_); requestAction("FEED",payload,now);
      } else back(now);
      return;
    case Screen::Info:
      if (selection_ == 0) query("INFO",""); else back(now);
      return;
    case Screen::Maintenance:
      if (selection_ < 2) requestAction(selection_ == 0 ? "LOCAL_UART_UPDATE" : "LOCAL_OTA_UPDATE","",now);
      else back(now);
      return;
    case Screen::Confirm: confirm(selection_ == 1,now); return;
    case Screen::Fans:
      if (selection_ == 0 && !editing_) { editing_ = true; return; }
      if (selection_ < 2) {
        std::snprintf(payload,sizeof(payload),"0,%d",selection_ == 0 ? fanEdit_ : 0);
        editing_ = false; requestAction("FAN",payload,now);
      } else if (selection_ == 4) back(now);
      return;
  }
}
void UiController::onEncoder(int delta, std::uint8_t events, std::uint32_t now) {
  if (updating_) return;
  if (events & LongPress) {
    if (screen_ == Screen::Confirm) confirm(false,now);
    else if (editing_) { editing_ = false; notice("Edit cancelled; nothing sent"); }
    else back(now);
    return;
  }
  if (editing_) adjust(delta);
  else if (delta) {
    if (screen_ == Screen::Status) open(Screen::Main,now);
    const auto count = itemCount();
    if (count) selection_ = unsigned(std::max<std::int64_t>(0,std::min<std::int64_t>(count-1,std::int64_t(selection_)+delta)));
  }
  if (events & Click) activate(now);
}

bool UiController::paint(Painter& painter, std::uint32_t now) {
  Row rows[15];
  const bool fresh = linkFresh(now);
  std::snprintf(rows[0].text,sizeof(rows[0].text),"MPSM V2 | %s | %s%s",states[unsigned(model_.state)],
    updating_ ? "MAINTENANCE" : fresh ? "LINK OK" : "STALE / NEW BRIDGE REQUIRED",
    pending_ ? " | WAIT ACK" : model_.moving ? " | MOVING" : motionFeedback_ ? " | WAIT STATE" : "");
  rows[0].style = fresh && !updating_ ? RowStyle::Title : RowStyle::Warning;
  std::snprintf(rows[1].text,sizeof(rows[1].text),"HOT %.1f/%.0f C  BED %.1f/%.0f C  %u%%  TIME %lu:%02lu",double(model_.hot),double(model_.hotTarget),double(model_.bed),double(model_.bedTarget),unsigned(model_.progress),static_cast<unsigned long>(model_.elapsed/60),static_cast<unsigned long>(model_.elapsed%60));
  std::snprintf(rows[2].text,sizeof(rows[2].text),"STATE X%.2f Y%.2f Z%.2f E%.2f  HOMED %c%c%c",double(model_.position[0]),double(model_.position[1]),double(model_.position[2]),double(model_.position[3]),model_.homed&1 ? 'X' : '-',model_.homed&2 ? 'Y' : '-',model_.homed&4 ? 'Z' : '-');
  static const char* const titles[] = {"Status", "Main", "Prepare / Home", "Prepare / Jog", "Prepare / Temperature", "Prepare / Filament", "Print / Babystep", "Prepare / Screw leveling", "Print / Motion SD", "Print / Current job", "Settings / Revisions", "Settings / Maintenance", "Confirm", "Settings / Fans", "Main / Prepare", "Main / Print", "Main / Settings"};
  if (screen_ == Screen::Confirm) {
    if (eq(confirmVerb_,"PSTART")) std::snprintf(rows[3].text,sizeof(rows[3].text),"CONFIRM %s: %.21s",isDirectory(confirmPayload_) ? "OPEN DIRECTORY" : "START PRINT",confirmPayload_);
    else if (eq(confirmVerb_,"FAN")) std::snprintf(rows[3].text,sizeof(rows[3].text),"CONFIRM combined PB8 REQUEST %.10s; hot floor stays active",confirmPayload_);
    else std::snprintf(rows[3].text,sizeof(rows[3].text),"CONFIRM %.20s %.40s",confirmVerb_,confirmPayload_);
  }
  else if (screen_ == Screen::Tram) copy(rows[3].text,sizeof(rows[3].text),"Screw routine: lift 5mm, inset 15mm, paper Z0.20; wait STATE");
  else if (screen_ == Screen::Files) std::snprintf(rows[3].text,sizeof(rows[3].text),"P%lu TOTAL%lu GEN%lu %s",static_cast<unsigned long>(model_.filePage),static_cast<unsigned long>(model_.fileTotal),static_cast<unsigned long>(model_.fileGeneration),model_.filesComplete ? "READY" : "WAITING");
  else copy(rows[3].text,sizeof(rows[3].text),titles[unsigned(screen_)]);
  rows[3].style = RowStyle::Title;
  unsigned first = selection_ > 7 ? selection_-7 : 0;
  for (unsigned i = 0; i < 8; ++i) {
    if (first+i >= itemCount()) break;
    bool enabled = true;
    item(first+i,rows[4+i].text,sizeof(rows[4+i].text),enabled,now);
    rows[4+i].style = !enabled ? RowStyle::Disabled : first+i == selection_ ? RowStyle::Selected : RowStyle::Normal;
    // Keep disabled selected rows visibly navigable without relying on color.
    if (first+i == selection_) {
      char label[71]; copy(label,sizeof(label),rows[4+i].text);
      std::snprintf(rows[4+i].text,sizeof(rows[4+i].text),"> %.68s",label);
    }
  }
  if (screen_ == Screen::Info) {
    std::snprintf(rows[6].text,sizeof(rows[6].text),"UI revision: %.56s",FirmwareRevision);
    const char* revision = model_.infoValid ? model_.motionRevision : "awaiting INFO";
    const auto length = std::strlen(revision);
    std::snprintf(rows[7].text,sizeof(rows[7].text),"Motion: %.62s",revision);
    if (length > 62) std::snprintf(rows[8].text,sizeof(rows[8].text),"%.70s",revision+62);
    if (length > 132) std::snprintf(rows[9].text,sizeof(rows[9].text),"%.8s",revision+132);
    std::snprintf(rows[10].text,sizeof(rows[10].text),"UI1 115200 8N1 | caps 0x%02X | hardware untested",unsigned(model_.capabilities));
  }
  if (screen_ == Screen::Confirm && eq(confirmVerb_,"PSTART")) {
    Fields fields(confirmPayload_); std::uint32_t index = 0, generation = 0;
    if (fields.count == 2) { integer(fields.f[0],index,UINT32_MAX); integer(fields.f[1],generation,UINT32_MAX); }
    for (unsigned i = 0; i < model_.fileCount; ++i) if (model_.files[i].index == index && model_.files[i].generation == generation)
      std::snprintf(rows[7].text,sizeof(rows[7].text),"%.64s",model_.files[i].name);
  }
  if (screen_ == Screen::Status || screen_ == Screen::Print) {
    const unsigned row = screen_ == Screen::Status ? 6 : 9;
    if (model_.jobValid) {
      std::snprintf(rows[row].text,sizeof(rows[row].text),"FILE: %.64s",*model_.jobName ? model_.jobName : "none");
      const bool jobFresh = fresh && std::uint32_t(now-model_.lastJobAt) < 5000;
      std::snprintf(rows[row+1].text,sizeof(rows[row+1].text),"SD bytes %lu / %lu%s",static_cast<unsigned long>(model_.jobReadPos),static_cast<unsigned long>(model_.jobTotalBytes),jobFresh ? "" : " [STALE JOB]");
      if (!jobFresh) rows[row+1].style = RowStyle::Warning;
    } else copy(rows[row].text,sizeof(rows[row].text),"FILE: awaiting JOB telemetry");
  }
  if (screen_ == Screen::Fans) {
    char requested[5] = "--", effective[5] = "--";
    if (model_.fanValid[0]) std::snprintf(requested,sizeof(requested),"%u%%",unsigned(model_.fanTarget[0]));
    if (model_.fanValid[1]) std::snprintf(effective,sizeof(effective),"%u%%",unsigned(model_.fanTarget[1]));
    std::snprintf(rows[9].text,sizeof(rows[9].text),"PB8 reported request %s | EFFECTIVE %s [READ ONLY]",requested,effective);
    copy(rows[10].text,sizeof(rows[10].text),"Combined part-cooling + heatbreak fan; higher requests win");
  }
  if (screen_ == Screen::Extrude) std::snprintf(rows[12].text,sizeof(rows[12].text),"Cold gate: actual hotend >= %.0f C; no automatic heating",double(model_.minExtrude));
  else if (screen_ == Screen::Babystep) copy(rows[12].text,sizeof(rows[12].text),"Idle/printing/paused; all XYZ trusted; no idle/paused motion");
  else if (screen_ == Screen::Maintenance) copy(rows[12].text,sizeof(rows[12].text),"Idle, heaters OFF, fresh link only; authentication by updater");
  else if (screen_ == Screen::Files) copy(rows[12].text,sizeof(rows[12].text),"DIR opens folder; Parent/Root navigate SD; Hold = Print menu.");
  else if (screen_ == Screen::Fans || (screen_ == Screen::Confirm && eq(confirmVerb_,"FAN")))
    copy(rows[12].text,sizeof(rows[12].text),"Motion enforces max(request, 40% when hot at 50 C); no bypass");
  else copy(rows[12].text,sizeof(rows[12].text),"Turn: select | Click: choose | Hold: back/cancel");
  copy(rows[13].text,sizeof(rows[13].text),message_); rows[13].style = RowStyle::Warning;
  copy(rows[14].text,sizeof(rows[14].text),"ACK = accepted, NOT completed. No automatic motion replay.");
  if (!painted_) {
    if (!painter.clear()) return false;
    // Invalidate every cached row after clearing, including previously painted rows.
    for (auto& row : paintedRows_) { row.text[0] = char(1); row.style = RowStyle::Normal; }
    painted_ = true;
    paintCursor_ = paintPriorityBurst_ = 0;
    return false; // Clear is the entire budget of this call; no row writes too.
  }
  const auto dirty = [&](unsigned i) {
    return !eq(rows[i].text,paintedRows_[i].text) || rows[i].style != paintedRows_[i].style;
  };
  int chosen = -1;
  // Two urgent writes at most, then one mandatory round-robin write. Even under
  // continuous input/telemetry, every persistent dirty row gets an attempt in
  // <=45 row calls. No cached desired-frame queue can replay old menu selections.
  if (paintPriorityBurst_ < 2) {
    const unsigned focus = 4+selection_-first;
    if (focus < 12 && selection_ < itemCount() && dirty(focus)) chosen = int(focus);
    else if (dirty(3)) chosen = 3; // Context/confirmation prompt, not just highlight.
    else for (unsigned i = 4; i < 12; ++i)
      if (paintedRows_[i].text[0] == '>' && rows[i].text[0] != '>' && dirty(i)) { chosen = int(i); break; }
  }
  if (chosen >= 0) ++paintPriorityBurst_;
  else {
    for (unsigned offset = 0; offset < 15; ++offset) {
      const unsigned i = (paintCursor_+offset)%15;
      if (dirty(i)) { chosen = int(i); paintCursor_ = std::uint8_t((i+1)%15); break; }
    }
    paintPriorityBurst_ = 0;
  }
  if (chosen >= 0) {
    const auto i = unsigned(chosen);
    if (!painter.row(std::uint8_t(i),rows[i].text,rows[i].style)) return false;
    paintedRows_[i] = rows[i];
  }
  for (unsigned i = 0; i < 15; ++i) if (dirty(i)) return false;
  return true;
}
} // namespace mpsm_ui
