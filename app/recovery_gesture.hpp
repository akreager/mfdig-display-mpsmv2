#pragma once
#include <cstdint>
namespace mpsm_app {
enum class RecoveryEvent { None, Prompt, Qualified, Activate };
// Local gesture only; no simulated telemetry or remotely requested entry.
class RecoveryGesture {
 public:
  RecoveryEvent update(bool low,bool eligible,std::uint32_t now) {
    if(!eligible){reset();return RecoveryEvent::None;}
    if(low && !held_){held_=true;started_=now;}
    if(low){
      const auto duration=std::uint32_t(now-started_);
      if(duration>=12000u && !qualified_){qualified_=true;return RecoveryEvent::Qualified;}
      if(duration>=8000u && !prompted_){prompted_=true;return RecoveryEvent::Prompt;}
    } else if(held_) {
      const bool activate=qualified_;reset();
      if(activate)return RecoveryEvent::Activate;
    }
    return RecoveryEvent::None;
  }
  void reset(){held_=prompted_=qualified_=false;}
  bool prompted()const{return prompted_ || qualified_;}
 private:
  std::uint32_t started_=0;bool held_=false,prompted_=false,qualified_=false;
};
}
