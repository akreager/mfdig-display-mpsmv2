// Optional UI1 capabilities. No protocol-v1 payload is changed. MIT.
#pragma once
#include <stdint.h>
namespace Ui1Controls {
constexpr uint16_t ThermalPair = 512;
constexpr uint16_t Flow = 1024;
constexpr uint16_t PerAxisJog = 2048;
constexpr uint16_t Rates = 4096;
constexpr uint16_t RawEJog = 8192;
constexpr uint16_t ExtruderSession = 16384;
constexpr uint16_t JobGuard = 32768;
constexpr uint16_t Mask = ThermalPair | Flow | PerAxisJog | Rates | RawEJog | ExtruderSession | JobGuard;
}
