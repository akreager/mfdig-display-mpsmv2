#pragma once
#include <Arduino.h>
#include "filament_journal.hpp"
namespace mpsm_ui {
class EspJournalIo final : public JournalIo {
public:
  using Safe = bool(*)(void*);
  EspJournalIo(Safe callback,void* context):safe_(callback),context_(context){}
  std::uint32_t flashBytes() const override { return ESP.getFlashChipRealSize(); }
  bool safe() override { return safe_&&safe_(context_); }
  bool read(std::uint32_t address,std::uint32_t* out,std::size_t bytes) override {
    return bounded(address,bytes)&&ESP.flashRead(address,out,bytes);
  }
  bool write(std::uint32_t address,const std::uint32_t* bytes,std::size_t count) override {
    return bounded(address,count)&&safe()&&ESP.flashWrite(address,const_cast<std::uint32_t*>(bytes),count);
  }
  bool erase(std::uint32_t sector) override {
    return (sector==FilamentJournal::Start/4096||sector==(FilamentJournal::Start/4096)+1)&&safe()&&ESP.flashEraseSector(sector);
  }
private:
  Safe safe_;void* context_;
  static bool bounded(std::uint32_t address,std::size_t size){return !(address&3)&&!(size&3)&&size&&address>=FilamentJournal::Start&&address<FilamentJournal::End&&size<=FilamentJournal::End-address;}
};
}
