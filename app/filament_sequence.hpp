#pragma once
#include "ui.hpp"
#include <algorithm>
#include <cmath>
namespace mpsm_ui {
enum class FilamentPhase : std::uint8_t { Idle, Running, Cancelling, Complete, Cancelled, Failed, Unknown };
// No heap, no heat ownership, no G-code modes, no mutation retries. MIT.
class FilamentSequence {
public:
  explicit FilamentSequence(UiController& owner) : owner_(owner) {}
  FilamentPhase phase() const { return phase_; }
  unsigned stage() const { return stage_; }
  float completed() const { return completed_; }
  float total() const { return lengths_[0]+lengths_[1]; }
  float requestedSpeed() const { return owner_.extruderSession().dispatchedSpeed; }
  float effectiveSpeed() const { return owner_.extruderSession().effective; }
  bool active() const { return phase_==FilamentPhase::Running || phase_==FilamentPhase::Cancelling; }
  bool start(bool unload, float first, float second, std::uint32_t now) {
    if (active() || !std::isfinite(first)||!std::isfinite(second)||first<0||second<0||first>1000||second>1000||first+second<0.1f) return false;
    lengths_[0]=first; lengths_[1]=second; unload_=unload; stage_=0; completed_=0;
    remaining_=first; waiting_=cancelWanted_=endSent_=cancelSent_=false;
    if (!owner_.beginExtruder(now)) { phase_=owner_.extruderExclusive()?FilamentPhase::Unknown:FilamentPhase::Failed; return false; }
    phase_=FilamentPhase::Running; return true;
  }
  void cancel() { if (active() || owner_.extruderExclusive()) { cancelWanted_=true; phase_=FilamentPhase::Cancelling; } }
  void tick(std::uint32_t now) {
    if (!active()) return;
    const auto& op=owner_.extruderSession();
    if (cancelWanted_ && !cancelSent_ && !owner_.pending()) {
      cancelSent_=true;
      if (!owner_.cancelExtruder(now)) { phase_=FilamentPhase::Unknown; return; }
    }
    if (op.phase==EPhase::Unknown) { phase_=FilamentPhase::Unknown; return; }
    if (op.phase==EPhase::Failed) { phase_=FilamentPhase::Failed; return; }
    if (op.phase==EPhase::Cancelled) {
      // Device Cancelled means the bounded block drained with matching pulses;
      // Failed/Unknown never receive this credit and nothing is undone/replayed.
      if (waiting_ && op.segment==waitingSegment_) { completed_+=dispatched_; waiting_=false; }
      phase_=FilamentPhase::Cancelled; return;
    }
    if (op.phase==EPhase::Complete) { phase_=cancelWanted_?FilamentPhase::Cancelled:FilamentPhase::Complete; return; }
    if (cancelWanted_) {
      return;
    }
    if (op.phase!=EPhase::Ready) return;
    if (waiting_) {
      if (op.segment!=waitingSegment_ || op.result!=Ui1Extruder::Done) return;
      remaining_=std::max(0.f,remaining_-dispatched_); completed_+=dispatched_; waiting_=false;
    }
    while (remaining_<0.05f) {
      if (stage_==1) {
        if (!endSent_) { endSent_=true; if (!owner_.endExtruder(now)) phase_=FilamentPhase::Unknown; }
        return;
      }
      ++stage_; remaining_=lengths_[1];
    }
    // Fast stages use the firmware-reported E ceiling, not an assumed 100mm/s.
    // Slow stages are upper bounds too, never overrides of the reported ceiling.
    const float desired=unload_?(stage_?owner_.model().maxEFeed:10.f):(stage_?5.f:owner_.model().maxEFeed);
    const float speed=owner_.cappedExtruderSpeed(desired,now);
    dispatched_=std::floor(std::min(remaining_,std::min(20.f,std::min(owner_.model().maxESegment,speed*60.f)))*1000.f)/1000.f;
    if (dispatched_<0.1f||!owner_.moveExtruder(unload_?-dispatched_:dispatched_,speed,now)) {
      phase_=owner_.extruderSession().phase==EPhase::Unknown?FilamentPhase::Unknown:FilamentPhase::Failed;
      return;
    }
    waiting_=true; waitingSegment_=owner_.extruderSession().segment;
  }
  bool finish(std::uint32_t now) {
    if (active() || !owner_.acknowledgeExtruder(now)) return false;
    phase_=FilamentPhase::Idle; return true;
  }
private:
  UiController& owner_;
  FilamentPhase phase_=FilamentPhase::Idle;
  bool unload_=false, waiting_=false, cancelWanted_=false, endSent_=false, cancelSent_=false;
  unsigned stage_=0;
  std::uint16_t waitingSegment_=0;
  float lengths_[2]{}, remaining_=0, dispatched_=0, completed_=0;
};
}
