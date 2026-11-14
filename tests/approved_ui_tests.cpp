#include "app/approved_ui.hpp"
#include "app/filament_journal.hpp"
#include "app/boot_splash.hpp"
#include "app/native_font.hpp"
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <map>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << __LINE__ << ": " #x "\n"; std::exit(1); } } while(false)
using namespace mpsm_ui;
struct Memory final : SpanSink {
  std::vector<std::uint16_t> pixels = std::vector<std::uint16_t>(854*480,0xdead);
  unsigned writes = 0, pixelsWritten = 0;
  bool exact = false, failOnce = false;
  std::vector<unsigned> rowsWritten;
  struct Span {unsigned x,y,count;};std::vector<Span> spans;
  bool write(unsigned x, unsigned y, unsigned count, const std::uint16_t* data) override {
    CHECK(count && x+count <= 854 && y < 480);
    ++writes;
    rowsWritten.push_back(y);
    spans.push_back({x,y,count});
    for (unsigned i = 0; i < count; ++i) {
      if (exact) CHECK(pixels[y*854+x+i] != data[i]);
      pixels[y*854+x+i] = data[i]; ++pixelsWritten;
      if (failOnce && i == count/2) { failOnce = false; return false; }
    }
    return true;
  }
};
void drain(SceneRenderer& renderer, Memory& memory, const ApprovedScene& scene) {
  for (unsigned i = 0; i < 2000; ++i) {
    const unsigned old = memory.pixelsWritten;
    const bool done = renderer.paint(memory,scene);
    CHECK(memory.pixelsWritten-old <= 854);
    if (done) return;
  }
  CHECK(false);
}
void compare(const Memory& memory, const ApprovedScene& scene) {
  std::uint16_t pixels[854];
  std::uint8_t mask[128];
  for (unsigned band = 0; band < 8; ++band) {
    CHECK(decodeIcon(scene.tiles[band].icon,mask));
    for (unsigned y = SceneRenderer::firstRow(band,scene.tiles[band].printPage); y < SceneRenderer::lastRow(band,scene.tiles[band].printPage); ++y) {
      SceneRenderer::raster(scene.tiles[band],band,y,mask,pixels);
      CHECK(std::equal(pixels,pixels+854,memory.pixels.begin()+y*854));
    }
  }
}
void rendererTests() {
  SceneRenderer renderer; Memory memory; ApprovedScene scene;
  scene.tiles[1].label("MPSM"); scene.tiles[2].icon = Icon::Print; scene.tiles[2].label("Start Print"); scene.tiles[2].focused = true;
  scene.tiles[3].icon = Icon::Move; scene.tiles[3].label("Prepare");
  scene.tiles[4].icon = Icon::Settings; scene.tiles[4].label("Settings");
  scene.tiles[5].label("H 20/0  B 20/0\nPLA");
  drain(renderer,memory,scene); CHECK(memory.pixelsWritten == 854*480); compare(memory,scene);
  const auto writes = memory.writes; CHECK(renderer.paint(memory,scene)); CHECK(memory.writes == writes);
  // Focus is ONLY a2px outline. Clear all old-border pixels before any new
  // border write, even when the new focus is explicitly given priority.
  memory.exact=true;const auto beforeFocus=memory.pixelsWritten;memory.rowsWritten.clear();
  scene.tiles[2].focused=false;scene.tiles[3].focused=true;
  for(unsigned calls=0;!renderer.paint(memory,scene,3);++calls)CHECK(calls<1000);
  CHECK(memory.pixelsWritten-beforeFocus<7200);CHECK(!memory.rowsWritten.empty());bool newSeen=false;
  for(auto y:memory.rowsWritten){if(y>=168)newSeen=true;else CHECK(!newSeen);}
  compare(memory,scene);
  const auto interior=memory.pixels[125*854+400];CHECK(interior==0x1947); // cardfill, not highlightfill
  memory.exact = false; // near pixel gaps coalesce to avoid repeated LCD windows
  scene.tiles[2].focused = true; scene.tiles[3].focused = false;
  scene.tiles[5].label("H 21/0  B 20/0\nPLA");
  drain(renderer,memory,scene); compare(memory,scene);
  // Change input mid-band: finish one immutable band, then converge to newest
  // semantic description. There is no stored second frame or motion queue.
  scene.tiles[2].label("First");
  for (unsigned i = 0; i < 30; ++i) CHECK(!renderer.paint(memory,scene));
  scene.tiles[2].label("Latest"); drain(renderer,memory,scene); compare(memory,scene);
  memory.exact=false;memory.failOnce=true;scene.tiles[2].focused=false;scene.tiles[3].focused=true;
  drain(renderer,memory,scene);compare(memory,scene); // partial outlinewrite repairs immutable fullscanline
  memory.exact = false; memory.failOnce = true;
  scene.tiles[4].label("Changed after IO fault"); drain(renderer,memory,scene); compare(memory,scene);
  for (auto& tile : scene.tiles) tile.theme = Theme::Light;
  drain(renderer,memory,scene); compare(memory,scene);
  scene.tiles[3].carousel("Quit","Switch Case","Symbols");
  scene.tiles[2].label("Name: MiXeD");scene.tiles[4].label("a");scene.tiles[4].layout=TileLayout::Character;
  drain(renderer,memory,scene);compare(memory,scene);
  // Safe border contains background only; fonts are 35px tall, icons 64px.
  for (unsigned y = 0; y < 480; ++y) for (unsigned x = 0; x < 854; ++x)
    if (x < 26 || x >= 828 || y < 15 || y >= 465) CHECK(memory.pixels[y*854+x] == 0xf7be);
  renderer.invalidate(); drain(renderer,memory,scene); compare(memory,scene);
  for (unsigned i = 0; i < unsigned(Icon::None); ++i) {
    std::uint8_t mask[128]; CHECK(decodeIcon(Icon(i),mask));
    CHECK(std::any_of(mask,mask+128,[](std::uint8_t byte){ return byte != 0; }));
  }
}
void visibleStartupSplash(){
  SceneRenderer renderer;Memory memory;std::fill(memory.pixels.begin(),memory.pixels.end(),0x10e4);
  renderer.backgroundPainted(Theme::Dark);const auto splash=bootSplash();drain(renderer,memory,splash);compare(memory,splash);
  unsigned ink=0;for(unsigned y=200;y<310;++y)for(unsigned x=250;x<605;++x)ink+=memory.pixels[y*854+x]!=0x10e4;
  CHECK(ink>1000&&BootSplashVisibleMs>=300);
}
void pageTransitionTests(){
  SceneRenderer renderer;Memory memory;ApprovedScene old,next,base;old.pageKey=1;next.pageKey=2;
  for(unsigned i:{2u,3u,4u,7u}){old.tiles[i].label("AAAA old page");next.tiles[i].label("BBBB new page");}
  drain(renderer,memory,old);
  std::vector<std::uint16_t> oldPixels=memory.pixels,basePixels(854*480),newPixels(854*480);std::uint16_t line[854];std::uint8_t icon[128]{};
  for(unsigned band=0;band<8;++band)for(unsigned y=SceneRenderer::firstRow(band);y<SceneRenderer::lastRow(band);++y){SceneRenderer::raster(base.tiles[band],band,y,icon,line);std::copy(line,line+854,basePixels.begin()+y*854);SceneRenderer::raster(next.tiles[band],band,y,icon,line);std::copy(line,line+854,newPixels.begin()+y*854);}
  bool newSeen=false,cleared=false;for(unsigned n=0;n<2000;++n){const bool done=renderer.paint(memory,next,2);if(!newSeen){bool arriving=false;for(unsigned i=0;i<newPixels.size();++i)if(newPixels[i]!=basePixels[i]&&oldPixels[i]==basePixels[i]&&memory.pixels[i]==newPixels[i]){arriving=true;break;}if(arriving){CHECK(cleared);newSeen=true;}else{cleared=true;for(unsigned i=0;i<oldPixels.size();++i)if(oldPixels[i]!=basePixels[i]&&memory.pixels[i]!=basePixels[i]){cleared=false;break;}}}if(done)break;CHECK(n<1999);}CHECK(newSeen);compare(memory,next);
  // Mid-transition input, partial I/O, themes and Print geometry converge.
  for(unsigned calls:{1u,40u,200u,450u,700u}){renderer.invalidate();drain(renderer,memory,old);for(unsigned i=0;i<calls;++i)renderer.paint(memory,next);auto latest=old;latest.pageKey=3;for(auto& tile:latest.tiles){tile.theme=Theme::Light;tile.printPage=true;}memory.failOnce=true;drain(renderer,memory,latest);compare(memory,latest);}
  renderer.invalidate();std::fill(memory.pixels.begin(),memory.pixels.end(),0x10e4);renderer.backgroundPainted(Theme::Dark);ApprovedScene splash;splash.pageKey=0xffff;for(auto& tile:splash.tiles)tile.layout=TileLayout::Blank;splash.tiles[1].header("MPSM","Starting",Icon::Print,0,0);const auto before=memory.pixelsWritten;memory.rowsWritten.clear();drain(renderer,memory,splash);CHECK(memory.pixelsWritten-before<854*70);for(auto y:memory.rowsWritten)CHECK(y>=15&&y<85);compare(memory,splash);drain(renderer,memory,old);compare(memory,old);
}
void temperatureCellTests(){SceneTile first,second;first.footer("004/000\xB0" "C","016/000\xB0" "C","PLA");second.footer("016/200\xB0" "C","099/100\xB0" "C","PLA");std::uint16_t a[854],b[854];std::uint8_t mask[128]{};for(unsigned y=405;y<465;++y){SceneRenderer::raster(first,5,y,mask,a);SceneRenderer::raster(second,5,y,mask,b);for(unsigned x=0;x<854;++x){const bool hot=(x>=78&&x<138)||(x>=158&&x<218),bed=(x>=348&&x<408)||(x>=428&&x<488);if(!hot&&!bed)CHECK(a[x]==b[x]);}}}
void bluePalette(){
  const auto rgb=[](unsigned hex){return std::uint16_t(((hex>>19)&31)<<11|((hex>>10)&63)<<5|((hex>>3)&31));};
  for(auto theme:{Theme::Dark,Theme::Light}){
    SceneTile tile;tile.theme=theme;tile.focused=true;tile.label("Focus");std::uint16_t line[854];std::uint8_t mask[128]{};
    const auto accent=rgb(theme==Theme::Dark?0x39baff:0x0069b4),focus=rgb(theme==Theme::Dark?0x153c62:0xd8edff),textColor=rgb(theme==Theme::Dark?0xb8e4ff:0x00518e);
    SceneRenderer::raster(tile,2,91,mask,line);CHECK(line[427]==accent);
    tile.footer("020/000\xB0" "C","021/000\xB0" "C","PLA");SceneRenderer::raster(tile,5,420,mask,line);CHECK(line[703]==focus);
    unsigned ink=0;for(unsigned y=425;y<455;++y){SceneRenderer::raster(tile,5,y,mask,line);for(unsigned x=620;x<790;++x)ink+=line[x]==textColor;}CHECK(ink>0);
    tile.label("Warning");tile.style=TileStyle::Warning;const auto amber=rgb(theme==Theme::Dark?0xf0bd87:0x94571b);ink=0;for(unsigned y=410;y<460;++y){SceneRenderer::raster(tile,5,y,mask,line);for(auto pixel:line)ink+=pixel==amber;}CHECK(ink>0&&amber!=accent);
  }
}
void losslessFont(){
  CHECK(NativeFontDecodedBytes==25369&&sizeof(NativeGlyph)==7);
  std::uint64_t pixels=14695981039346656037ull,metrics=pixels;
  const auto add=[](std::uint64_t& hash,unsigned byte){hash=(hash^byte)*1099511628211ull;};
  for(unsigned i=0;i<NativeFontDecodedBytes;++i)add(pixels,nativeFontByte(i));
  for(unsigned face=0;face<3;++face)for(unsigned n=0;n<96;++n){const auto g=nativeGlyph(NativeFont(face),n==95?176:n+32);for(auto byte:{unsigned(g.offset&255),unsigned(g.offset>>8),unsigned(g.width),unsigned(g.height),unsigned(std::uint8_t(g.x)),unsigned(std::uint8_t(g.y)),unsigned(g.advance)})add(metrics,byte);CHECK(unsigned(g.offset)+((unsigned(g.width)+3)/4)*g.height<=NativeFontDecodedBytes);}
  CHECK(pixels==0x250a1a26c9889746ull&&metrics==0xcdda9747980ec089ull);
  CHECK(nativeFontByte(NativeFontDecodedBytes)==0);
}
void persistentChrome(){
  SceneRenderer renderer;Memory memory;ApprovedScene scene;scene.pageKey=1;
  scene.tiles[1].header("Motors","Ready",Icon::Back,0,4);
  scene.tiles[5].footer("020/000\xB0" "C","021/000\xB0" "C","PLA");
  for(unsigned i:{2u,3u,4u,7u})scene.tiles[i].label("Old option");
  scene.tiles[2].focused=true;
  drain(renderer,memory,scene);memory.spans.clear();
  for(unsigned i:{2u,3u,4u,7u})scene.tiles[i].label("New viewport");
  scene.tiles[1].page=1;
  drain(renderer,memory,scene);compare(memory,scene);
  for(const auto& span:memory.spans){CHECK(span.y<405);if(span.y<85)CHECK(span.x>=500);}
  memory.spans.clear();scene.pageKey=2;scene.tiles[1].header("Prepare","Ready",Icon::Back,0,1);
  for(unsigned i:{2u,3u,4u,7u})scene.tiles[i].label("Different menu");
  drain(renderer,memory,scene);compare(memory,scene);for(const auto& span:memory.spans)CHECK(span.y<405);
  memory.spans.clear();scene.pageKey=3;for(auto& tile:scene.tiles)tile.printPage=true;
  drain(renderer,memory,scene);compare(memory,scene);for(const auto& span:memory.spans)CHECK(span.y<405);
  memory.spans.clear();scene.pageKey=4;for(auto& tile:scene.tiles)tile.printPage=false;
  drain(renderer,memory,scene);compare(memory,scene);for(const auto& span:memory.spans)CHECK(span.y<405);
}
struct Sink final : ActionSink {
  struct Request { std::string verb,payload; };
  std::vector<Request> sent;
  unsigned intent=0;
  bool motionIntent(char (&out)[33]) override { std::snprintf(out,sizeof(out),"0123456789abcdef01234567%08x",++intent); return true; }
  bool submit(const char* verb, const char* payload) override { sent.push_back({verb,payload}); return true; }
};
constexpr const char* idle = "0,0,0,200,0,30,0,30,40,10,15,7,0";
constexpr const char* printing = "1,20,120,200,210,60,60,30,40,10,15,7,1";
void ready(UiController& owner) {
  CHECK(owner.ingest("CAPS","1,511,120,120,120,170,250,100",100)); CHECK(owner.ingest("STATE",idle,100));
}
void navigationTests() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  const auto main = ui.scene(100);
  CHECK(std::string(main.tiles[2].lines[0]) == "Start Print");
  CHECK(std::string(main.tiles[3].lines[0]) == "Prepare");
  CHECK(std::string(main.tiles[4].lines[0]) == "Settings");
  ui.input(1,Click,100); CHECK(ui.page() == NativePage::Prepare);
  ui.input(0,Click,100); CHECK(ui.page() == NativePage::Move);
  ui.input(0,Click,100); CHECK(ui.page() == NativePage::Home);
  ui.input(0,Click,100); CHECK(sink.sent.size() == 1 && sink.sent.back().verb == "HOME");
  CHECK(owner.pending()); CHECK(owner.ingest("ACK","HOME",101)); CHECK(owner.ingest("STATE",idle,101));
  ui.input(5,Click,101); CHECK(ui.page() == NativePage::Move);
  ui.input(1,Click,101); CHECK(ui.page() == NativePage::Axis);
  ui.input(1,NoEvent,101); CHECK(sink.sent.back().payload == "X,1.00");
  CHECK(owner.ingest("ACK","JOG",102)); CHECK(owner.ingest("STATE",idle,102));
  const auto before = sink.sent.size();
  ui.input(0,1,110); ui.input(0,LongPress,1610); CHECK(ui.page() == NativePage::Axis);
  ui.input(0,NoEvent,2109); CHECK(ui.page() == NativePage::Axis);
  ui.input(0,NoEvent,2110); CHECK(ui.page() == NativePage::Step);
  ui.input(0,2,2120); ui.input(-1,NoEvent,2120);
  CHECK(std::string(ui.scene(2120).tiles[2].lines[0]).find("0.9") != std::string::npos);
  CHECK(sink.sent.size() == before); ui.input(0,Click,2121); // held-release never activates
  CHECK(ui.page() == NativePage::Step);
  ui.input(0,1,2122); ui.input(0,2|Click,2145); CHECK(ui.page() == NativePage::Axis);
  CHECK(owner.ingest("STATE",printing,2146)); ui.input(0,NoEvent,2146); CHECK(ui.page() == NativePage::Print);
  auto scene = ui.scene(2146);
  CHECK(std::string(scene.tiles[2].lines[0]) == "Pause Print");
  CHECK(std::string(scene.tiles[3].lines[0]) == "Stop Print");
  CHECK(scene.tiles[4].icon == Icon::None && scene.tiles[4].style == TileStyle::Disabled);
  ui.input(1,Click,2146); CHECK(ui.page() == NativePage::Confirm && ui.selection() == 0);
  const auto stopBefore = sink.sent.size(); ui.input(0,Click,2146); CHECK(ui.page() == NativePage::Print);
  CHECK(sink.sent.size() == stopBefore);
  ui.input(0,Click,2146); CHECK(ui.page() == NativePage::Confirm);
  ui.input(1,Click,2146); CHECK(sink.sent.back().verb == "PSTOP"); CHECK(owner.model().state == PrintState::Printing);
  CHECK(owner.ingest("ACK","PSTOP",2147)); CHECK(owner.ingest("STATE",idle,2148)); ui.input(0,NoEvent,2148);
  CHECK(ui.page() == NativePage::Main); CHECK(!owner.requestApprovedAction("PSTOP","",2148));
  CHECK(!owner.requestApprovedAction("LOCAL_OTA_UPDATE","",2148));
  // No blanket routine warnings on the new action path; old baseline is retained.
  CHECK(owner.requestApprovedAction("TEMP","E,200",2148)); CHECK(sink.sent.back().verb == "TEMP");
  CHECK(owner.ingest("ACK","TEMP",2149)); CHECK(owner.ingest("STATE",idle,2149));
  CHECK(!owner.requestApprovedAction("JOG","E,1",6000));
}
void babyAndEpochTests() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  CHECK(owner.ingest("STATE",printing,100)); CHECK(owner.ingest("JOB","first.gcode,100,20",100));
  ui.input(5,Click,100); CHECK(ui.page() == NativePage::Confirm && ui.selection() == 0);
  CHECK(std::string(ui.scene(100).tiles[1].lines[0]).find("damage") != std::string::npos);
  CHECK(sink.sent.empty()); ui.input(0,Click,100); CHECK(ui.page() == NativePage::Print);
  ui.input(0,Click,100); ui.input(1,Click,100); CHECK(ui.page() == NativePage::Baby);
  CHECK(sink.sent.empty()); ui.input(-1,NoEvent,100);
  CHECK(sink.sent.back().verb == "BABYSTEP" && sink.sent.back().payload == "Z,-0.01");
  CHECK(owner.ingest("ACK","BABYSTEP",101)); CHECK(owner.ingest("STATE",printing,101));
  const auto before = sink.sent.size(); ui.input(0,Click,101); CHECK(ui.page() == NativePage::Print);
  CHECK(sink.sent.size() == before); // finish never undoes movement
  ui.input(-4,Click,101); CHECK(ui.page() == NativePage::Confirm);
  CHECK(owner.ingest("JOB","replacement.gcode,100,20",102));
  ui.input(1,Click,102); CHECK(sink.sent.size() == before); // changed job cannot reuse acceptance
  ui.input(-1,Click,102); CHECK(ui.page() == NativePage::Print);
}
void controlsV2Tests() {
  Sink sink; UiController owner(sink); ready(owner);
  CHECK(!owner.actionAllowed("TEMP_PAIR","200,60",100));
  CHECK(!owner.actionAllowed("FLOW","125",100)); CHECK(!owner.requestRates(100));
  CHECK(!owner.ingest("RATES","100,100",100)); CHECK(sink.sent.empty());
  CHECK(owner.ingest("CAPS","1,8191,120,120,120,170,250,100",100));
  for (const char* bad : {"251,60","200,101","200,60,0","-1,0","1e2,60","nan,0"})
    CHECK(!owner.requestApprovedAction("TEMP_PAIR",bad,100));
  CHECK(owner.requestApprovedAction("TEMP_PAIR","230,70",100));
  CHECK(sink.sent.back().verb == "TEMP_PAIR" && owner.pending());
  CHECK(owner.model().hotTarget == 0 && owner.model().bedTarget == 0);
  CHECK(owner.ingest("ACK","TEMP_PAIR",101));
  CHECK(owner.ingest("STATE","0,0,0,200,230,30,70,30,40,10,15,7,0",101));
  CHECK(owner.model().hotTarget == 230 && owner.model().bedTarget == 70);
  CHECK(owner.requestApprovedAction("TEMP_PAIR","0,0",101)); CHECK(owner.ingest("ACK","TEMP_PAIR",102));
  CHECK(owner.ingest("STATE",idle,102));
  CHECK(owner.ingest("RATES","120,140",102));
  for (const char* bad : {"120,140,1","120,nan","-1,100","65536,100","1.5,100"}) {
    CHECK(!owner.ingest("RATES",bad,103)); CHECK(owner.model().flowPercent == 140);
  }
  CHECK(owner.requestApprovedAction("FLOW","125",103)); CHECK(owner.model().flowPercent == 140);
  CHECK(owner.ingest("ACK","FLOW",104)); CHECK(owner.ingest("RATES","120,125",104));
  CHECK(owner.model().flowPercent == 125);
  CHECK(owner.ingest("STATE","0,0,0,200,0,30,0,30,40,10,15,1,0",104));
  CHECK(!owner.actionAllowed("JOG","E,1",104)); // flow peer must promise unscaled E
  CHECK(owner.ingest("CAPS","1,16383,120,120,120,170,250,100",104));
  CHECK(owner.actionAllowed("JOG","E,1",104));
  CHECK(owner.actionAllowed("JOG","X,1",104)); CHECK(!owner.actionAllowed("JOG","Y,1",104));
  CHECK(!owner.actionAllowed("TRAM","0",104));
  CHECK(owner.ingest("CAPS","1,511,120,120,120,170,250,100",104));
  CHECK(!owner.actionAllowed("JOG","X,1",104)); CHECK(!owner.model().ratesValid);
  // Maintenance/stale state cannot expose guessed or writable rates.
  owner.invalidateLink(); CHECK(!owner.ingest("RATES","100,100",105));
}
void presetsRatesAndLeveling() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  ui.input(2,Click,100); ui.input(0,Click,100); ui.input(0,Click,100);
  CHECK(ui.page()==NativePage::ProfileManager);ui.input(0,Click,100);
  CHECK(ui.page()==NativePage::ProfileSelect);
  ui.input(1,Click,100);CHECK(ui.page()==NativePage::ProfileManager);ui.input(6,Click,100);
  CHECK(ui.page()==NativePage::FilamentSettings);
  CHECK(sink.sent.empty() && owner.model().hotTarget == 0); // RAM selection never heats/saves
  ui.input(4,Click,100); CHECK(ui.page() == NativePage::Settings);
  ui.input(7,Click,100); CHECK(ui.page() == NativePage::Main); // Calibration and Save precede final Back
  ui.input(1,Click,100); ui.input(1,Click,100); ui.input(1,Click,100);
  CHECK(ui.page() == NativePage::Preheat);
  ui.input(0,Click,100); CHECK(sink.sent.empty()); // old bridge: no paired fallback
  CHECK(owner.ingest("CAPS","1,8191,120,120,120,170,250,100",100));
  ui.input(0,Click,100); CHECK(sink.sent.back().verb == "TEMP_PAIR" && sink.sent.back().payload == "230,70");
  CHECK(owner.ingest("ACK","TEMP_PAIR",101)); CHECK(owner.ingest("STATE",idle,101));
  ui.input(1,Click,101); CHECK(sink.sent.back().payload == "0,0");
  CHECK(owner.ingest("ACK","TEMP_PAIR",102)); CHECK(owner.ingest("STATE",idle,102));
  ui.input(3,Click,102); CHECK(ui.page() == NativePage::Filament);
  ui.input(3,Click,102); CHECK(ui.page() == NativePage::Prepare);
  ui.input(1,Click,102); CHECK(ui.page() == NativePage::Leveling);
  ui.input(1,Click,102); CHECK(ui.page() == NativePage::Tram);
  ui.input(1,Click,102); CHECK(sink.sent.back().verb == "TRAM" && sink.sent.back().payload == "0");
  CHECK(owner.model().position[2] == 10); CHECK(owner.ingest("ACK","TRAM",103));
  const auto accepted = sink.sent.size(); ui.input(1,Click,103); CHECK(sink.sent.size() == accepted);
  CHECK(owner.ingest("STATE","0,0,0,200,0,30,0,15,15,5,15,7,1",104));
  ui.input(0,Click,104); CHECK(sink.sent.size() == accepted);
  CHECK(owner.ingest("STATE",idle,105)); ui.input(0,Click,105);
  CHECK(sink.sent.back().verb == "TRAM" && sink.sent.back().payload == "1");
  CHECK(owner.ingest("ACK","TRAM",106)); CHECK(owner.ingest("STATE",idle,106));
  CHECK(owner.ingest("STATE",printing,107)); CHECK(owner.ingest("RATES","120,140",107));
  ui.input(4,Click,107); CHECK(ui.page() == NativePage::Rate);
  CHECK(std::string(ui.scene(107).tiles[2].lines[0])=="140"&&std::string(ui.scene(107).tiles[2].lines[1])=="%");
  CHECK(owner.ingest("RATES","130,110",108)); // draft isn't overwritten by a poll
  CHECK(std::string(ui.scene(108).tiles[2].lines[0])=="140"&&std::string(ui.scene(108).tiles[2].lines[1])=="%");
  ui.input(INT_MAX,NoEvent,108); ui.input(0,Click,108);
  CHECK(sink.sent.back().verb == "FLOW" && sink.sent.back().payload == "200");
  CHECK(owner.model().flowPercent == 110);
}
void tramHomeOffer(){
  Sink sink;UiController owner(sink);ApprovedUi ui(owner);ready(owner);
  CHECK(owner.ingest("STATE","0,0,0,20,0,21,0,0,0,0,0,0,0",100));
  ui.input(1,Click,100);ui.input(2,Click,100);ui.input(1,Click,100);CHECK(ui.page()==NativePage::Tram);
  auto scene=ui.scene(100);CHECK(std::string(scene.tiles[2].lines[0])=="Home All Axes"&&scene.tiles[2].style!=TileStyle::Disabled);
  CHECK(scene.tiles[3].style==TileStyle::Disabled&&std::string(scene.tiles[5].lines[1]).find("Home All")!=std::string::npos);
  ui.input(0,Click,100);CHECK(sink.sent.back().verb=="HOME"&&sink.sent.back().payload=="A");
  CHECK(owner.ingest("ACK","HOME",101));CHECK(owner.ingest("STATE","0,0,0,20,0,21,0,0,0,0,0,7,1",102));
  CHECK(ui.scene(102).tiles[3].style==TileStyle::Disabled);const auto count=sink.sent.size();ui.tickWork(102);CHECK(sink.sent.size()==count);
  CHECK(owner.ingest("STATE","0,0,0,20,0,21,0,0,0,0,0,7,0",103));CHECK(ui.scene(103).tiles[3].style!=TileStyle::Disabled);
  ui.input(1,Click,103);CHECK(sink.sent.back().verb=="TRAM"&&sink.sent.back().payload=="0");
}
void shortHoldReleaseAndStepIsolation() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  ui.input(0,1,100); ui.input(0,LongPress,1600); ui.input(0,2,1900);
  CHECK(ui.page() == NativePage::Files); // 1.8s release still clicks, despite old driver
  CHECK(sink.sent.size() == 1 && sink.sent.back().verb == "LIST");
  Sink secondSink; UiController second(secondSink); ApprovedUi axesUi(second); ready(second);
  axesUi.input(1,Click,100); axesUi.input(0,Click,100); axesUi.input(1,Click,100);
  axesUi.input(0,1,110); axesUi.input(0,NoEvent,2110); axesUi.input(0,2,2111);
  CHECK(axesUi.page() == NativePage::Step);
  axesUi.input(-1,NoEvent,2111); // X is now 0.9
  axesUi.input(0,1,2120); axesUi.input(0,2,2130); // Step -> Axis
  CHECK(axesUi.allowsRecoveryHold());
  axesUi.input(0,1,2131); CHECK(!axesUi.allowsRecoveryHold());
  axesUi.input(0,NoEvent,4131); CHECK(!axesUi.allowsRecoveryHold());
  axesUi.input(0,2,4132); CHECK(axesUi.allowsRecoveryHold());
  // Restore the Axis context after the extra scoped gesture, then continue.
  axesUi.input(0,1,4133); axesUi.input(0,2,4134);
  CHECK(axesUi.page() == NativePage::Axis);
  CHECK(second.ingest("STATE",idle,4134));
  axesUi.input(0,1,4140); axesUi.input(0,2,4150); // Axis -> Move
  axesUi.input(1,Click,4150); CHECK(axesUi.page() == NativePage::Axis); // Y
  CHECK(std::string(axesUi.scene(4150).tiles[2].lines[1]+32).find("1.0") != std::string::npos);
  second.invalidateLink(); axesUi.input(0,1,4160); axesUi.input(0,2,4170);
  CHECK(axesUi.page() == NativePage::Move); // click-finish works with stale telemetry
}
void buttonIntentDoesNotMigrate() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  ui.input(0,1,100); // pressing Start Print while idle
  CHECK(owner.ingest("STATE",printing,110)); ui.input(0,2,120);
  CHECK(ui.page() == NativePage::Print && sink.sent.empty()); // NOT a Pause click
  ui.input(0,1,130); // pressing Pause
  CHECK(owner.ingest("STATE","2,20,120,200,210,60,60,30,40,10,15,7,0",140));
  ui.input(0,2,150); CHECK(sink.sent.empty()); // NOT a Resume click after takeover
}
void nativeFilamentRoute() {
  Sink sink; UiController owner(sink); ApprovedUi ui(owner); ready(owner);
  CHECK(owner.ingest("CAPS","1,32767,120,120,120,170,250,100",100));
  CHECK(owner.ingest("E_LIMITS","1,25,20",100));
  ui.input(1,Click,100); ui.input(1,Click,100); ui.input(3,Click,100);
  CHECK(ui.page()==NativePage::LoadMenu); ui.input(0,Click,100);
  CHECK(ui.page()==NativePage::FilamentRun && sink.sent.back().verb=="E_BEGIN");
  const auto count=sink.sent.size(); ui.scene(101); CHECK(sink.sent.size()==count);
  CHECK(owner.ingest("ACK","E_BEGIN",102));
  char reply[100]; std::snprintf(reply,sizeof(reply),"%s,0,1,0,1",owner.extruderSession().token);
  CHECK(owner.ingest("E_STATUS",reply,102));
  // A cancellation already present in input wins over next-segment dispatch.
  ui.input(0,Click,102); ui.tickWork(102);
  CHECK(sink.sent.back().verb=="E_CANCEL");
  for (const auto& request:sink.sent) CHECK(request.verb!="E_MOVE");
}
struct RecordMemory final : FilamentStore {
  std::map<std::uint32_t,std::vector<std::uint8_t>> files;
  unsigned writes=0;bool fail=false;
  bool available()const override{return true;}
  bool empty()const override{return files.empty();}
  bool read(std::uint32_t key,std::uint8_t* out,std::size_t size)override{const auto it=files.find(key);if(it==files.end()||it->second.size()!=size)return false;std::memcpy(out,it->second.data(),size);return true;}
  bool replace(std::uint32_t key,const std::uint8_t* b,std::size_t size)override{++writes;if(fail)return false;files[key]=std::vector<std::uint8_t>(b,b+size);return true;}
};
void nativeSavedAndEntry() {
  Sink sink;UiController owner(sink);RecordMemory store;ApprovedUi ui(owner,&store);ready(owner);
  ui.input(2,Click,100);ui.input(0,Click,100);ui.input(0,Click,100);CHECK(ui.page()==NativePage::ProfileManager);
  ui.input(5,Click,100);CHECK(ui.page()==NativePage::Confirm&&ui.selection()==0);
  ui.input(0,Click,100);CHECK(store.writes==0);
  ui.input(0,Click,100);ui.input(1,Click,100);CHECK(store.writes==4&&sink.sent.empty());
  CHECK(std::string(ui.scene(100).tiles[1].lines[0])=="Saved");
  ui.tickWork(2099);CHECK(std::string(ui.scene(2099).tiles[1].lines[0])=="Saved");
  ui.tickWork(2100);CHECK(std::string(ui.scene(2100).tiles[1].lines[0])!="Saved");
  store.fail=true;ui.input(0,Click,2100);ui.input(1,Click,2100);CHECK(std::string(ui.scene(2100).tiles[1].lines[0])!="Saved");store.fail=false;
  ui.input(-4,Click,2101);CHECK(ui.page()==NativePage::NameEntry);ui.input(0,Click,2102);ui.input(0,Click,2103);
  CHECK(std::string(ui.scene(2103).tiles[3].lines[0])=="a"&&ui.filaments().count()==3);
  ui.input(0,1,2200);ui.input(0,NoEvent,4200);ui.input(0,2,4201);
  CHECK(ui.scene(4201).tiles[3].layout==TileLayout::Carousel);
  const auto click=[&](int delta,unsigned now){ui.input(delta,NoEvent,now);ui.input(0,1,now+1);ui.input(0,2,now+2);};
  click(4,4210);click(0,4220);CHECK(ui.filaments().count()==3); // reject Done
  click(4,4230);click(1,4240);
  CHECK(ui.page()==NativePage::ProfileManager&&ui.filaments().count()==4&&std::string(ui.filaments().active().name)=="a");
  CHECK(sink.sent.empty()); // CRUD/keyboard/save never heats or moves
  FilamentLibrary restored;CHECK(restored.restore(store)&&restored.count()==4&&std::string(restored.active().name)=="a");
}
struct RecoveryFlash final : JournalIo {
  std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(8192,0xff);
  unsigned writes=0,erases=0;bool dropMarker=true;
  std::uint32_t flashBytes()const override{return 0x400000;}
  bool safe()override{return true;}
  bool read(std::uint32_t address,std::uint32_t* out,std::size_t count)override{
    CHECK(address>=FilamentJournal::Start&&address+count<=FilamentJournal::End);std::memcpy(out,bytes.data()+address-FilamentJournal::Start,count);return true;
  }
  bool erase(std::uint32_t sector)override{CHECK(sector==1016||sector==1017);++erases;std::fill(bytes.begin()+(sector-1016)*4096,bytes.begin()+(sector-1015)*4096,0xff);return true;}
  bool write(std::uint32_t address,const std::uint32_t* data,std::size_t count)override{
    CHECK(address>=FilamentJournal::Start&&address+count<=FilamentJournal::End);++writes;if(dropMarker&&count==4)return false;
    const auto* b=reinterpret_cast<const std::uint8_t*>(data);for(unsigned i=0;i<count;++i){auto& value=bytes[address-FilamentJournal::Start+i];CHECK((value&b[i])==b[i]);value&=b[i];}return true;
  }
};
void nativeStorageRecovery(){
  RecoveryFlash flash;FilamentJournal journal(flash);FilamentLibrary intended;CHECK(journal.open()&&intended.create("Kept")&&intended.preheat(intended.activeId(),215,65));CHECK(!intended.saveAll(journal));
  CHECK(!journal.recheck()&&journal.recovery().state==FilamentStore::State::Prepared);flash.dropMarker=false;
  Sink sink;UiController owner(sink);ApprovedUi ui(owner,&journal);ready(owner);
  ui.input(2,Click,100);ui.input(4,Click,100);ui.input(2,Click,100);CHECK(ui.page()==NativePage::ProfileStorage);
  const auto before=flash.writes;const auto ramRevision=ui.filaments().revision();ui.input(2,Click,101);CHECK(ui.page()==NativePage::Confirm&&ui.selection()==0);
  CHECK(std::string(ui.scene(101).tiles[5].lines[1])=="No erase; RAM unchanged");ui.input(0,Click,102);CHECK(flash.writes==before&&ui.filaments().revision()==ramRevision);
  ui.input(0,Click,103);ui.input(1,Click,104);CHECK(journal.available()&&flash.writes==before+1&&flash.erases==1&&ui.filaments().activeId()==1&&sink.sent.empty());
  CHECK(std::string(ui.scene(104).tiles[1].lines[0])!="Saved");
  ui.input(1,Click,105);CHECK(ui.page()==NativePage::Confirm&&ui.selection()==0);CHECK(std::string(ui.scene(105).tiles[5].lines[1])=="Unsaved RAM edits lost");
  ui.input(0,Click,106);CHECK(ui.filaments().count()==3);ui.input(0,Click,107);CHECK(journal.recheck());ui.input(1,Click,108);CHECK(ui.filaments().count()==3&&flash.writes==before+1); // stale inspection acceptance is disabled
  ui.input(-1,Click,109);ui.input(0,Click,110);ui.input(1,Click,111);CHECK(ui.filaments().count()==4&&std::string(ui.filaments().active().name)=="Kept"&&ui.filaments().active().hot==215&&flash.writes==before+1&&sink.sent.empty());
  CHECK(std::string(ui.scene(111).tiles[1].lines[0])!="Saved");
  // Read-only recheck remains reachable offline, but mutation/RAM replacement do not.
  ui.input(-2,Click,4000);CHECK(ui.page()==NativePage::ProfileStorage&&flash.writes==before+1);
  ui.input(2,Click,4001);CHECK(ui.page()==NativePage::ProfileStorage&&flash.writes==before+1);
}
void appearancePersistence(){RecordMemory store;Sink sink;UiController owner(sink);ApprovedUi ui(owner,&store);ready(owner);ui.input(2,Click,100);ui.input(2,Click,100);CHECK(ui.page()==NativePage::Appearance);ui.input(0,Click,100);CHECK(ui.scene(100).tiles[0].theme==Theme::Light);ui.input(1,Click,100);CHECK(store.writes==1&&store.files.count(Appearance::Key)==1&&store.files.count(0)==0&&sink.sent.empty());
  CHECK(std::string(ui.scene(100).tiles[1].lines[0])=="Saved");ui.tickWork(2099);CHECK(std::string(ui.scene(2099).tiles[1].lines[0])=="Saved");ui.tickWork(2100);CHECK(std::string(ui.scene(2100).tiles[1].lines[0])!="Saved");
  ApprovedUi reboot(owner,&store);CHECK(reboot.restoreAppearance()&&reboot.scene(100).tiles[0].theme==Theme::Light&&store.writes==1&&reboot.filaments().count()==3);
}
void passwordVisibility(){RotaryEntry entry;CHECK(entry.begin("abcdefgh",63,true)&&!entry.revealed()&&entry.launcherCount()==4);entry.turn(2);CHECK(entry.click()==RotaryEntry::Event::None&&entry.revealed());entry.turn(-2);entry.click();CHECK(entry.phase()==RotaryEntry::Phase::Characters);entry.hold();CHECK(entry.controlsCount()==7&&std::string(entry.control(6))=="Hide Password");entry.turn(6);entry.click();CHECK(!entry.revealed()&&entry.phase()==RotaryEntry::Phase::Controls&&std::string(entry.control(6))=="Show Password");entry.click();CHECK(entry.revealed());entry.turn(-4);entry.click();CHECK(std::string(entry.value())=="abcdefg"&&entry.phase()==RotaryEntry::Phase::Controls);entry.turn(-1);entry.click();CHECK(entry.phase()==RotaryEntry::Phase::Characters);entry.hold();CHECK(entry.controlsCount()==6);entry.turn(5);entry.click();CHECK(!entry.revealed());entry.turn(-2);entry.click();CHECK(entry.phase()==RotaryEntry::Phase::Confirm);entry.turn(1);CHECK(entry.click()==RotaryEntry::Event::Done&&!entry.revealed());CHECK(entry.begin("abcdefgh",63,true)&&!entry.revealed());entry.turn(2);entry.click();entry.turn(1);CHECK(entry.click()==RotaryEntry::Event::Cancel&&!entry.revealed());CHECK(entry.begin("Profile",7)&&entry.controlsCount()==6&&entry.launcherCount()==3);}
void confirmationOutlineOrder(){SceneRenderer renderer;Memory memory;ApprovedScene scene;SceneTile panel;panel.label("Confirm these changes?\nCancel keeps current values");panel.layout=TileLayout::Confirmation;panel.page=0;panel.pages=0;for(unsigned i:{2u,3u,4u,7u,5u})scene.tiles[i]=panel;drain(renderer,memory,scene);
  for(unsigned next:{1u,0u}){const unsigned old=1-next;for(unsigned i:{2u,3u,4u,7u,5u})scene.tiles[i].page=std::uint8_t(next);memory.exact=true;memory.rowsWritten.clear();const auto before=memory.pixelsWritten;drain(renderer,memory,scene);CHECK(memory.pixelsWritten-before<7500);bool newSeen=false;for(auto y:memory.rowsWritten){const bool inNew=y>=(next?358:249)&&y<(next?444:335);if(inNew)newSeen=true;else{CHECK(!newSeen);CHECK(y>=(old?358:249)&&y<(old?444:335));}}CHECK(newSeen);compare(memory,scene);}
}
void dynamicPasswordMask(){
  RotaryEntry entry;char shown[64];CHECK(entry.begin("existing",63,true));entry.displayed(shown);CHECK(std::string(shown)=="********");
  entry.click();entry.click();entry.displayed(shown);CHECK(std::string(shown)=="********a");
  entry.turn(1);entry.click();entry.displayed(shown);CHECK(std::string(shown)=="*********b");
  entry.hold();entry.turn(2);entry.click();entry.displayed(shown);CHECK(std::string(shown)=="*********");
  entry.hide();entry.displayed(shown);CHECK(std::string(shown)=="*********");
}
int main() {
  visibleStartupSplash();dynamicPasswordMask();
  losslessFont();rendererTests();pageTransitionTests();temperatureCellTests();bluePalette();persistentChrome(); navigationTests(); babyAndEpochTests(); controlsV2Tests(); presetsRatesAndLeveling();tramHomeOffer(); shortHoldReleaseAndStepIsolation(); buttonIntentDoesNotMigrate(); nativeFilamentRoute(); nativeSavedAndEntry();nativeStorageRecovery();appearancePersistence();passwordVisibility();confirmationOutlineOrder();
  std::cout << "PASS native scene exact RGB565 diff/inset/no-framebuffer/repair/latest-band/icons; approved root, routine actions, 2s hold, Stop acceptance and ACK-not-completion. Hardware NOT tested.\n";
}
