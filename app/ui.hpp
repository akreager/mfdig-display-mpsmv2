#pragma once
#include <cstddef>
#include <cstdint>
#include "painter.hpp"
#include "controls_v2.hpp"
#include "extruder_session.hpp"
#include "job_guard.hpp"
#include "features.hpp"
#include "guided_controls.hpp"

#ifndef FW_REVISION
#define FW_REVISION "dev-unversioned"
#endif

namespace mpsm_ui {
constexpr const char* FirmwareRevision = FW_REVISION;
constexpr std::uint32_t DefaultBaud = 115200;
constexpr std::uint32_t StaleMs = 3000;
constexpr std::size_t FileCapacity = 10;
constexpr std::uint32_t FilePageSize = 8; // companion UI1 bridge page size
constexpr std::uint32_t MaxFileGeneration = 65535; // zero is never a valid listing
constexpr unsigned PaintRowsPerCall = 1;
enum Capability : std::uint16_t {
  StateCap = 1, JogCap = 2, BabystepCap = 4, TramCap = 8,
  RevisionCap = 16, SdCap = 32, TemperatureCap = 64, PrintCap = 128, FanCap = 256
};
enum class PrintState : std::uint8_t { Idle, Printing, Paused, Fault };
enum class Screen : std::uint8_t {
  Status, Main, Home, Jog, Temperature, Extrude, Babystep, Tram,
  Files, Print, Info, Maintenance, Confirm, Fans, Prepare, PrintMenu, Settings
};
enum EncoderEvent : std::uint8_t { NoEvent = 0, Click = 4, LongPress = 8 };
struct FileEntry {
  std::uint32_t index = 0;
  std::uint32_t generation = 0;
  bool directory = false;
  char name[65]{};
};
struct Model {
  bool capsValid = false, stateValid = false, infoValid = false;
  std::uint16_t capabilities = 0;
  float axisMax[3]{}, minExtrude = 170, maxHotend = 0, maxBed = 0;
  PrintState state = PrintState::Idle;
  std::uint8_t progress = 0, homed = 0;
  std::uint32_t elapsed = 0, lastStateAt = 0;
  float hot = 0, hotTarget = 0, bed = 0, bedTarget = 0;
  float position[4]{};
  bool moving = false;
  char motionRevision[141]{};
  FileEntry files[FileCapacity]{};
  std::uint8_t fileCount = 0;
  std::uint32_t filePage = 0, fileTotal = 0;
  std::uint32_t fileGeneration = 0, lastFilesAt = 0;
  bool fileGenerationValid = false, filesComplete = false, filesTruncated = false;
  char jobName[65]{};
  std::uint32_t jobTotalBytes = 0, jobReadPos = 0, lastJobAt = 0;
  bool jobValid = false;
  // FANS reports the single PB8 combined fan: [0] requested, [1] effective.
  // PB3 chassis/controller fan exists, but this protocol exposes no control.
  std::uint8_t fanTarget[2]{};
  bool fanValid[2]{};
  std::uint16_t feedPercent = 100, flowPercent = 100;
  bool ratesValid = false;
  std::uint32_t lastRatesAt = 0;
  float maxEFeed = 0, maxESegment = 0;
  bool eLimitsValid = false;
  std::uint32_t lastELimitsAt = 0;
  bool featuresValid=false;
  std::uint32_t features=0;
  float motors[13]{},effectiveZmax=0;
  std::uint32_t motorRevision=0,lastMotorsAt=0;
  bool motorsValid=false,homeOffsetValid=false;
};
struct FileChunk {
  char token[33]{};
  std::uint32_t index=0,generation=0,offset=0,total=0,at=0;
  std::uint8_t bytes[32]{},count=0;
  bool waiting=false,valid=false;
};
enum class EPhase : std::uint8_t { Idle, Beginning, Ready, Moving, Ending, Cancelling, Complete, Cancelled, Failed, Unknown };
enum class PidPhase : std::uint8_t { Idle, Starting, Running, Ready, Applying, Closing, Cancelled, Failed, Unknown, Applied, Complete };
struct PidSession {
  char token[33]{};PidPhase phase=PidPhase::Idle;
  std::uint8_t result=0,cycle=0;
  bool bed=false,leased=false,acknowledged=false;
  unsigned target=0;float p=0,i=0,d=0;
  std::uint32_t at=0,lastStatusAt=0;
};
struct MotionSession {
  char token[33]{};
  std::uint8_t result=0;
  bool active=false,acknowledged=false,unknown=false;
  std::uint32_t started=0,lastStatus=0,completedAt=0;
};
enum class SettingsPhase : std::uint8_t { Idle, Waiting, Saved, Failed, Unknown };
struct SettingsSession {
  char token[33]{};
  SettingsPhase phase=SettingsPhase::Idle;
  std::uint32_t revision=0,at=0,generation=0;
  bool acknowledged=false,replied=false,success=false;
};
enum class CalibrationPhase : std::uint8_t { Idle, Acquiring, Heating, Homing, Lifting, Mark, Extruding, Cooling, Measure, Proposal, Applying, Applied, Closing, Complete, Failed, Unknown };
struct CalibrationSession {
  CalibrationPhase phase=CalibrationPhase::Idle;
  char token[33]{};
  bool leased=false,acknowledged=false,cancel=false,failed=false,unknown=false,endSent=false,segmentWaiting=false;
  unsigned target=0;
  std::uint32_t started=0,lastStatus=0,revision=0;
  float oldSteps=0,proposal=0,completed=0,dispatched=0;
};
struct ESession {
  char token[33]{};
  EPhase phase = EPhase::Idle;
  std::uint16_t segment = 0;
  std::uint8_t result = Ui1Extruder::Unknown;
  float effective = 0;
  float dispatchedSpeed = 0; // actual capped wire target, not a throughput claim
  bool acknowledged = false, leased = false, rejectedMove = false;
  std::uint32_t startedAt = 0, lastStatusAt = 0;
};
struct JobGuard {
  char nonce[33]{},challenge[33]{};
  char fileTag[33]{};
  std::uint32_t epoch=0,lastAt=0;
  PrintState state=PrintState::Idle;
  bool valid=false,media=false,stopping=false;
};

class ActionSink {
public:
  virtual ~ActionSink() = default;
  // false means not sent/queued. The sink owns seq, CRC, UART and local updates.
  virtual bool submit(const char* verb, const char* payload) = 0;
  virtual bool motionIntent(char (&token)[33]) { (void)token; return false; }
};

class UiController {
public:
  explicit UiController(ActionSink& sink) : sink_(sink) {}
  const Model& model() const { return model_; }
  Screen screen() const { return screen_; }
  unsigned selection() const { return selection_; }
  const char* message() const { return message_; }
  // Parent may publish bounded updater progress/AP instructions without drawing
  // over the controller's dirty-row cache. This never submits an action.
  void setStatusText(const char* text) { notice(text); }
  bool pending() const { return pending_; }
  bool updating() const { return updating_; }
  bool linkFresh(std::uint32_t now) const;
  // Eligibility during an existing update session, without the !updating gate.
  // Parent still owns exclusive UART, authentication and update-time safety proof.
  bool maintenanceStateSafe(std::uint32_t now) const;
  bool maintenanceAllowed(std::uint32_t now) const;
  void setUpdating(bool updating);
  void invalidateLink();
  // Payload only, already wire-validated by the parent. Strict validation here too.
  // Parent must correlate nonzero reply seq before delivering ACK/ERROR or FILE/
  // LIST_END; unsolicited STATE (seq zero) is welcome. No raw UART parsing here.
  bool ingest(const char* verb, const char* payload, std::uint32_t now);
  void tick(std::uint32_t now);
  void onEncoder(int delta, std::uint8_t events, std::uint32_t now);
  // Leaf screens have deterministic parent groups; opening a screen never
  // actuates equipment. Files still requests its read-only LIST on entry.
  void open(Screen screen, std::uint32_t now);
  // Call once per cooperative loop, NOT in a drain-until-true foreground loop.
  // At most one dirty row attempt per call; initial clear is a separate call.
  // false = work remains OR I/O failed; true = latest complete view is painted.
  // Rebuilds the desired view each call, so input/telemetry never queues stale
  // rows. Selected row/title get bounded priority; round-robin prevents starvation.
  bool paint(Painter& painter, std::uint32_t now);
  void invalidatePaint() { painted_ = false; }
  // Same safety/confirmation path as menus. Unsupported verbs are never forwarded.
  bool actionAllowed(const char* verb, const char* payload, std::uint32_t now) const;
  bool requestAction(const char* verb, const char* payload, std::uint32_t now);
  // Approved frontend path: routine actions do not use generic warnings. The
  // frontend owns Cancel-default acceptance; Stop/local updates still require it.
  // This routes to the SAME telemetry/transport validator, never a second sender.
  bool requestApprovedAction(const char* verb, const char* payload,
                             std::uint32_t now, bool accepted = false);
  bool requestFilesPage(std::uint32_t page, std::uint32_t now);
  bool requestMotionInfo(std::uint32_t now);
  bool requestMotorConfig(std::uint32_t now);
  bool motorsFresh(std::uint32_t now)const;
  bool setMotor(unsigned field,float value,std::uint32_t revision,std::uint32_t now,bool accepted);
  bool homeOffsetFresh(std::uint32_t now)const{return motorsFresh(now)&&model_.homeOffsetValid&&(model_.features&Ui1Guided::HomeOffset);}
  bool coldIdleAllowed(std::uint32_t now)const;
  bool homeOffsetEditable(std::uint32_t now)const;
  float zTravelMax(std::uint32_t now)const;
  bool settingsWaiting()const{return settings_.phase==SettingsPhase::Waiting;}
  const SettingsSession& settingsSession()const{return settings_;}
  bool canSaveSettings(std::uint32_t now)const;
  bool saveSettings(std::uint32_t revision,std::uint32_t now,bool accepted);
  bool takeSettingsSaved(){if(settings_.phase!=SettingsPhase::Saved)return false;settings_.phase=SettingsPhase::Idle;return true;}
  const PidSession& pidSession()const{return pid_;}
  bool pidExclusive()const{return pid_.phase!=PidPhase::Idle;}
  bool canStartPid(std::uint32_t now)const;
  bool startPid(bool bed,unsigned target,std::uint32_t now);
  bool cancelPid(std::uint32_t now);
  bool applyPid(std::uint32_t now,bool accepted);
  bool closePid(std::uint32_t now);
  bool acknowledgePid(std::uint32_t now);
  const MotionSession& motionSession()const{return motion_;}
  bool beginHomeReceipt(std::uint32_t now);
  bool beginMoveReceipt(char axis,float delta,std::uint32_t now);
  bool finishMotionReceipt(std::uint32_t now);
  const CalibrationSession& calibrationSession()const{return calibration_;}
  bool calibrationExclusive()const{return calibration_.phase!=CalibrationPhase::Idle;}
  bool canStartCalibration(unsigned target,std::uint32_t now)const;
  bool startCalibration(unsigned target,std::uint32_t now,bool accepted);
  bool calibrationMark(std::uint32_t now);
  bool calibrationMeasure(float remaining,std::uint32_t now);
  bool calibrationApply(std::uint32_t now,bool accepted);
  void calibrationCancel(){if(calibrationExclusive())calibration_.cancel=true;}
  bool finishCalibration(std::uint32_t now);
  bool requestRates(std::uint32_t now);
  bool requestFileChunk(std::uint32_t index,std::uint32_t generation,std::uint32_t offset,const char* token,std::uint32_t now);
  const FileChunk& fileChunk()const{return chunk_;}
  void cancelFileRead(){chunk_=FileChunk{};}
  bool ratesFresh(std::uint32_t now) const {
    return linkFresh(now) && (model_.capabilities & Ui1Controls::Rates) &&
      model_.ratesValid && std::uint32_t(now-model_.lastRatesAt) < 5000;
  }
  bool confirm(bool yes, std::uint32_t now);
  const ESession& extruderSession() const { return e_; }
  bool extruderExclusive() const { return e_.phase!=EPhase::Idle; }
  bool extruderLimitsFresh(std::uint32_t now) const;
  float cappedExtruderSpeed(float desired,std::uint32_t now) const;
  bool canBeginExtruder(std::uint32_t now) const;
  bool beginExtruder(std::uint32_t now);
  bool moveExtruder(float distance, float requestedSpeed, std::uint32_t now);
  bool endExtruder(std::uint32_t now);
  bool cancelExtruder(std::uint32_t now);
  bool acknowledgeExtruder(std::uint32_t now);
  void transportUncertain(const char* message);
  const JobGuard& jobGuard()const{return guard_;}
  bool jobGuardFresh(std::uint32_t now)const;
  bool guardedStopAllowed(std::uint32_t now)const;
  bool guardedZAllowed(std::uint32_t now)const;
  bool guardedStop(const char* nonce,std::uint32_t epoch,bool accepted,std::uint32_t now);
  bool guardedZ(const char* nonce,std::uint32_t epoch,float delta,std::uint32_t now);
  bool freshIntent(char (&out)[33]){return sink_.motionIntent(out)&&Ui1Extruder::token(out);}
  bool requestJobGuard(std::uint32_t now);
  std::uint32_t jobRevision()const{return guardRevision_;}

private:
  struct Row { char text[71]{}; RowStyle style = RowStyle::Normal; };
  ActionSink& sink_;
  Model model_{};
  FileChunk chunk_{};
  bool featuresRequested_=false;
  ESession e_{};
  PidSession pid_{};
  MotionSession motion_{};
  CalibrationSession calibration_{};
  SettingsSession settings_{};
  bool calibrationDispatch_=false;
  std::uint32_t lastCalibrationQuery_=0,lastCalibrationMotor_=0;
  std::uint32_t lastMotionQuery_=0;
  std::uint32_t lastPidQuery_=0;
  JobGuard guard_{};
  std::uint32_t lastGuardQuery_=0;
  std::uint32_t guardBindingAt_=0;
  std::uint32_t guardRevision_=0;
  std::uint32_t lastEQuery_ = 0, lastELimitsQuery_ = 0;
  Screen screen_ = Screen::Status, returnScreen_ = Screen::Main;
  unsigned selection_ = 0, returnSelection_ = 0;
  bool editing_ = false, pending_ = false, updating_ = false;
  bool motionFeedback_ = false, painted_ = false, queriesStarted_ = false;
  bool listRequested_ = false, pendingDirectory_ = false, directoryRefresh_ = false;
  bool fansRefresh_ = false;
  bool ratesRefresh_ = false;
  std::uint32_t lastRatesQuery_ = 0;
  std::uint32_t pendingAt_ = 0, lastHello_ = 0, lastQuery_ = 0, lastInfo_ = 0, lastJob_ = 0, lastFans_ = 0, listAt_ = 0;
  char pendingVerb_[21]{}, confirmVerb_[21]{}, confirmPayload_[141]{};
  char message_[71] = "New UI1 bridge required; no automatic motion";
  Row paintedRows_[15]{};
  std::uint8_t paintCursor_ = 0, paintPriorityBurst_ = 0;
  unsigned jogAxis_ = 0, jogStep_ = 1, babyAxis_ = 2, babyStep_ = 0;
  unsigned extrudeStep_ = 1, tramCorner_ = 0, tramSentCorner_ = 0;
  int hotEdit_ = 0, bedEdit_ = 0, feedEdit_ = 100;
  int fanEdit_ = 0;
  void notice(const char* text);
  bool send(const char* verb, const char* payload, std::uint32_t now);
  bool query(const char* verb, const char* payload);
  bool submitMutation(const char* verb,const char* payload);
  bool idleActionAllowed(std::uint32_t now)const;
  void calibrationTick(std::uint32_t now);
  bool list(std::uint32_t page, std::uint32_t now);
  bool isDirectory(const char* payload) const;
  void invalidateFiles();
  unsigned itemCount() const;
  void item(unsigned index, char* label, std::size_t size, bool& enabled,
            std::uint32_t now) const;
  void activate(std::uint32_t now);
  void adjust(int delta);
  void back(std::uint32_t now);
  bool eSend(const char* verb, const char* payload, EPhase phase, std::uint32_t now);
  void eResolve();
  bool pidSend(const char* verb,const char* payload,PidPhase phase,std::uint32_t now);
  void pidResolve();
  void settingsResolve(std::uint32_t now);
};
} // namespace mpsm_ui
