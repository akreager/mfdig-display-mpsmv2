#include "filament_journal.hpp"
#include <cstring>
#include <limits>
namespace mpsm_ui {
namespace {
constexpr std::uint32_t Commit=0x434f4d31;
void put16(std::uint8_t* b,unsigned n){b[0]=std::uint8_t(n);b[1]=std::uint8_t(n>>8);}
void put32(std::uint8_t* b,std::uint32_t n){for(unsigned i=0;i<4;++i)b[i]=std::uint8_t(n>>(8*i));}
unsigned get16(const std::uint8_t* b){return unsigned(b[0])|(unsigned(b[1])<<8);}
std::uint32_t get32(const std::uint8_t* b){return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);}
std::uint32_t crc(const std::uint8_t* b,unsigned n){std::uint32_t v=0xffffffff;for(unsigned i=0;i<n;++i){v^=b[i];for(unsigned j=0;j<8;++j)v=(v>>1)^((v&1)?0xedb88320u:0);}return v^0xffffffff;}
}
int FilamentJournal::blank(unsigned bank,unsigned offset) {
  for(;offset<SectorBytes;offset+=ImageBytes){
    if(!io_.read(Start+bank*SectorBytes+offset,image_,ImageBytes))return -1;
    for(auto word:image_)if(word!=0xffffffffu)return 0;
  }
  return 1;
}
void FilamentJournal::encode(const Snapshot& s,std::uint32_t generation) {
  auto* b=reinterpret_cast<std::uint8_t*>(image_);std::memset(b,0,ImageBytes);
  bool preferences=false;for(unsigned i=0;i<s.count;++i)preferences=preferences||s.slots[i].key==Appearance::Key;
  std::memcpy(b,"MPSP",4);put16(b+4,preferences?2:1);put16(b+6,ImageBytes);put32(b+8,generation);b[12]=std::uint8_t(s.count);put32(b+16,Start);
  for(unsigned i=0;i<s.count;++i){auto* p=b+32+i*72;put32(p,s.slots[i].key);put16(p+4,s.slots[i].length);std::memcpy(p+8,s.slots[i].data,s.slots[i].length);}
  put32(b+1016,crc(b,1016));put32(b+1020,Commit);
}
bool FilamentJournal::decode(Snapshot& out,std::uint32_t& generation,bool prepared,bool canonical) const {
  const auto* b=reinterpret_cast<const std::uint8_t*>(image_);
  const auto marker=get32(b+1020);
  const auto version=get16(b+4);
  if(std::memcmp(b,"MPSP",4)||(version!=1&&version!=2)||get16(b+6)!=ImageBytes||!get32(b+8)||get32(b+16)!=Start||b[12]>(version==1?11:Slots)||get32(b+1016)!=crc(b,1016)||
     (prepared?(marker==Commit||(marker&Commit)!=Commit):marker!=Commit))return false;
  canonical=canonical||prepared;
  if(canonical){for(unsigned i=13;i<32;++i)if((i<16||i>=20)&&b[i])return false;
    for(unsigned i=32+b[12]*72;i<1016;++i)if(b[i])return false;
  }
  Snapshot candidate;candidate.count=b[12];
  for(unsigned i=0;i<candidate.count;++i){const auto* p=b+32+i*72;auto& s=candidate.slots[i];s.key=get32(p);s.length=get16(p+4);
    if(s.length!=(s.key==Appearance::Key?Appearance::Bytes:s.key?FilamentLibrary::RecordBytes:FilamentLibrary::IndexBytes)||p[6]||p[7])return false;
    if(canonical)for(unsigned n=8+s.length;n<72;++n)if(p[n])return false;
    for(unsigned n=0;n<i;++n)if(candidate.slots[n].key==s.key)return false;
    std::memcpy(s.data,p+8,s.length);
    if(s.key==Appearance::Key){bool dark;if(version!=2||!Appearance::decode(s.data,dark))return false;}
    else if(s.key){std::uint8_t record[FilamentLibrary::RecordBytes];FilamentRecord decoded;std::memcpy(record,s.data,sizeof(record));if(!FilamentLibrary::decode(record,decoded)||decoded.id!=s.key)return false;}
    else {std::uint8_t index[FilamentLibrary::IndexBytes];std::uint32_t ids[5];unsigned count;std::memcpy(index,s.data,sizeof(index));if(!FilamentLibrary::indexReferences(index,ids,count))return false;}
  }
  for(unsigned i=0;i<candidate.count;++i)if(candidate.slots[i].key==0){
    std::uint8_t index[FilamentLibrary::IndexBytes];std::uint32_t ids[5];unsigned count;std::memcpy(index,candidate.slots[i].data,sizeof(index));
    if(!FilamentLibrary::indexReferences(index,ids,count))return false;
    for(unsigned n=0;n<count;++n){bool found=false;for(unsigned slot=0;slot<candidate.count;++slot)found=found||candidate.slots[slot].key==ids[n];if(!found)return false;}
  }
  bool preferences=false;for(unsigned i=0;i<candidate.count;++i)preferences=preferences||candidate.slots[i].key==Appearance::Key;
  if((version==2)!=preferences)return false;
  out=candidate;generation=get32(b+8);return true;
}
bool FilamentJournal::completeLibrary(const Snapshot& snapshot) const {
  // Use the actual library validator, including cross-record name/index checks.
  class View final : public FilamentStore {
  public:
    explicit View(const Snapshot& s):s_(s){}
    bool available()const override{return true;}
    bool read(std::uint32_t key,std::uint8_t* out,std::size_t size)override{
      for(unsigned i=0;i<s_.count;++i)if(s_.slots[i].key==key&&s_.slots[i].length==size){std::memcpy(out,s_.slots[i].data,size);return true;}
      return false;
    }
    bool replace(std::uint32_t,const std::uint8_t*,std::size_t)override{return false;}
  private:const Snapshot& s_;
  } view(snapshot);
  FilamentLibrary library;
  unsigned preferences=0;for(unsigned i=0;i<snapshot.count;++i)preferences+=snapshot.slots[i].key==Appearance::Key;
  return (preferences==1&&snapshot.count==1)||(library.restore(view)&&snapshot.count==library.count()+1+preferences);
}
bool FilamentJournal::open() {
  const auto inspection=recovery_.inspection+1;recovery_=Recovery{};recovery_.inspection=inspection;recovery_.state=State::ReadError;
  opened_=grouped_=false;bank_=-1;generation_=0;current_=Snapshot{};
  if(io_.flashBytes()!=0x400000){recovery_.state=State::WrongSize;return false;}
  Snapshot candidate;
  for(unsigned bank=0;bank<2;++bank){std::uint32_t gen=0;
    if(!io_.read(Start+bank*SectorBytes,image_,ImageBytes))return false;
    if(decode(candidate,gen)){if(gen>generation_){current_=candidate;generation_=gen;bank_=int(bank);}}
  }
  if(bank_>=0){opened_=true;recovery_.state=State::Ready;return true;}
  // A first-use region must be erased in BOTH complete sectors, not just headers.
  const int erased[2]={blank(0),blank(1)};
  if(erased[0]<0||erased[1]<0)return false;
  if(erased[0]&&erased[1]){opened_=true;recovery_.state=State::Blank;return true;}
  recovery_.state=State::Preserved;
  // Only a single complete, canonical CRC-valid prepared body with the OTHER
  // entire bank and its own unused tail erased can be completed without erase.
  for(unsigned bank=0;bank<2;++bank){
    if(!erased[1-bank])continue;
    if(!io_.read(Start+bank*SectorBytes,image_,ImageBytes)){recovery_.state=State::ReadError;return false;}
    std::uint32_t gen=0;
    if(!decode(candidate,gen,true)||!completeLibrary(candidate))continue;
    const auto checksum=image_[254],marker=image_[255];const int tail=blank(bank,ImageBytes);
    if(tail<0){recovery_.state=State::ReadError;return false;}
    if(tail){staged_=candidate;recovery_.state=State::Prepared;recovery_.bank=std::int8_t(bank);recovery_.generation=gen;recovery_.checksum=checksum;recovery_.marker=marker;}
  }
  return false;
}
void FilamentJournal::uncertain(){opened_=grouped_=false;recovery_.state=State::Uncertain;++recovery_.inspection;}
bool FilamentJournal::sameSnapshot(const Snapshot& a,const Snapshot& b){
  if(a.count!=b.count)return false;
  for(unsigned i=0;i<a.count;++i)if(a.slots[i].key!=b.slots[i].key||a.slots[i].length!=b.slots[i].length||std::memcmp(a.slots[i].data,b.slots[i].data,a.slots[i].length))return false;
  return true;
}
bool FilamentJournal::recoverPrepared(const Recovery& expected){
  if(grouped_||expected.state!=State::Prepared||recovery_.state!=State::Prepared||expected.inspection!=recovery_.inspection||expected.bank!=recovery_.bank||expected.generation!=recovery_.generation||expected.checksum!=recovery_.checksum||expected.marker!=recovery_.marker||!io_.safe())return false;
  ++recovery_.inspection; // one-use inspection; every retry needs a fresh review
  if(io_.flashBytes()!=0x400000){recovery_.state=State::WrongSize;return false;}
  const auto address=Start+unsigned(recovery_.bank)*SectorBytes;
  if(!io_.read(address,image_,ImageBytes)){recovery_.state=State::ReadError;return false;}
  std::uint32_t gen=0;
  // Compare the full canonical records to the cached inspection, not only CRC:
  // nested record CRCs can leave the outer CRC unchanged after a valid edit.
  if(!decode(current_,gen,true)||!completeLibrary(current_)||gen!=expected.generation||image_[254]!=expected.checksum||image_[255]!=expected.marker||!sameSnapshot(current_,staged_)){recovery_.state=State::Preserved;return false;}
  const int tail=blank(unsigned(recovery_.bank),ImageBytes),other=blank(1-unsigned(recovery_.bank));
  if(tail<0||other<0){recovery_.state=State::ReadError;return false;}
  if(!tail||!other){recovery_.state=State::Preserved;return false;}
  const std::uint32_t marker=Commit;
  if(!io_.safe())return false;
  if(!io_.write(address+1020,&marker,4)){uncertain();return false;}
  if(!io_.read(address,image_,ImageBytes)||!decode(current_,gen,false,true)||gen!=expected.generation||image_[254]!=expected.checksum||!sameSnapshot(current_,staged_)){uncertain();return false;}
  bank_=expected.bank;generation_=gen;opened_=true;recovery_.state=State::Ready;
  return true;
}
bool FilamentJournal::read(std::uint32_t key,std::uint8_t* out,std::size_t bytes) {
  if(!opened_||!out)return false;
  const auto& source=grouped_?staged_:current_;
  for(unsigned i=0;i<source.count;++i)if(source.slots[i].key==key&&source.slots[i].length==bytes){std::memcpy(out,source.slots[i].data,bytes);return true;}
  return false;
}
bool FilamentJournal::beginGroup(){if(!opened_||grouped_||!io_.safe())return false;staged_=current_;grouped_=true;return true;}
bool FilamentJournal::replace(std::uint32_t key,const std::uint8_t* bytes,std::size_t length) {
  if(!opened_||!bytes||length!=(key==Appearance::Key?Appearance::Bytes:key?FilamentLibrary::RecordBytes:FilamentLibrary::IndexBytes))return false;
  if(key==Appearance::Key){bool dark;if(!Appearance::decode(bytes,dark))return false;}
  else if(key){std::uint8_t b[FilamentLibrary::RecordBytes];FilamentRecord record;std::memcpy(b,bytes,sizeof(b));if(!FilamentLibrary::decode(b,record)||record.id!=key)return false;}
  const bool own=!grouped_;if(own&&!beginGroup())return false;
  unsigned slot=staged_.count;for(unsigned i=0;i<staged_.count;++i)if(staged_.slots[i].key==key)slot=i;
  if(slot==Slots){if(own)abortGroup();return false;}
  if(slot==staged_.count)++staged_.count;
  auto& entry=staged_.slots[slot];entry.key=key;entry.length=std::uint16_t(length);std::memset(entry.data,0,sizeof(entry.data));std::memcpy(entry.data,bytes,length);
  if(!key){std::uint8_t b[FilamentLibrary::IndexBytes];std::uint32_t ids[5];unsigned count;std::memcpy(b,bytes,sizeof(b));
    if(!FilamentLibrary::indexReferences(b,ids,count)){if(own)abortGroup();return false;}
    Snapshot clean;for(unsigned i=0;i<staged_.count;++i){bool retain=!staged_.slots[i].key||staged_.slots[i].key==Appearance::Key;for(unsigned n=0;n<count;++n)retain=retain||staged_.slots[i].key==ids[n];if(retain)clean.slots[clean.count++]=staged_.slots[i];}staged_=clean;
  }
  return !own||commitGroup();
}
bool FilamentJournal::commit(const Snapshot& snapshot) {
  if(!io_.safe()||generation_==std::numeric_limits<std::uint32_t>::max())return false;
  const unsigned target=bank_==0?1:0;const auto address=Start+target*SectorBytes;
  if(!io_.erase(address/SectorBytes)){uncertain();return false;}
  encode(snapshot,generation_+1);image_[255]=0xffffffff;
  if(!io_.safe()||!io_.write(address,image_,1020)){uncertain();return false;}
  // Decode after body verification needs the expected commit marker in RAM only.
  const auto expected=crc(reinterpret_cast<const std::uint8_t*>(image_),1016);
  if(!io_.read(address,image_,ImageBytes)||get32(reinterpret_cast<const std::uint8_t*>(image_)+1016)!=expected||crc(reinterpret_cast<const std::uint8_t*>(image_),1016)!=expected||image_[255]!=0xffffffff){uncertain();return false;}
  const std::uint32_t marker=Commit;
  if(!io_.safe()||!io_.write(address+1020,&marker,4)||!io_.read(address,image_,ImageBytes)){uncertain();return false;}
  Snapshot verify;std::uint32_t gen=0;
  if(!decode(verify,gen)||gen!=generation_+1){uncertain();return false;}
  current_=verify;generation_=gen;bank_=int(target);recovery_.state=State::Ready;++recovery_.inspection;return true;
}
bool FilamentJournal::commitGroup(){if(!grouped_||!opened_)return false;const bool ok=commit(staged_);grouped_=false;return ok;}
}
