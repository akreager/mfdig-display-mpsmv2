#include "app/filament_journal.hpp"
#include "app/rotary_entry.hpp"
#include "app/painter.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": " #x "\n";std::exit(1);} }while(false)
using namespace mpsm_ui;
struct Flash : JournalIo {
  std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(0x400000,0xa5);
  bool safeFlag=true;unsigned mutations=0,failAt=0,partialBytes=64,reads=0,failReadAt=0,eraseCalls=0;bool partial=false,failReadAfterMarker=false;
  std::uint32_t geometry=0x400000;
  std::vector<std::pair<std::uint32_t,std::size_t>> writes;
  Flash(){std::fill(bytes.begin()+FilamentJournal::Start,bytes.begin()+FilamentJournal::End,0xff);}
  std::uint32_t flashBytes()const override{return geometry;}
  bool safe()override{return safeFlag;}
  bool read(std::uint32_t addr,std::uint32_t* out,std::size_t n)override{CHECK(!(addr&3)&&!(n&3)&&addr>=FilamentJournal::Start&&addr+n<=FilamentJournal::End);if(++reads==failReadAt||(failReadAfterMarker&&!writes.empty()&&writes.back().second==4))return false;std::memcpy(out,bytes.data()+addr,n);return true;}
  bool erase(std::uint32_t sector)override{CHECK(sector==1016||sector==1017);++eraseCalls;++mutations;if(mutations==failAt&&!partial)return false;std::fill(bytes.begin()+sector*4096,bytes.begin()+(sector+1)*4096,0xff);return mutations!=failAt;}
  bool write(std::uint32_t addr,const std::uint32_t* data,std::size_t n)override{CHECK(!(addr&3)&&!(n&3)&&addr>=FilamentJournal::Start&&addr+n<=FilamentJournal::End);++mutations;if(mutations==failAt&&!partial)return false;
    writes.emplace_back(addr,n);const auto* src=reinterpret_cast<const std::uint8_t*>(data);const auto count=mutations==failAt?std::min<std::size_t>(n,partialBytes):n;
    for(std::size_t i=0;i<count;++i){CHECK((bytes[addr+i]&src[i])==src[i]);bytes[addr+i]&=src[i];}return mutations!=failAt;
  }
  void outsideIntact()const{CHECK(std::all_of(bytes.begin(),bytes.begin()+FilamentJournal::Start,[](std::uint8_t b){return b==0xa5;}));CHECK(std::all_of(bytes.begin()+FilamentJournal::End,bytes.end(),[](std::uint8_t b){return b==0xa5;}));}
};
void records() {
  FilamentLibrary library;CHECK(library.count()==3&&library.active().hot==200&&library.active().bed==60);
  CHECK(library.active().lengths[0]==200&&library.active().lengths[1]==50&&library.active().lengths[2]==100);
  CHECK(!library.create("pla")&&!library.create("")&&!library.create("12345678"));
  CHECK(library.create("a/b"));const auto id=library.activeId();CHECK(id==4&&library.rename(id,"MiXeD"));
  CHECK(library.activeId()==id&&library.create("fifth")&&library.count()==5&&!library.create("sixth"));
  CHECK(library.remove(id)&&library.create("new"));CHECK(library.activeId()==6);
  std::uint8_t b[FilamentLibrary::RecordBytes];CHECK(FilamentLibrary::encode(library.active(),b));FilamentRecord decoded;
  CHECK(FilamentLibrary::decode(b,decoded)&&decoded.id==6);b[21]^=1;CHECK(!FilamentLibrary::decode(b,decoded));
  const auto revision=library.revision();std::uint16_t values[4]{1,2,3,4};
  CHECK(!library.loadingAll(values,revision-1)&&library.loadingAll(values,revision));
  CHECK(library.loading(library.activeId(),0,55)&&library.at(0).lengths[0]==1);
  library.reset();CHECK(library.count()==3&&library.create("after")&&library.activeId()==7); // IDs not reused
  CHECK(library.remove(1)&&library.remove(2)&&library.remove(3)&&!library.remove(library.activeId()));
}
void durable() {
  Flash flash;FilamentJournal store(flash);CHECK(store.open()&&store.empty()&&flash.mutations==0);
  FilamentLibrary library;CHECK(library.saveActive(store));CHECK(flash.mutations==3); // one erase/body/commit, not four file rewrites
  FilamentJournal reboot(flash);CHECK(reboot.open());FilamentLibrary restored;CHECK(restored.restore(reboot));CHECK(restored.count()==3);
  CHECK(library.preheat(1,215,65)&&library.saveActive(store));
  FilamentLibrary exact;CHECK(exact.restore(store)&&exact.active().hot==215);
  CHECK(library.rename(1,"tmp")&&library.rename(2,"PLA")&&library.rename(1,"PETG")&&library.saveAll(store));
  CHECK(exact.restore(store)&&std::string(exact.at(0).name)=="PETG"&&std::string(exact.at(1).name)=="PLA");
  for(unsigned i=0;i<12;++i){CHECK(library.create("extra"));const auto id=library.activeId();CHECK(library.saveAll(store)&&library.remove(id)&&library.saveAll(store));}
  flash.outsideIntact();
  const auto before=flash.mutations;flash.safeFlag=false;CHECK(!library.saveAll(store)&&flash.mutations==before);
  Flash unknown;unknown.bytes[FilamentJournal::Start+3000]=0;FilamentJournal blocked(unknown);CHECK(!blocked.open()&&unknown.mutations==0);
}
void failures() {
  Flash original;FilamentJournal seed(original);CHECK(seed.open());FilamentLibrary library;CHECK(library.saveAll(seed));
  for(unsigned failure=1;failure<=3;++failure)for(bool partial:{false,true}) {
    Flash flash=original;flash.failAt=flash.mutations+failure;flash.partial=partial;
    FilamentJournal store(flash);CHECK(store.open());CHECK(library.preheat(1,210,60));CHECK(!library.saveAll(store));
    CHECK(!store.available()); // uncertain programming never auto-retries
    FilamentJournal reboot(flash);CHECK(reboot.open());FilamentLibrary restored;CHECK(restored.restore(reboot));
    CHECK(restored.active().hot==200||restored.active().hot==210);flash.outsideIntact();
  }
  Flash tornFirst;tornFirst.failAt=2;tornFirst.partial=true;FilamentJournal fresh(tornFirst);CHECK(fresh.open());CHECK(!library.saveAll(fresh));
  FilamentJournal blocked(tornFirst);CHECK(!blocked.open()); // no valid bank: preserve unknown/incomplete first-use data
}
void keyboard() {
  RotaryEntry entry;CHECK(entry.begin("",7));entry.turn(1);CHECK(entry.click()==RotaryEntry::Event::None);entry.turn(-1);entry.click();
  CHECK(entry.phase()==RotaryEntry::Phase::Characters&&entry.character()=='a');entry.turn(2);CHECK(entry.character()=='c');entry.click();
  entry.hold();entry.click();CHECK(entry.character()=='C');entry.hold();entry.turn(1);entry.click();CHECK(entry.character()=='0');
  entry.turn(4);entry.click();entry.hold();entry.click();CHECK(entry.character()=='C'); // Alphabet retains case/letter
  entry.hold();entry.turn(2);entry.click();CHECK(std::string(entry.value())=="c"&&entry.phase()==RotaryEntry::Phase::Controls);
  entry.click();CHECK(!*entry.value()&&entry.phase()==RotaryEntry::Phase::Controls);entry.turn(1);entry.click(); // resume
  for(unsigned i=0;i<8;++i)entry.click();
  CHECK(std::strlen(entry.value())==7&&entry.error()==RotaryEntry::Error::Full);
  entry.hold();entry.turn(4);entry.click();CHECK(entry.phase()==RotaryEntry::Phase::Confirm&&entry.selection()==0);
  entry.click();CHECK(entry.phase()==RotaryEntry::Phase::Controls);entry.turn(5);entry.click();entry.turn(1);CHECK(entry.click()==RotaryEntry::Event::Cancel);
  CHECK(entry.begin("ABC",7));entry.turn(1);entry.click();entry.turn(1);CHECK(entry.click()==RotaryEntry::Event::Done);
  bool different=false;for(unsigned x=0;x<5;++x)different=different||fontColumn('a',x)!=fontColumn('A',x);CHECK(different);
}
void recovery(){
  using State=FilamentStore::State;const auto start=FilamentJournal::Start;
  Flash prepared;FilamentJournal initial(prepared);FilamentLibrary intended;CHECK(intended.create("Saved")&&intended.preheat(intended.activeId(),215,65));
  CHECK(initial.open());prepared.failAt=3;CHECK(!intended.saveAll(initial));CHECK(initial.recovery().state==State::Uncertain);
  CHECK(!initial.recoverPrepared(initial.recovery()));const auto original=prepared.bytes;const auto mutations=prepared.mutations;
  FilamentJournal inspect(prepared);CHECK(!inspect.open()&&inspect.recovery().state==State::Prepared&&!inspect.available());CHECK(prepared.bytes==original&&prepared.mutations==mutations);
  auto plan=inspect.recovery();prepared.safeFlag=false;CHECK(!inspect.recoverPrepared(plan)&&prepared.mutations==mutations);prepared.safeFlag=true;
  CHECK(!inspect.recheck());CHECK(!inspect.recoverPrepared(plan)&&prepared.mutations==mutations); // inspection changed: review again
  plan=inspect.recovery();CHECK(inspect.recoverPrepared(plan));CHECK(prepared.mutations==mutations+1&&prepared.eraseCalls==1);
  CHECK(prepared.writes.back()==std::make_pair(start+1020,std::size_t(4)));
  for(unsigned i=0;i<prepared.bytes.size();++i)if(i<start+1020||i>=start+1024)CHECK(prepared.bytes[i]==original[i]);
  FilamentLibrary restored;CHECK(restored.restore(inspect)&&std::string(restored.active().name)=="Saved"&&restored.active().hot==215);prepared.outsideIntact();
  for(unsigned cut=0;cut<=4;++cut){Flash flash;flash.bytes=original;FilamentJournal store(flash);CHECK(!store.open()&&store.recovery().state==State::Prepared);const auto expected=store.recovery();
    flash.failAt=1;flash.partial=true;flash.partialBytes=cut;CHECK(!store.recoverPrepared(expected)&&store.recovery().state==State::Uncertain&&!store.available());
    const auto count=flash.mutations;CHECK(!store.recoverPrepared(expected)&&flash.mutations==count); // no ambiguous retry
    FilamentJournal reboot(flash);const bool ready=reboot.open();CHECK(ready==(cut==4));CHECK(reboot.recovery().state==(cut==4?State::Ready:State::Prepared));CHECK(flash.mutations==count&&flash.eraseCalls==0);flash.outsideIntact();
  }
  for(unsigned corrupt:{0u,4u,80u,1016u,1020u,3000u,4096u+3000u}){Flash flash;flash.bytes=original;flash.bytes[start+corrupt]^=1;
    FilamentJournal blocked(flash);CHECK(!blocked.open()&&blocked.recovery().state==State::Preserved);const auto before=flash.bytes;CHECK(!blocked.recoverPrepared(blocked.recovery())&&flash.bytes==before&&flash.mutations==0);
  }
  Flash both;both.bytes=original;std::copy(original.begin()+start,original.begin()+start+1024,both.bytes.begin()+start+4096);FilamentJournal ambiguous(both);CHECK(!ambiguous.open()&&ambiguous.recovery().state==State::Preserved&&both.mutations==0);
  Flash bank1;bank1.bytes=both.bytes;std::fill(bank1.bytes.begin()+start,bank1.bytes.begin()+start+4096,0xff);FilamentJournal second(bank1);CHECK(!second.open()&&second.recovery().bank==1);CHECK(second.recoverPrepared(second.recovery())&&bank1.eraseCalls==0&&bank1.writes.back().first==start+4096+1020);
  Flash small;small.geometry=0x100000;FilamentJournal wrong(small);CHECK(!wrong.open()&&wrong.recovery().state==State::WrongSize&&small.reads==0&&small.mutations==0);
  Flash unreadable;unreadable.bytes=original;unreadable.failReadAt=1;FilamentJournal fault(unreadable);CHECK(!fault.open()&&fault.recovery().state==State::ReadError&&unreadable.mutations==0);
  // Physical bytes changing while confirmation is displayed cannot inherit it.
  Flash changed;changed.bytes=original;FilamentJournal bound(changed);CHECK(!bound.open());const auto old=bound.recovery();changed.bytes[start+64]^=1;CHECK(!bound.recoverPrepared(old)&&changed.mutations==0);
  const auto checksum=[&](Flash& flash){std::uint32_t v=0xffffffff;for(unsigned i=0;i<1016;++i){v^=flash.bytes[start+i];for(unsigned n=0;n<8;++n)v=(v>>1)^((v&1)?0xedb88320u:0);}v^=0xffffffff;for(unsigned n=0;n<4;++n)flash.bytes[start+1016+n]=std::uint8_t(v>>(n*8));};
  Flash validChange;validChange.bytes=original;FilamentJournal revised(validChange);CHECK(!revised.open());const auto stale=revised.recovery();
  auto record=intended.at(0);record.hot=201;std::uint8_t encoded[FilamentLibrary::RecordBytes];CHECK(FilamentLibrary::encode(record,encoded));std::copy(encoded,encoded+sizeof(encoded),validChange.bytes.begin()+start+40);checksum(validChange);
  CHECK(!revised.recoverPrepared(stale)&&revised.recovery().state==State::Preserved&&validChange.mutations==0); // a DIFFERENT valid body still needs a new inspection/approval (even if nested CRCs collide)
  CHECK(!revised.recheck()&&revised.recovery().state==State::Prepared&&revised.recoverPrepared(revised.recovery()));
  Flash duplicate;duplicate.bytes=original;record=intended.at(1);std::strcpy(record.name,"PLA");CHECK(FilamentLibrary::encode(record,encoded));std::copy(encoded,encoded+sizeof(encoded),duplicate.bytes.begin()+start+112);checksum(duplicate);
  FilamentJournal names(duplicate);CHECK(!names.open()&&names.recovery().state==State::Preserved&&duplicate.mutations==0); // CRC alone isn't library validity
  Flash reserved;reserved.bytes=original;reserved.bytes[start+20]=1;checksum(reserved);FilamentJournal noncanonical(reserved);CHECK(!noncanonical.open()&&noncanonical.recovery().state==State::Preserved&&reserved.mutations==0);
  Flash future;future.bytes=original;future.bytes[start+4]=2;checksum(future);FilamentJournal unknownVersion(future);CHECK(!unknownVersion.open()&&unknownVersion.recovery().state==State::Preserved&&future.mutations==0);
  Flash noIndex;FilamentJournal orphan(noIndex);CHECK(orphan.open());record=intended.at(0);CHECK(FilamentLibrary::encode(record,encoded)&&orphan.replace(record.id,encoded,sizeof(encoded)));std::fill(noIndex.bytes.begin()+start+1020,noIndex.bytes.begin()+start+1024,0xff);
  FilamentJournal missing(noIndex);CHECK(!missing.open()&&missing.recovery().state==State::Preserved);
  Flash verifyFail;verifyFail.bytes=original;FilamentJournal verify(verifyFail);CHECK(!verify.open());const auto proof=verify.recovery();verifyFail.failReadAfterMarker=true;
  CHECK(!verify.recoverPrepared(proof)&&verify.recovery().state==State::Uncertain&&verifyFail.mutations==1);CHECK(!verify.recoverPrepared(proof)&&verifyFail.mutations==1);
  verifyFail.failReadAfterMarker=false;CHECK(verify.recheck()&&verifyFail.mutations==1); // explicit read-only reopen discovers completed marker
}
void preferences(){Flash flash;FilamentJournal store(flash);CHECK(store.open()&&store.empty());CHECK(Appearance::save(store,false)&&store.empty());bool dark=true;CHECK(Appearance::load(store,dark)&&!dark);FilamentLibrary library;CHECK(library.create("Saved")&&library.saveActive(store)&&!store.empty());
  CHECK(Appearance::save(store,true)&&Appearance::load(store,dark)&&dark);CHECK(library.remove(library.activeId())&&library.saveAll(store)&&Appearance::load(store,dark)&&dark);FilamentJournal boot(flash);CHECK(boot.open()&&Appearance::load(boot,dark)&&dark);flash.outsideIntact();
  Flash torn;torn.failAt=3;FilamentJournal first(torn);CHECK(first.open()&&!Appearance::save(first,false));FilamentJournal repair(torn);CHECK(!repair.open()&&repair.recovery().state==FilamentStore::State::Prepared);CHECK(repair.recoverPrepared(repair.recovery())&&repair.empty()&&Appearance::load(repair,dark)&&!dark);torn.outsideIntact();
}
int main(){records();durable();failures();keyboard();recovery();preferences();std::cout<<"PASS bounded profile/journal/preferences/keyboard, v1/v2 preservation and explicit no-erase commit recovery; no collateral bytes or hardware.\n";}
