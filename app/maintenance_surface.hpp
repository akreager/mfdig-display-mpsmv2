#pragma once
#include <cstdint>
namespace mpsm_app {
// Maintenance replaces the complete panel. Ordinary menus do not: their native
// renderer keeps the fixed-slot/changed-region path. Progress never re-clears.
class MaintenanceSurface {
public:
  enum class Mode : std::uint8_t {Normal,Entry,Uart,Ota,Verified};
  bool enter(Mode mode){const bool clear=mode!=mode_;mode_=mode;return clear;}
private:
  Mode mode_=Mode::Normal;
};
}
