// Dedicated two-sector journal; no whole-filesystem mount/format. MIT.
#pragma once
#include "filament_library.hpp"
#include "appearance.hpp"
namespace mpsm_ui {
class JournalIo {
public:
  virtual ~JournalIo() = default;
  virtual std::uint32_t flashBytes() const=0;
  virtual bool safe()=0;
  virtual bool read(std::uint32_t address,std::uint32_t* out,std::size_t bytes)=0;
  virtual bool write(std::uint32_t address,const std::uint32_t* data,std::size_t bytes)=0;
  virtual bool erase(std::uint32_t sector)=0;
};
class FilamentJournal final : public FilamentStore {
public:
  static constexpr std::uint32_t Start=0x3f8000, End=0x3fa000, SectorBytes=4096, ImageBytes=1024;
  explicit FilamentJournal(JournalIo& io):io_(io){}
  bool open(); // READ ONLY. Unknown nonblank sectors block, never auto-format.
  Recovery recovery() const override { return recovery_; }
  bool recheck() override { return open(); }
  bool recoverPrepared(const Recovery& expected) override;
  bool available() const override { return opened_; }
  bool empty() const override { if(!opened_)return false;for(unsigned i=0;i<current_.count;++i)if(current_.slots[i].key==0)return false;return true; }
  bool read(std::uint32_t key,std::uint8_t* out,std::size_t bytes) override;
  bool replace(std::uint32_t key,const std::uint8_t* data,std::size_t bytes) override;
  bool beginGroup() override;
  bool commitGroup() override;
  void abortGroup() override { grouped_=false; }
private:
  static constexpr unsigned Slots=12; // old+new five records, index, appearance
  struct Slot { std::uint32_t key=0; std::uint16_t length=0; std::uint8_t data[64]{}; };
  struct Snapshot { Slot slots[Slots]{}; unsigned count=0; } current_{},staged_{};
  JournalIo& io_;
  alignas(4) std::uint32_t image_[ImageBytes/4]{};
  std::uint32_t generation_=0;
  int bank_=-1;
  bool opened_=false,grouped_=false;
  Recovery recovery_{};
  int blank(unsigned bank,unsigned offset=0); // 1 blank, 0 nonblank, -1 read failure
  bool decode(Snapshot& snapshot,std::uint32_t& generation,bool prepared=false,bool canonical=false) const;
  bool completeLibrary(const Snapshot& snapshot) const;
  static bool sameSnapshot(const Snapshot& a,const Snapshot& b);
  void uncertain();
  void encode(const Snapshot& snapshot,std::uint32_t generation);
  bool commit(const Snapshot& snapshot);
};
static_assert(FilamentJournal::End<=0x3fa000 && FilamentJournal::Start>=0x22a000,"Exclude OTA/assets/web/EEPROM/SDK tail");
}
