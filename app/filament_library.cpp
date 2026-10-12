#include "filament_library.hpp"
#include <cstring>
#include <algorithm>
#include <limits>
namespace mpsm_ui {
namespace {
void put16(std::uint8_t* b,unsigned n) { b[0]=std::uint8_t(n); b[1]=std::uint8_t(n>>8); }
void put32(std::uint8_t* b,std::uint32_t n) { for(unsigned i=0;i<4;++i)b[i]=std::uint8_t(n>>(i*8)); }
unsigned get16(const std::uint8_t* b) { return unsigned(b[0])|(unsigned(b[1])<<8); }
std::uint32_t get32(const std::uint8_t* b) { return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24); }
std::uint32_t crc(const std::uint8_t* b,unsigned n) {
  std::uint32_t value=0xffffffffu;
  for(unsigned i=0;i<n;++i) { value^=b[i]; for(unsigned bit=0;bit<8;++bit)value=(value>>1)^((value&1)?0xedb88320u:0); }
  return value^0xffffffffu;
}
char lower(char c) { return c>='A'&&c<='Z'?char(c-'A'+'a'):c; }
bool equalName(const char* a,const char* b) {
  for(unsigned i=0;i<8;++i) { if(lower(a[i])!=lower(b[i]))return false; if(!a[i])return true; }
  return false;
}
bool plainName(const char* input,char (&out)[8]) {
  if(!input)return false;
  unsigned size=0; while(size<64&&input[size])++size;
  if(size==64)return false;
  unsigned first=0; while(first<size&&input[first]==' ')++first;
  while(size>first&&input[size-1]==' ')--size;
  if(size==first||size-first>7)return false;
  std::memset(out,0,sizeof(out));
  for(unsigned i=first;i<size;++i) { if(input[i]<32||input[i]>126)return false; out[i-first]=input[i]; }
  return true;
}
bool valid(const FilamentRecord& r) {
  char normalized[8];
  if(!r.id||r.id==std::numeric_limits<std::uint32_t>::max()||r.name[7]||!plainName(r.name,normalized)||std::memcmp(normalized,r.name,8)||r.hot>260||r.bed>100||r.kMilli>1000)return false;
  for(auto length:r.lengths)if(length>10000)return false;
  return true;
}
bool writeRecord(FilamentStore& store,const FilamentRecord& record) {
  std::uint8_t bytes[FilamentLibrary::RecordBytes], readback[FilamentLibrary::RecordBytes];
  return FilamentLibrary::encode(record,bytes)&&store.replace(record.id,bytes,sizeof(bytes))&&store.read(record.id,readback,sizeof(readback))&&!std::memcmp(bytes,readback,sizeof(bytes));
}
}
FilamentRecord* FilamentLibrary::find(std::uint32_t id) { for(unsigned i=0;i<count_;++i)if(records_[i].id==id)return &records_[i]; return nullptr; }
const FilamentRecord& FilamentLibrary::active() const { for(unsigned i=0;i<count_;++i)if(records_[i].id==active_)return records_[i]; return records_[0]; }
bool FilamentLibrary::name(const char* input,char (&out)[8],std::uint32_t except) const {
  if(!plainName(input,out))return false;
  for(unsigned i=0;i<count_;++i)if(records_[i].id!=except&&equalName(out,records_[i].name))return false;
  return true;
}
bool FilamentLibrary::select(std::uint32_t id) { if(!find(id))return false; if(active_!=id){active_=id;++revision_;} return true; }
bool FilamentLibrary::create(const char* text) {
  char out[8]; if(count_==Capacity||next_==std::numeric_limits<std::uint32_t>::max()||!name(text,out))return false;
  FilamentRecord record=active(); record.id=next_++; std::memcpy(record.name,out,8);
  records_[count_++]=record; active_=record.id; ++revision_; return true;
}
bool FilamentLibrary::rename(std::uint32_t id,const char* text) { char out[8]; auto* record=find(id); if(!record||!name(text,out,id))return false; std::memcpy(record->name,out,8);++revision_;return true; }
bool FilamentLibrary::remove(std::uint32_t id) {
  if(count_==1)return false;
  for(unsigned i=0;i<count_;++i)if(records_[i].id==id) {
    for(unsigned n=i+1;n<count_;++n)records_[n-1]=records_[n];
    records_[--count_]=FilamentRecord{}; if(active_==id)active_=records_[0].id; ++revision_;return true;
  }
  return false;
}
void FilamentLibrary::reset() {
  count_=3; active_=1; next_=std::max(std::uint32_t(4),next_);
  for(auto& record:records_)record=FilamentRecord{};
  const char* names[]={"PLA","PETG","ABS"}; const unsigned hot[]={200,230,250}, bed[]={60,70,80}, k[]={40,60,35};
  for(unsigned i=0;i<3;++i) { auto& r=records_[i];r.id=i+1;std::strcpy(r.name,names[i]);r.hot=hot[i];r.bed=bed[i];r.kMilli=k[i]; }
  ++revision_;
}
bool FilamentLibrary::preheat(std::uint32_t id,unsigned hot,unsigned bed) { auto* r=find(id);if(!r||hot>260||bed>100)return false;r->hot=hot;r->bed=bed;++revision_;return true; }
bool FilamentLibrary::loading(std::uint32_t id,unsigned item,unsigned tenths) { auto* r=find(id);if(!r||item>3||tenths>10000)return false;r->lengths[item]=tenths;++revision_;return true; }
bool FilamentLibrary::loadingAll(const std::uint16_t (&lengths)[4],std::uint32_t expected) {
  if(revision_!=expected)return false;
  for(auto length:lengths)if(length>10000)return false;
  for(unsigned i=0;i<count_;++i)std::copy(lengths,lengths+4,records_[i].lengths);
  ++revision_;return true;
}
bool FilamentLibrary::encode(const FilamentRecord& r,std::uint8_t (&b)[RecordBytes]) {
  if(!valid(r))return false;
  std::memset(b,0,sizeof(b));std::memcpy(b,"FLM1",4);put16(b+4,1);put16(b+6,RecordBytes);put32(b+8,r.id);std::memcpy(b+12,r.name,8);
  put16(b+20,r.hot);put16(b+22,r.bed);put16(b+24,r.kMilli);for(unsigned i=0;i<4;++i)put16(b+26+i*2,r.lengths[i]);put32(b+36,crc(b,36));return true;
}
bool FilamentLibrary::decode(const std::uint8_t (&b)[RecordBytes],FilamentRecord& r) {
  if(std::memcmp(b,"FLM1",4)||get16(b+4)!=1||get16(b+6)!=RecordBytes||b[34]||b[35]||get32(b+36)!=crc(b,36))return false;
  FilamentRecord candidate;candidate.id=get32(b+8);std::memcpy(candidate.name,b+12,8);
  if(candidate.name[7])return false;
  candidate.hot=get16(b+20);candidate.bed=get16(b+22);candidate.kMilli=get16(b+24);for(unsigned i=0;i<4;++i)candidate.lengths[i]=get16(b+26+i*2);
  if(!valid(candidate))return false;
  r=candidate;return true;
}
void FilamentLibrary::index(std::uint8_t (&b)[IndexBytes]) const {
  std::memset(b,0,sizeof(b));std::memcpy(b,"FLI1",4);put16(b+4,1);put16(b+6,IndexBytes);b[8]=std::uint8_t(count_);
  put32(b+12,active_);put32(b+16,next_);put32(b+20,revision_);for(unsigned i=0;i<count_;++i)put32(b+24+i*4,records_[i].id);put32(b+60,crc(b,60));
}
bool FilamentLibrary::index(const std::uint8_t (&b)[IndexBytes],FilamentLibrary& lib,std::uint32_t (&ids)[Capacity]) {
  if(std::memcmp(b,"FLI1",4)||get16(b+4)!=1||get16(b+6)!=IndexBytes||get32(b+60)!=crc(b,60)||!b[8]||b[8]>Capacity)return false;
  for(unsigned i=9;i<12;++i)if(b[i])return false;
  for(unsigned i=44;i<60;++i)if(b[i])return false;
  lib.count_=b[8];lib.active_=get32(b+12);lib.next_=get32(b+16);lib.revision_=get32(b+20);bool active=false;
  for(unsigned i=0;i<Capacity;++i) {
    ids[i]=get32(b+24+i*4);
    if(i>=lib.count_){if(ids[i])return false;continue;}
    if(!ids[i]||ids[i]>=lib.next_)return false;
    for(unsigned n=0;n<i;++n)if(ids[n]==ids[i])return false;
    active=active||ids[i]==lib.active_;
  }
  return active&&lib.next_>=4;
}
bool FilamentLibrary::saveAll(FilamentStore& store) const {
  if(!store.available()||!store.beginGroup())return false;
  for(unsigned i=0;i<count_;++i)if(!writeRecord(store,records_[i])){store.abortGroup();return false;}
  std::uint8_t b[IndexBytes],readback[IndexBytes];index(b);
  const bool ok=store.replace(0,b,sizeof(b))&&store.read(0,readback,sizeof(readback))&&!std::memcmp(b,readback,sizeof(b))&&store.commitGroup();
  if(!ok)store.abortGroup();
  return ok;
}
bool FilamentLibrary::saveActive(FilamentStore& store) const {
  if(!store.available())return false;
  if(store.empty())return saveAll(store);
  FilamentLibrary persisted;if(!persisted.restore(store)||persisted.count_!=count_)return false;
  for(unsigned i=0;i<count_;++i)if(persisted.records_[i].id!=records_[i].id)return false;
  auto* activeRecord=persisted.find(active_);if(!activeRecord)return false;
  char checked[8];if(!persisted.name(active().name,checked,active_))return false;
  *activeRecord=active();persisted.active_=active_;persisted.next_=next_;persisted.revision_=revision_;
  if(!store.beginGroup())return false;
  if(!writeRecord(store,*activeRecord)){store.abortGroup();return false;}
  std::uint8_t b[IndexBytes],readback[IndexBytes];persisted.index(b);
  const bool ok=store.replace(0,b,sizeof(b))&&store.read(0,readback,sizeof(readback))&&!std::memcmp(b,readback,sizeof(b))&&store.commitGroup();
  if(!ok)store.abortGroup();
  return ok;
}
bool FilamentLibrary::indexReferences(const std::uint8_t (&b)[IndexBytes],std::uint32_t (&ids)[Capacity],unsigned& count) {
  FilamentLibrary candidate;if(!index(b,candidate,ids))return false;count=candidate.count_;return true;
}
bool FilamentLibrary::restore(FilamentStore& store) {
  if(!store.available())return false;
  std::uint8_t b[IndexBytes];std::uint32_t ids[Capacity];FilamentLibrary candidate;
  if(!store.read(0,b,sizeof(b))||!index(b,candidate,ids))return false;
  for(unsigned i=0;i<candidate.count_;++i) {
    std::uint8_t record[RecordBytes];
    if(!store.read(ids[i],record,sizeof(record))||!decode(record,candidate.records_[i])||candidate.records_[i].id!=ids[i])return false;
    for(unsigned n=0;n<i;++n)if(equalName(candidate.records_[n].name,candidate.records_[i].name))return false;
  }
  *this=candidate;return true;
}
}
