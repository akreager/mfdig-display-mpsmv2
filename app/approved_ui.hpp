#pragma once
#include "ui.hpp"
#include "approved_scene.hpp"
#include "filament_sequence.hpp"
#include "filament_library.hpp"
#include "rotary_entry.hpp"
#include "network.hpp"
#include "print_metadata.hpp"
#include "appearance.hpp"

namespace mpsm_ui {
// First native integration milestone. Unsupported bridge/storage features are
// visible but disabled, never simulated as successful or forwarded as G-code.
enum class NativePage : std::uint8_t {
  Main, Prepare, Move, Home, Axis, Step, Filament, Preheat, Settings, Appearance,
  Print, Baby, Temperature, Fan, Rate, Files, Info, Maintenance, Confirm,
  FilamentSettings, ActiveFilament, Leveling, Tram, LoadMenu, LoadingSettings,
  LoadingLength, LoadingStep, FilamentRun, ProfileManager, ProfileSelect,
  ProfilePreheat, ProfileTemperature, NameEntry, WifiHome, WifiScan, WifiResults,
  WifiDraft, WifiConnect, WifiSaved, WifiReview, WifiDns, WebAccess, ProfileStorage, FileReview, Preview,
  Calibration, Motors, MotorEdit, PidMenu, PidSetup, PidTarget, PidRun,
  ECalSetup, ECalTarget, ECalRun, ECalMeasure, ECalMeasureMenu, ECalResult
};
class ApprovedUi {
public:
  explicit ApprovedUi(UiController& owner, FilamentStore* store=nullptr,NetworkManager* network=nullptr,const char* user=nullptr,const char* password=nullptr)
    : owner_(owner), filament_(owner), cache_(owner), store_(store), network_(network), webUser_(user),webPassword_(password) {}
  NativePage page() const { return page_; }
  unsigned selection() const { return selected_; }
  void input(int rotation, std::uint8_t buttons, std::uint32_t now);
  ApprovedScene scene(std::uint32_t now) const;
  bool paint(SpanSink& sink, std::uint32_t now) { const unsigned row=selected_%rowsPerPage();return renderer_.paint(sink,scene(now),row==3?7:2+row); }
  bool paintScene(SpanSink& sink,const ApprovedScene& scene){const unsigned row=selected_%rowsPerPage();return renderer_.paint(sink,scene,row==3?7:2+row);}
  void invalidatePaint() { renderer_.invalidate(); }
  void backgroundPainted(Theme theme){renderer_.backgroundPainted(theme);}
  void observe();
  void tickWork(std::uint32_t now) { filament_.tick(now);cache_.tick(now);if((page_==NativePage::Settings||page_==NativePage::ECalSetup||page_==NativePage::Motors||page_==NativePage::MotorEdit||((owner_.model().features&Ui1Guided::HomeOffset)&&(page_==NativePage::Move||page_==NativePage::Axis||page_==NativePage::Step||page_==NativePage::Leveling||page_==NativePage::Tram))||(page_==NativePage::Confirm&&(accept_==Accept::MotorApply||accept_==Accept::SettingsSave)))&&!owner_.calibrationExclusive()&&std::uint32_t(now-lastECalRefresh_)>=1500){if(owner_.requestMotorConfig(now))lastECalRefresh_=now;}if(owner_.takeSettingsSaved()){saved_=true;savedAt_=owner_.settingsSession().at;}if(saved_&&std::uint32_t(now-savedAt_)>=2000)saved_=false; }
  const PrintCache& printCache()const{return cache_;}
  bool prepareRemoteFile(std::uint32_t index,std::uint32_t generation,std::uint32_t now);
  bool launchRemoteFile(std::uint32_t index,std::uint32_t generation,const char* ticket,std::uint32_t now);
  bool remotePreflightValid(std::uint32_t now)const;
  void invalidateRemotePreflight(){remotePreflight_=false;}
  void cancelRemoteFile(){if(remotePreflight_&&!std::strcmp(remotePreflightToken_,cache_.selectionToken()))cache_.cancel();remotePreflight_=false;}
  const FilamentLibrary& filaments() const { return library_; }
  bool restoreFilaments() { if(store_&&library_.restore(*store_)){ramOnly_=false;return true;}return false; }
  bool restoreAppearance(){bool dark;if(!store_||!Appearance::load(*store_,dark))return false;theme_=dark?Theme::Dark:Theme::Light;return true;}
  // A 2s editor hold is consumed until release, not escalated to 8/12s recovery.
  bool allowsRecoveryHold() const { return !buttonHeld_ || !scopedHold_; }
private:
  UiController& owner_;
  SceneRenderer renderer_;
  FilamentSequence filament_;
  PrintCache cache_;
  NativePage previewReturn_=NativePage::FileReview;
  bool remotePreflight_=false;
  std::uint32_t remotePreflightAt_=0,remotePreflightRevision_=0;
  char remotePreflightToken_[33]{};
  FilamentLibrary library_;
  RotaryEntry entry_;
  FilamentStore* store_=nullptr;
  NetworkManager* network_=nullptr;
  const char* webUser_=nullptr;const char* webPassword_=nullptr;
  enum class EntryTarget : std::uint8_t { Profile,Ssid,Password,Dns1,Dns2 } entryTarget_=EntryTarget::Profile;
  NativePage entryReturn_=NativePage::ProfileManager;
  int savedNetwork_=-1;
  std::uint32_t libraryConfirm_=0,profileConfirm_=0,entryRevision_=0,entryId_=0;
  FilamentStore::Recovery storageConfirm_{};
  std::uint16_t loadingConfirm_[4]{};
  int preheatHot_=200,preheatBed_=60;
  bool profileHeaterBed_=false,renameEntry_=false,suspendedEntry_=false;
  bool saved_=false,ramOnly_=true;
  std::uint32_t savedAt_=0;
  unsigned lengthIndex_=0;
  int lengthDraft_=200, lengthStep_=10;
  NativePage page_ = NativePage::Main, returnPage_ = NativePage::Main;
  NativePage confirmReturn_ = NativePage::Main;
  NativePage filamentReturn_ = NativePage::Filament, homeReturn_ = NativePage::Move;
  unsigned selected_ = 0, returnSelection_ = 0, confirmSelection_ = 0;
  unsigned axis_ = 0, heater_ = 0;
  int stepTenths_[4]{10,10,10,10}, target_ = 0, rate_ = 100, fan_ = 0;
  bool flowEditing_ = false;
  float eOrigin_ = 0, babyDelta_ = 0;
  Theme theme_ = Theme::Dark;
  bool observedActive_ = false;
  bool buttonHeld_ = false, holdHandled_ = false, scopedHold_ = false;
  NativePage pressedPage_ = NativePage::Main;
  unsigned pressedSelection_ = 0;
  std::uint32_t pressedEpoch_ = 0, pressedGeneration_ = 0;
  std::uint32_t pressedLibrary_=0;
  bool pressedEnabled_ = false, pressedPaused_ = false;
  std::uint32_t pressedAt_ = 0;
  std::uint32_t epoch_ = 0, confirmedEpoch_ = 0;
  char guardConfirm_[33]{};
  std::uint32_t guardEpoch_=0;
  std::uint32_t observedGuardRevision_=0;
  unsigned motorField_=0,pidTarget_=200;
  float motorDraft_=100;
  std::uint32_t motorRevision_=0;
  bool pidBed_=false;
  char pidConfirm_[33]{};
  unsigned eCalTarget_=200,eCalConfirmTarget_=200;
  int eCalRemaining_=2000;
  std::uint32_t lastECalRefresh_=0;
  char eCalConfirm_[33]{};
  char observedJob_[65]{};
  enum class Accept : std::uint8_t { None, Stop, Baby, Uart, Ota, DeleteProfile, ResetProfiles, SaveLibrary, LoadingAll, RecoverStorage, RestoreProfiles, MotorApply, PidApply, ECalStart, ECalApply, SettingsSave } accept_ = Accept::None;
  unsigned count() const;
  unsigned rowsPerPage()const{return page_==NativePage::Print?3:4;}
  void open(NativePage page);
  void back(std::uint32_t now);
  void activate(std::uint32_t now);
  void describe(unsigned item, SceneTile& tile, std::uint32_t now) const;
  void prompt(Accept action);
  bool send(const char* verb, const char* payload, std::uint32_t now, bool accepted = false);
  bool storage() const { return store_&&store_->available(); }
  bool profileEditing() const;
  bool storageSafe(std::uint32_t now) const;
  void saveResult(bool success,std::uint32_t now);
  void entryResult(RotaryEntry::Event event,std::uint32_t now);
  void networkEntry(EntryTarget target,const char* value,unsigned maximum,NativePage back);
};
static_assert(sizeof(ApprovedUi) < 7168, "Bound frontend plus records/entry/calibration, not a framebuffer");
}
