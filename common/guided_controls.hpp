// Negotiated typed configuration / real PID session contract. MIT.
#pragma once
#include <stdint.h>
namespace Ui1Guided {
constexpr uint32_t MotionSettings=4, PidTune=8;
constexpr uint32_t MotionReceipt=16;
constexpr uint32_t CalibrationOwner=32;
constexpr uint32_t HomeOffset=64, PersistentSettings=128;
constexpr uint32_t CalibrationLeaseMs=900000;
enum PidResult : uint8_t { Unknown=0, Pending=1, Running=2, Done=3, Cancelled=4, Failed=5, Closed=6 };
constexpr uint32_t PidLeaseMs=1800000;
}
