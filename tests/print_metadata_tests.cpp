#include "app/print_metadata.hpp"
#include "app/approved_scene.hpp"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": " #x "\n";std::exit(1);}}while(false)
using namespace mpsm_ui;
struct Sink : ActionSink {
  struct Call{std::string verb,payload;};std::vector<Call> calls;unsigned random=0;
  bool submit(const char* verb,const char* payload)override{calls.push_back({verb,payload});return true;}
  bool motionIntent(char (&out)[33])override{std::snprintf(out,sizeof(out),"%032x",++random);return true;}
};
std::uint32_t crc(const std::uint8_t* b,unsigned n){std::uint32_t value=0xffffffff;for(unsigned i=0;i<n;++i){value^=b[i];for(unsigned j=0;j<8;++j)value=(value>>1)^((value&1)?0xedb88320u:0);}return value^0xffffffff;}
std::string hex(const std::uint8_t* b,unsigned n){std::string out;const char digits[]="0123456789ABCDEF";for(unsigned i=0;i<n;++i){out+=digits[b[i]>>4];out+=digits[b[i]&15];}return out;}
std::string prepared(){std::uint8_t bits[128];for(unsigned i=0;i<128;++i)bits[i]=std::uint8_t(i);std::string text="; UI1_TIME 3600\n; UI1_MATERIAL PETG\n";
  for(unsigned i=0;i<4;++i)text+="; UI1_PREVIEW32 "+std::to_string(i)+":"+hex(bits+i*32,32)+"\n";
  char hash[9];std::snprintf(hash,sizeof(hash),"%08X",crc(bits,128));return text+"; UI1_PREVIEW_CRC "+hash+"\nG28\nG1 X1\n";
}
void parsing(){const auto text=prepared();MetadataParser p;for(const char c:text){const auto b=std::uint8_t(c);p.feed(&b,1);}p.finish();CHECK(p.result().seconds==3600&&std::string(p.result().material)=="PETG"&&p.result().previewValid&&p.result().preview[127]==127);
  const std::string malformed="; UI1_PREVIEW32 0:bad\n";p.feed(reinterpret_cast<const std::uint8_t*>(malformed.data()),malformed.size());CHECK(!p.result().previewValid);
  MetadataParser orca;const std::string comment="; estimated printing time (normal mode) = 1h 2m 3s\n; filament_type = PLA\n";orca.feed(reinterpret_cast<const std::uint8_t*>(comment.data()),comment.size());CHECK(orca.result().seconds==3723&&std::string(orca.result().material)=="PLA");
  MetadataParser overflow;const std::string huge="; UI1_TIME "+std::string(300,'9')+"\n; TIME:120\n";overflow.feed(reinterpret_cast<const std::uint8_t*>(huge.data()),huge.size());CHECK(overflow.result().seconds==120);const std::uint8_t zero=0;overflow.feed(&zero,1);CHECK(overflow.result().binary);
}
constexpr const char* idle="0,0,0,200,0,30,0,30,40,10,0,7,0";
void ready(UiController& owner,unsigned now){CHECK(owner.ingest("CAPS","1,65535,120,120,120,170,250,100",now));CHECK(owner.ingest("STATE",idle,now));CHECK(owner.requestJobGuard(now));CHECK(owner.ingest("JOB_REKEY",owner.jobGuard().nonce,now));
  const auto g=std::string(owner.jobGuard().nonce)+",3,0,0,0";CHECK(owner.ingest("JOB_GUARD",g.c_str(),now));CHECK(owner.ingest("FEATURES","1,3",now));CHECK(owner.requestFilesPage(0,now));CHECK(owner.ingest("FILE","0,0,7,part.gcode",now));CHECK(owner.ingest("LIST_END","0,1,7",now));}
void serve(UiController& owner,const std::string& text,unsigned now){const auto& c=owner.fileChunk();CHECK(c.waiting);CHECK(c.offset<=text.size());const auto count=std::min(std::size_t(32),text.size()-c.offset);const auto reply=std::string(c.token)+","+std::to_string(c.offset)+","+std::to_string(text.size())+","+hex(reinterpret_cast<const std::uint8_t*>(text.data()+c.offset),count);CHECK(owner.ingest("F_DATA",reply.c_str(),now));}
void cache(){Sink sink;UiController owner(sink);PrintCache cache(owner);unsigned now=100;ready(owner,now);const auto file=owner.model().files[0];CHECK(cache.begin(file,now));const auto text=prepared();
  for(unsigned i=0;i<100&&cache.state()==PrintCache::State::Reading;++i){CHECK(owner.ingest("STATE",idle,++now));cache.tick(now);if(owner.fileChunk().waiting)serve(owner,text,now);}
  cache.tick(++now);CHECK(cache.state()==PrintCache::State::Ready&&cache.selected().previewValid&&cache.selected().seconds==3600);
  CHECK(cache.launch(now)&&sink.calls.back().verb=="PSTART_T");const auto token=sink.calls.back().payload.substr(0,32);CHECK(owner.ingest("ACK","PSTART_T",now));
  const auto transient=std::string(owner.jobGuard().nonce)+",4,1,1,0",transientTag=std::string(owner.jobGuard().nonce)+",4,"+token;
  CHECK(owner.ingest("JOB_GUARD",transient.c_str(),now)&&owner.ingest("JOB_TAG",transientTag.c_str(),now));cache.tick(now);CHECK(!cache.active(now));
  const auto reset=std::string(owner.jobGuard().nonce)+",5,0,0,0",emptyTag=std::string(owner.jobGuard().nonce)+",5,";
  CHECK(owner.ingest("JOB_GUARD",reset.c_str(),now)&&owner.ingest("JOB_TAG",emptyTag.c_str(),now));cache.tick(now);CHECK(cache.state()==PrintCache::State::Ready); // don't attach to media-start before timer-reset/STATE settles
  CHECK(owner.ingest("STATE","1,10,1200,200,200,60,60,30,40,10,0,7,1",now));
  const auto guard=std::string(owner.jobGuard().nonce)+",6,1,1,0",tag=std::string(owner.jobGuard().nonce)+",6,"+token;CHECK(owner.ingest("JOB_GUARD",guard.c_str(),now));CHECK(owner.ingest("JOB_TAG",tag.c_str(),now));cache.tick(now);CHECK(cache.active(now)&&cache.remaining(now)==2400);
  const auto sent=sink.calls.size();for(unsigned i=0;i<10;++i)cache.tick(now+i);CHECK(sink.calls.size()==sent);CHECK(!owner.requestFileChunk(file.index,file.generation,0,token.c_str(),now)); // zero SD rereads during job
  const auto changed=std::string(owner.jobGuard().nonce)+",7,1,1,0";CHECK(owner.ingest("JOB_GUARD",changed.c_str(),now));CHECK(!owner.ingest("JOB_TAG",tag.c_str(),now));cache.tick(now);CHECK(!cache.active(now)&&cache.state()==PrintCache::State::Empty&&sink.calls.size()==sent);
}
void unknownAndTail(){Sink sink;UiController owner(sink);PrintCache cache(owner);unsigned now=100;ready(owner,now);const auto file=owner.model().files[0];std::string text(24000,';');text+="\n; TIME:600\nG28\n";CHECK(cache.begin(file,now));
  for(unsigned i=0;i<700&&cache.state()==PrintCache::State::Reading;++i){CHECK(owner.ingest("STATE",idle,++now));cache.tick(now);if(owner.fileChunk().waiting)serve(owner,text,now);}
  cache.tick(++now);CHECK(cache.state()==PrintCache::State::Ready&&cache.selected().seconds==600);unsigned read=0;for(const auto& c:sink.calls)if(c.verb=="F_READ")++read;CHECK(read<=513); // only bounded head and tail windows
  CHECK(cache.begin(file,now));cache.tick(++now);const auto sent=sink.calls.size();CHECK(owner.ingest("STATE","1,10,100,200,200,60,60,30,40,10,0,7,1",now));cache.tick(now);CHECK(cache.state()==PrintCache::State::Failed&&sink.calls.size()==sent);
}
void raster(){SceneTile tile;std::uint8_t bits[128]{};bits[0]=0x80;tile.preview(bits);std::uint16_t line[SceneRenderer::Width];SceneRenderer::raster(tile,2,91,nullptr,line);const unsigned left=SceneRenderer::SafeX+(SceneRenderer::SafeWidth-288)/2;CHECK(line[left]!=line[0]);for(unsigned x=0;x<SceneRenderer::SafeX;++x)CHECK(line[x]==line[0]);CHECK(tile.same(tile));}
int main(){parsing();cache();unknownAndTail();raster();std::cout<<"PASS bounded slicer duration/preview parser, prelaunch head/tail cache, tagged job binding, takeover/stale/no SD reread and inset monochrome raster. No hardware.\n";}
