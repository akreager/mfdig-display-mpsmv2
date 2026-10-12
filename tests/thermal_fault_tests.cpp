#include "common/thermal_fault.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
  MpsmSafety::FirstFault f;assert(f.cause==MpsmSafety::None&&f.invalidSamples==0);
  f.invalid(0,NAN,0xfffffff0u);assert(f.cause==MpsmSafety::InvalidHotendSample&&f.raw==0&&std::isnan(f.celsius)&&f.at==0xfffffff0u&&f.invalidSamples==1);
  f.invalid(16380,-12.5f,10);f.record(MpsmSafety::TemperatureError,-1,999,300,11);assert(f.at==0xfffffff0u&&f.heater==0&&f.raw==0&&std::isnan(f.celsius)&&f.invalidSamples==2);
  f.invalidSamples=UINT32_MAX;f.invalid(7,0,12);assert(f.invalidSamples==UINT32_MAX&&f.at==0xfffffff0u);
  MpsmSafety::FirstFault bed;bed.record(MpsmSafety::TemperatureError,-1,17,350,100);bed.record(MpsmSafety::Kill,-127,1,0,101);assert(bed.cause==MpsmSafety::TemperatureError&&bed.heater==-1&&bed.raw==17&&bed.celsius==350&&bed.at==100);
  MpsmSafety::FirstFault unknown;unknown.record(0,-127,10,15,20);assert(unknown.cause==MpsmSafety::Unknown);unknown.invalid(0,-20,21);assert(unknown.cause==MpsmSafety::Unknown&&unknown.raw==10&&unknown.invalidSamples==1);
  std::cout<<"PASS first-fault identity/time/raw/nonfinite retention, no overwrite, saturated invalid counts; no safety output or clear method. HOST ONLY.\n";
}
