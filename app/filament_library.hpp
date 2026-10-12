// Native bounded records. No filesystem, flash addresses, or device APIs. MIT.
#pragma once
#include <cstddef>
#include <cstdint>
namespace mpsm_ui {
struct FilamentRecord {
  std::uint32_t id=0;
  char name[8]{};
  std::uint16_t hot=0, bed=0, kMilli=0;
  std::uint16_t lengths[4]{200,50,100,200}; // tenths: fast load, slow load, slow unload, fast unload
};
class FilamentStore {
public:
  enum class State : std::uint8_t { Unsupported, Ready, Blank, Prepared, Preserved, ReadError, WrongSize, Uncertain };
  struct Recovery {
    State state=State::Unsupported;
    std::int8_t bank=-1;
    std::uint32_t generation=0,checksum=0,marker=0,inspection=0;
  };
  virtual ~FilamentStore() = default;
  virtual bool available() const = 0;
  virtual bool empty() const { return false; }
  // Key zero is the index; other keys are stable IDs, NEVER profile names.
  virtual bool read(std::uint32_t key,std::uint8_t* out,std::size_t exactBytes)=0;
  // Backend must guarantee old-or-new replacement for this ONE record, and
  // use an explicitly approved storage region. No cross-file power-loss claim.
  virtual bool replace(std::uint32_t key,const std::uint8_t* bytes,std::size_t count)=0;
  virtual bool beginGroup() { return available(); }
  virtual bool commitGroup() { return true; }
  virtual void abortGroup() {}
  virtual Recovery recovery() const { Recovery r;r.state=available()?State::Ready:State::Unsupported;return r; }
  virtual bool recheck() { return available(); } // read-only; never restore RAM or write defaults
  virtual bool recoverPrepared(const Recovery&) { return false; } // explicit local approval only
};
class FilamentLibrary {
public:
  static constexpr unsigned Capacity=5, RecordBytes=40, IndexBytes=64;
  FilamentLibrary() { reset(); }
  unsigned count() const { return count_; }
  std::uint32_t revision() const { return revision_; }
  std::uint32_t activeId() const { return active_; }
  const FilamentRecord& at(unsigned index) const { return records_[index<count_?index:0]; }
  const FilamentRecord& active() const;
  bool select(std::uint32_t id);
  bool create(const char* name);
  bool rename(std::uint32_t id,const char* name);
  bool remove(std::uint32_t id);
  void reset();
  bool preheat(std::uint32_t id,unsigned hot,unsigned bed);
  bool loading(std::uint32_t id,unsigned item,unsigned tenths);
  bool loadingAll(const std::uint16_t (&lengths)[4],std::uint32_t expectedRevision);
  bool saveAll(FilamentStore& store) const;
  bool saveActive(FilamentStore& store) const;
  bool restore(FilamentStore& store);
  static bool encode(const FilamentRecord& record,std::uint8_t (&out)[RecordBytes]);
  static bool decode(const std::uint8_t (&bytes)[RecordBytes],FilamentRecord& record);
  static bool indexReferences(const std::uint8_t (&bytes)[IndexBytes],std::uint32_t (&ids)[Capacity],unsigned& count);
private:
  FilamentRecord records_[Capacity]{};
  std::uint32_t active_=1, next_=4, revision_=0;
  unsigned count_=0;
  FilamentRecord* find(std::uint32_t id);
  bool name(const char* input,char (&output)[8],std::uint32_t except=0) const;
  void index(std::uint8_t (&out)[IndexBytes]) const;
  static bool index(const std::uint8_t (&in)[IndexBytes],FilamentLibrary& library,std::uint32_t (&ids)[Capacity]);
};
static_assert(sizeof(FilamentLibrary)<=192,"Keep native profile state bounded");
}
