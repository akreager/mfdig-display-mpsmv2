// Generated from the approved one-bit demo assets. Do not hand-edit.
#pragma once
#include <cstdint>
namespace mpsm_ui {
enum class Icon : std::uint8_t { Home, Move, Filament, Bed, Folder, File, Print, Settings, Wifi, Heat, Fan, Probe, Offset, Calibrate, Chip, Keyboard, Network, Lock, Theme, Sun, Moon, Info, Back, Arrow, Extrude, Retract, Trash, Reset, Save, Pause, Play, Stop, Power, Check, None };
bool decodeIcon(Icon icon, std::uint8_t (&mask)[128]);
}
