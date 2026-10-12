// Bounded RAM-only first-fault evidence. Never clears or changes safety outputs.
#pragma once
#include <cstdint>
namespace MpsmSafety {
enum Cause : std::uint8_t { None=0, InvalidHotendSample=1, TemperatureError=2, Kill=3, Unknown=255 };
struct FirstFault {
  std::uint32_t at=0,invalidSamples=0;
  std::int32_t raw=0;
  float celsius=0;
  std::int8_t heater=-127;
  std::uint8_t cause=None;
  void record(std::uint8_t reason,std::int8_t source,std::int32_t sample,float value,std::uint32_t now){if(cause!=None)return;at=now;heater=source;raw=sample;celsius=value;cause=reason?reason:std::uint8_t(Unknown);}
  void invalid(std::int32_t sample,float value,std::uint32_t now){if(invalidSamples!=UINT32_MAX)++invalidSamples;record(InvalidHotendSample,0,sample,value,now);}
};
static_assert(sizeof(FirstFault)<=24,"No heap, histogram, journal or framebuffer for faults");
enum RelayBlock : std::uint32_t { Stopped=1,Calibration=2,Extrusion=4,Pid=8,Killed=16,Homing=32,Operation=64,Job=128,Moving=256,Babysteps=512,FileOpen=1024,HotTarget=2048,BedTarget=4096,FanFault=8192,QueueBusy=16384 };
}
