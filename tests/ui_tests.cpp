#include "app/ui.hpp"
#include <climits>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL " << __LINE__ << ": " #expr << '\n'; std::exit(1); } } while (false)
using namespace mpsm_ui;
struct Submission { std::string verb, payload; };
struct Sink final : ActionSink {
  std::vector<Submission> sent;
  bool busy = false;
  bool submit(const char* verb, const char* payload) override {
    if (busy) return false;
    sent.push_back({verb,payload}); return true;
  }
};
struct MockPainter final : Painter {
  struct Write { unsigned row; std::string text; RowStyle style; };
  unsigned clears = 0, writes = 0;
  int fail = -1;
  bool failClear = false;
  std::vector<Write> log;
  std::string lines[15];
  RowStyle styles[15]{};
  bool clear() override {
    ++clears; if (failClear) return false;
    for (auto& line : lines) line.clear();
    for (auto& style : styles) style = RowStyle::Normal;
    return true;
  }
  bool row(std::uint8_t n, const char* text, RowStyle style) override {
    CHECK(n < 15); CHECK(std::strlen(text) <= 70);
    ++writes;
    log.push_back({n,text,style});
    if (n == fail) return false;
    lines[n] = text; styles[n] = style; return true;
  }
};
// Host-only drain helper. Production must call paint ONCE per loop so UART,
// rotary input and updater tasks run between row writes.
unsigned paintAll(UiController& ui, MockPainter& painter, std::uint32_t now) {
  for (unsigned calls = 1; calls <= 64; ++calls) {
    const auto before = painter.writes, clears = painter.clears;
    const bool complete = ui.paint(painter,now);
    CHECK(painter.writes-before <= PaintRowsPerCall);
    if (painter.clears != clears) CHECK(painter.writes == before);
    if (complete) return calls;
  }
  CHECK(false); return 0;
}
const char* caps = "1,255,120,120,120,170,250,100";
const char* idle = "0,42,65,200,0,30,0,30,40,10,0,7,0";
const char* printing = "1,42,65,200,210,60,60,30,40,10,0,7,1";
const char* paused = "2,42,65,200,210,60,60,30,40,10,0,7,0";
void ready(UiController& ui, std::uint32_t now = 100) {
  CHECK(ui.ingest("CAPS",caps,now)); CHECK(ui.ingest("STATE",idle,now));
}
void feedback(UiController& ui, const char* verb, std::uint32_t now = 100, const char* state = idle) {
  CHECK(ui.pending()); CHECK(ui.ingest("ACK",verb,now)); CHECK(ui.ingest("STATE",state,now));
}
void go(UiController& ui, Screen screen, unsigned selection, std::uint32_t now = 100) {
  ui.open(screen,now); ui.onEncoder(int(selection),Click,now);
}
void confirmed(UiController& ui, const char* verb, const char* payload, std::uint32_t now = 100) {
  CHECK(ui.requestAction(verb,payload,now)); CHECK(ui.screen() == Screen::Confirm);
  CHECK(ui.selection() == 0); CHECK(ui.confirm(true,now));
}

void telemetryAndPolling() {
  Sink sink; UiController ui(sink);
  CHECK(std::string(FirmwareRevision) == "host-test-revision"); CHECK(DefaultBaud == 115200);
  CHECK(sink.sent.empty()); CHECK(!ui.actionAllowed("HOME","A",0));
  ui.tick(0); CHECK(sink.sent.size() == 1 && sink.sent[0].verb == "HELLO" && sink.sent[0].payload == "1");
  CHECK(ui.ingest("CAPS",caps,0));
  ui.tick(1000); CHECK(sink.sent.back().verb == "STATE");
  ui.tick(1500); CHECK(sink.sent.back().verb == "INFO");
  CHECK(ui.ingest("INFO","Marlin%202.1.2.8%2Cpaired%7Cbridge%25",1500));
  CHECK(std::string(ui.model().motionRevision) == "Marlin 2.1.2.8,paired|bridge%");
  ready(ui,1500); CHECK(ui.linkFresh(1500)); CHECK(ui.linkFresh(4499)); CHECK(!ui.linkFresh(4500));
  const auto old = ui.model();
  for (const char* bad : {"0,42,65,nan,0,30,0,30,40,10,0,7,0", "0,101,65,200,0,30,0,30,40,10,0,7,0",
       "4,42,65,200,0,30,0,30,40,10,0,7,0", "0,42,4294967296,200,0,30,0,30,40,10,0,7,0",
       "0,42,65,200,0,30,0,30,40,10,0,8,0", "0,42,65,200,0,30,0,30,40,10,0,7,2",
       "0,42,65,200,0,30,0,30,40,10,0,7", "0,42,65,200,0,30,0,30,40,10,0,7,0,1"}) {
    CHECK(!ui.ingest("STATE",bad,2000)); CHECK(ui.model().lastStateAt == old.lastStateAt);
    CHECK(ui.model().hot == old.hot);
  }
  for (const char* bad : {"2,255,120,120,120,170,250,100", "1,65536,120,120,120,170,250,100",
       "1,255,0,120,120,170,250,100", "1,255,120,120,120,inf,250,100", "1,255,120,120,120,170,501,100"})
    CHECK(!ui.ingest("CAPS",bad,2000));
  for (const char* bad : {"bad%", "bad%GG", "bad%00", "bad%0A", "raw,name", "raw|name"}) CHECK(!ui.ingest("INFO",bad,2000));
  CHECK(!ui.ingest("STATE",nullptr,0)); CHECK(!ui.ingest("UNKNOWN","",0));
  CHECK(!ui.ingest("INFO",std::string(141,'x').c_str(),0));
  for (unsigned now = 1600; now < 12000; now += 100) ui.tick(now);
  for (const auto& s : sink.sent) CHECK(s.verb == "HELLO" || s.verb == "STATE" || s.verb == "INFO");
  ready(ui,0xfffffff0u); CHECK(ui.linkFresh(10)); CHECK(!ui.linkFresh(4000));
}

void safetyAndConfirmations() {
  Sink sink; UiController ui(sink); ready(ui);
  CHECK(!ui.requestAction("GCODE","G28",100)); CHECK(!ui.requestAction("UPDATE_BEGIN","",100));
  CHECK(ui.requestAction("HOME","A",100)); CHECK(sink.sent.empty());
  ui.onEncoder(0,Click,100); CHECK(sink.sent.empty()); CHECK(ui.screen() != Screen::Confirm);
  CHECK(ui.requestAction("HOME","A",100)); ui.onEncoder(1,LongPress|Click,100); CHECK(sink.sent.empty());
  CHECK(ui.requestAction("HOME","A",100)); CHECK(!ui.confirm(true,4000)); CHECK(sink.sent.empty());
  ready(ui); confirmed(ui,"HOME","A"); CHECK(sink.sent.back().verb == "HOME"); CHECK(ui.pending());
  CHECK(!ui.actionAllowed("TEMP","E,200",100));
  CHECK(!ui.ingest("ACK","JOG",100)); CHECK(ui.pending());
  CHECK(ui.ingest("STATE",idle,101)); CHECK(ui.pending());
  CHECK(ui.ingest("ACK","HOME",101));
  CHECK(!ui.actionAllowed("JOG","X,1",101));
  CHECK(!ui.actionAllowed("TEMP","E,200",101));
  CHECK(!ui.actionAllowed("FEED","100",101));
  CHECK(ui.ingest("STATE","0,42,65,200,0,30,0,30,40,10,0,7,1",102)); CHECK(!ui.actionAllowed("JOG","X,1",102));
  CHECK(!ui.actionAllowed("BABYSTEP","Z,0.01",102)); // idle homing/motion isn't printing
  CHECK(ui.ingest("STATE",idle,103)); CHECK(ui.actionAllowed("JOG","X,1",103));
  const float x = ui.model().position[0]; CHECK(ui.requestAction("JOG","X,1",103));
  CHECK(ui.model().position[0] == x); CHECK(ui.ingest("ACK","JOG",104)); CHECK(ui.model().position[0] == x);
  CHECK(ui.ingest("STATE",idle,104));
  CHECK(!ui.actionAllowed("JOG","X,-31",104)); CHECK(!ui.actionAllowed("JOG","X,100",104));
  CHECK(!ui.actionAllowed("JOG","X,0",104)); CHECK(!ui.actionAllowed("BABYSTEP","E,0.01",104));
  CHECK(!ui.actionAllowed("JOG","Z,5.01",104)); CHECK(ui.actionAllowed("JOG","Z,5",104));
  CHECK(!ui.actionAllowed("BABYSTEP","Z,0.11",104)); CHECK(!ui.actionAllowed("TEMP","E,251",104));
  CHECK(!ui.actionAllowed("TEMP","B,101",104)); CHECK(!ui.actionAllowed("TEMP","E,nan",104));
  CHECK(!ui.actionAllowed("TEMP","E,0x20",104)); CHECK(!ui.actionAllowed("TEMP","E,1e-999",104));
  CHECK(!ui.actionAllowed("TEMP","E,1e-50",104)); CHECK(!ui.actionAllowed("TEMP","E,1e999",104));
  CHECK(!ui.actionAllowed("TEMP","E,1e+",104)); CHECK(!ui.actionAllowed("TEMP","E,+",104));
  CHECK(!ui.actionAllowed("FEED","301",104)); CHECK(!ui.actionAllowed("FEED","9",104));
  CHECK(ui.ingest("STATE","0,0,0,169,0,30,0,30,40,10,0,1,0",104));
  CHECK(!ui.actionAllowed("JOG","E,5",104)); CHECK(!ui.actionAllowed("JOG","Y,1",104));
  CHECK(!ui.actionAllowed("JOG","X,1",104)); CHECK(!ui.actionAllowed("TRAM","0",104));
  CHECK(!ui.actionAllowed("BABYSTEP","X,0.01",104)); CHECK(!ui.actionAllowed("BABYSTEP","Z,0.01",104));
  CHECK(ui.ingest("CAPS","1,1,120,120,120,170,250,100",104));
  CHECK(!ui.actionAllowed("HOME","A",104)); CHECK(!ui.actionAllowed("BABYSTEP","X,0.01",104));
  CHECK(!ui.actionAllowed("TEMP","E,200",104));
  ready(ui); sink.busy = true; CHECK(!ui.requestAction("JOG","X,1",100)); CHECK(!ui.pending()); sink.busy = false;
  CHECK(ui.requestAction("JOG","X,1",100)); const auto n = sink.sent.size(); ui.tick(5100);
  CHECK(!ui.pending()); CHECK(std::string(ui.message()).find("NO automatic replay") != std::string::npos);
  CHECK(!ui.actionAllowed("JOG","X,1",5100));
  for (unsigned i = unsigned(n); i < sink.sent.size(); ++i) CHECK(sink.sent[i].verb != "JOG");
  CHECK(ui.ingest("STATE",idle,5101)); CHECK(!ui.actionAllowed("JOG","X,1",5101));
  CHECK(ui.ingest("CAPS",caps,5101)); CHECK(ui.actionAllowed("JOG","X,1",5101));
  CHECK(ui.requestAction("JOG","X,1",5101)); CHECK(ui.ingest("ERROR","BUSY,Request%20rejected",5102));
  CHECK(!ui.pending()); CHECK(std::string(ui.message()) == "BUSY: Request rejected");
  CHECK(!ui.actionAllowed("JOG","X,1",5102)); CHECK(ui.ingest("STATE",idle,5102));
  CHECK(!ui.ingest("ERROR","bad-code,No",5102));
}

void hierarchyAndContextBack() {
  Sink sink; UiController ui(sink); ready(ui); MockPainter painter;
  ui.onEncoder(0,Click,100); CHECK(ui.screen() == Screen::Main);
  paintAll(ui,painter,100);
  CHECK(painter.lines[4].find("Prepare") != std::string::npos);
  CHECK(painter.lines[5].find("Print") != std::string::npos);
  CHECK(painter.lines[6].find("Settings") != std::string::npos);
  CHECK(painter.lines[7].find("Status") != std::string::npos);
  CHECK(painter.lines[8].empty()); CHECK(sink.sent.empty());
  struct Route { Screen group, leaf; unsigned item, back; };
  const Route routes[] = {
    {Screen::Prepare,Screen::Home,0,4}, {Screen::Prepare,Screen::Jog,1,4},
    {Screen::Prepare,Screen::Temperature,2,4}, {Screen::Prepare,Screen::Extrude,3,5},
    {Screen::Prepare,Screen::Tram,4,5}, {Screen::PrintMenu,Screen::Files,0,5},
    {Screen::PrintMenu,Screen::Print,1,4}, {Screen::PrintMenu,Screen::Babystep,2,4},
    {Screen::Settings,Screen::Fans,0,4}, {Screen::Settings,Screen::Info,1,1},
    {Screen::Settings,Screen::Maintenance,2,2}
  };
  for (const auto& route : routes) {
    go(ui,route.group,route.item); CHECK(ui.screen() == route.leaf);
    ui.onEncoder(0,LongPress,100);
    CHECK(ui.screen() == route.group && ui.selection() == route.item);
    paintAll(ui,painter,100);
    unsigned count = 0;
    for (unsigned i = 4; i < 12; ++i) if (!painter.lines[i].empty()) ++count;
    CHECK(count <= 8); CHECK(count == (route.group == Screen::Prepare ? 6u : 4u));
    ui.onEncoder(0,Click,100); CHECK(ui.screen() == route.leaf);
    ui.onEncoder(int(route.back),Click,100);
    CHECK(ui.screen() == route.group && ui.selection() == route.item);
  }
  for (unsigned i = 0; i < 3; ++i) {
    go(ui,Screen::Main,i);
    CHECK(ui.screen() == (i == 0 ? Screen::Prepare : i == 1 ? Screen::PrintMenu : Screen::Settings));
    ui.onEncoder(0,LongPress,100); CHECK(ui.screen() == Screen::Main && ui.selection() == i);
  }
  go(ui,Screen::Prepare,5); CHECK(ui.screen() == Screen::Main && ui.selection() == 0);
  go(ui,Screen::PrintMenu,3); CHECK(ui.screen() == Screen::Main && ui.selection() == 1);
  go(ui,Screen::Settings,3); CHECK(ui.screen() == Screen::Main && ui.selection() == 2);
  go(ui,Screen::Main,3); CHECK(ui.screen() == Screen::Status);
  ui.onEncoder(0,Click,100); ui.onEncoder(0,LongPress,100); CHECK(ui.screen() == Screen::Status);

  go(ui,Screen::Home,2); CHECK(ui.screen() == Screen::Confirm && ui.selection() == 0);
  ui.onEncoder(1,LongPress|Click,100); // hold takes precedence; no accidental YES
  CHECK(ui.screen() == Screen::Home && ui.selection() == 2);
  ui.onEncoder(0,LongPress,100); CHECK(ui.screen() == Screen::Prepare && ui.selection() == 0);
  go(ui,Screen::Temperature,1); // editing holds cancel first, then back to group
  ui.onEncoder(12,NoEvent,100); ui.onEncoder(0,LongPress,100);
  CHECK(ui.screen() == Screen::Temperature && ui.selection() == 1);
  ui.onEncoder(0,LongPress,100); CHECK(ui.screen() == Screen::Prepare && ui.selection() == 2);
  go(ui,Screen::Temperature,1); ui.onEncoder(12,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(false,100));
  CHECK(ui.screen() == Screen::Temperature && ui.selection() == 1);
  ui.onEncoder(0,LongPress,100); CHECK(ui.screen() == Screen::Prepare && ui.selection() == 2);
  for (const auto& request : sink.sent) CHECK(request.verb == "LIST"); // navigation queries only
}

void incrementalPainting() {
  Sink sink; UiController ui(sink); ready(ui); MockPainter painter;
  CHECK(PaintRowsPerCall == 1);
  ui.open(Screen::Main,100); painter.failClear = true;
  CHECK(!ui.paint(painter,100)); CHECK(painter.clears == 1 && painter.writes == 0);
  painter.failClear = false;
  CHECK(!ui.paint(painter,100)); CHECK(painter.clears == 2 && painter.writes == 0);
  CHECK(!ui.paint(painter,100)); CHECK(painter.log.back().row == 4);
  CHECK(painter.log.back().text.find("> Prepare") == 0); // focus first, before telemetry
  ui.onEncoder(1,NoEvent,100);
  CHECK(!ui.paint(painter,100)); CHECK(painter.log.back().row == 5);
  CHECK(painter.log.back().text.find("> Print") == 0);
  ui.onEncoder(1,NoEvent,100);
  unsigned attempts = 0;
  while (painter.lines[6].find("> Settings") != 0 && attempts < 3) {
    const auto writes = painter.writes;
    CHECK(!ui.paint(painter,100)); CHECK(painter.writes == writes+1); ++attempts;
  }
  CHECK(painter.lines[6].find("> Settings") == 0); CHECK(attempts <= 2);
  // Replace an unfinished scene entirely. Subsequent writes must describe the
  // new scene, not a stored dirty-row queue from Main or Prepare.
  ui.open(Screen::Prepare,100); CHECK(!ui.paint(painter,100));
  ui.open(Screen::Settings,100); const auto start = painter.log.size();
  paintAll(ui,painter,100);
  for (std::size_t i = start; i < painter.log.size(); ++i) {
    CHECK(painter.log[i].text.find("Home axes") == std::string::npos);
    CHECK(painter.log[i].text.find("Jog axes") == std::string::npos);
    CHECK(painter.log[i].text.find("Temperatures") == std::string::npos);
  }
  unsigned highlighted = 0;
  for (unsigned i = 4; i < 12; ++i) if (!painter.lines[i].empty() && painter.lines[i][0] == '>') ++highlighted;
  CHECK(highlighted == 1 && painter.lines[4].find("> Fans") == 0);
  const auto writes = painter.writes, clears = painter.clears;
  CHECK(ui.paint(painter,100)); CHECK(painter.writes == writes && painter.clears == clears);
  CHECK(clears == 2); // navigation never requires a full-panel clear

  ui.open(Screen::Main,100); paintAll(ui,painter,100);
  const auto stressStart = painter.log.size();
  bool header = false, thermal = false, notice = false;
  for (unsigned i = 0; i < 180; ++i) {
    const unsigned selected = i%4;
    ui.onEncoder(int(selected)-int(ui.selection()),NoEvent,100+i);
    const std::string state = "1,42,"+std::to_string(65+i)+",200,210,60,60,30,40,10,0,7,1";
    CHECK(ui.ingest("STATE",state.c_str(),100+i));
    ui.setStatusText(("notice-"+std::to_string(i)).c_str());
    const auto before = painter.writes;
    CHECK(!ui.paint(painter,100+i)); CHECK(painter.writes == before+1);
    const auto row = painter.log.back().row;
    header = header || row == 0; thermal = thermal || row == 1; notice = notice || row == 13;
    if (i == 44) CHECK(header && thermal && notice); // bounded background fairness
  }
  CHECK(painter.log.size() == stressStart+180);
  paintAll(ui,painter,279);
  CHECK(painter.lines[0].find("PRINTING") != std::string::npos);
  CHECK(painter.lines[13] == "notice-179");
  CHECK(sink.sent.empty()); // painting/selection never submits an action or query
}

void axisThermalAndExtrusionMenus() {
  Sink sink; UiController ui(sink); ready(ui);
  for (unsigned i = 0; i < 4; ++i) {
    go(ui,Screen::Home,i); CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(true,100));
    CHECK(sink.sent.back().payload == (i == 0 ? "A" : i == 1 ? "X" : i == 2 ? "Y" : "Z")); feedback(ui,"HOME");
  }
  for (unsigned i = 0; i < 3; ++i) {
    ui.open(Screen::Jog,100); if (i) ui.onEncoder(0,Click,100);
    ui.onEncoder(2,Click,100); CHECK(sink.sent.back().payload == std::string(i == 0 ? "X" : i == 1 ? "Y" : "Z")+",-1.00"); feedback(ui,"JOG");
    ui.onEncoder(1,Click,100); CHECK(sink.sent.back().payload.back() == '0'); feedback(ui,"JOG");
  }
  ui.open(Screen::Temperature,100); ui.onEncoder(0,Click,100); ui.onEncoder(INT_MAX,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == "E,250"); feedback(ui,"TEMP");
  ui.open(Screen::Temperature,100); ui.onEncoder(1,Click,100); ui.onEncoder(INT_MAX,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == "B,100"); feedback(ui,"TEMP");
  for (unsigned i = 2; i < 4; ++i) { go(ui,Screen::Temperature,i); CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == (i == 2 ? "E,0" : "B,0")); feedback(ui,"TEMP"); }
  ui.open(Screen::Extrude,100); ui.onEncoder(1,Click,100); CHECK(ui.confirm(true,100));
  CHECK(sink.sent.back().payload == "E,5.00"); feedback(ui,"JOG");
  ui.open(Screen::Extrude,100); ui.onEncoder(0,Click,100); ui.onEncoder(0,Click,100); ui.onEncoder(2,Click,100);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == "E,-20.00"); feedback(ui,"JOG");
  CHECK(!ui.requestAction("JOG","E,20.01",100));
  for (unsigned i = 3; i < 5; ++i) { go(ui,Screen::Extrude,i); CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == (i == 3 ? "E,-1.00" : "E,1.00")); feedback(ui,"JOG"); }
  ui.open(Screen::Print,100); ui.onEncoder(3,Click,100); ui.onEncoder(INT_MIN,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(sink.sent.back().verb == "FEED" && sink.sent.back().payload == "10"); feedback(ui,"FEED");
}

void babystepsAndTram() {
  Sink sink; UiController ui(sink); ready(ui);
  for (const char* state : {idle,printing,paused}) {
    CHECK(ui.ingest("STATE",state,100));
    for (const char* a : {"X","Y","Z"}) for (const char* d : {"-0.01","0.01","-0.05","0.05","-0.1","0.1"}) {
      const std::string payload = std::string(a)+","+d;
      CHECK(ui.requestAction("BABYSTEP",payload.c_str(),100)); CHECK(sink.sent.back().payload == payload); feedback(ui,"BABYSTEP",100,state);
    }
  }
  CHECK(!ui.actionAllowed("HOME","A",100)); CHECK(!ui.actionAllowed("JOG","X,1",100));
  CHECK(!ui.actionAllowed("JOG","E,1",100)); CHECK(!ui.actionAllowed("TRAM","0",100));
  CHECK(ui.ingest("STATE",paused,100)); CHECK(ui.actionAllowed("BABYSTEP","Z,0.01",100));
  CHECK(ui.ingest("STATE","2,42,65,200,210,60,60,30,40,10,0,7,1",100));
  CHECK(!ui.actionAllowed("BABYSTEP","Z,0.01",100));
  ready(ui);
  for (unsigned corner = 0; corner < 4; ++corner) {
    go(ui,Screen::Tram,4); CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(true,100));
    CHECK(sink.sent.back().verb == "TRAM" && sink.sent.back().payload == std::to_string(corner));
    CHECK(ui.model().position[2] == 10); CHECK(ui.ingest("ACK","TRAM",100));
    CHECK(!ui.actionAllowed("TRAM","0",100));
    CHECK(ui.ingest("STATE","0,42,65,200,0,30,0,15,15,5,0,7,1",100)); CHECK(!ui.actionAllowed("TRAM","0",100));
    CHECK(ui.ingest("STATE",idle,100));
  }
  CHECK(!ui.actionAllowed("TRAM","4",100));
  ui.open(Screen::Babystep,100); ui.onEncoder(3,Click,100); CHECK(sink.sent.back().payload == "Z,0.01"); feedback(ui,"BABYSTEP");
  ui.open(Screen::Babystep,100); ui.onEncoder(1,Click,100); ui.onEncoder(2,Click,100); CHECK(sink.sent.back().payload == "Z,0.05"); feedback(ui,"BABYSTEP");
}

void filesAndPrint() {
  Sink sink; UiController ui(sink); ready(ui); ui.open(Screen::Files,100);
  CHECK(sink.sent.back().verb == "LIST" && sink.sent.back().payload == "0");
  CHECK(!ui.ingest("FILE","7,0,legacy.gcode",100)); CHECK(!ui.ingest("LIST_END","0,2",100));
  CHECK(ui.ingest("FILE","7,0,42,cube%2Cnew%25.gcode",100)); CHECK(ui.ingest("FILE","8,1,42,folder",100));
  CHECK(!ui.ingest("FILE","7,0,42,duplicate",100)); CHECK(!ui.ingest("FILE","9,0,42,bad%0A",100));
  CHECK(!ui.ingest("LIST_END","1,2,42",100)); CHECK(!ui.actionAllowed("PSTART","7,42",100));
  CHECK(ui.ingest("LIST_END","0,9,42",100)); CHECK(ui.model().fileCount == 2);
  CHECK(ui.model().fileGenerationValid && ui.model().fileGeneration == 42);
  CHECK(ui.model().files[0].generation == 42);
  CHECK(std::string(ui.model().files[0].name) == "cube,new%.gcode");
  CHECK(ui.actionAllowed("PSTART","8,42",100)); CHECK(!ui.actionAllowed("PSTART","999,42",100));
  CHECK(!ui.actionAllowed("PSTART","7",100)); CHECK(!ui.actionAllowed("PSTART","7,43",100));
  CHECK(ui.actionAllowed("PSTART","7,42",100));
  CHECK(ui.ingest("STATE","0,42,65,20,0,21,0,0,0,0,0,0,0",100));
  CHECK(ui.actionAllowed("PSTART","7,42",100)); CHECK(ui.actionAllowed("PSTART","8,42",100)); // File owns its startup heating/homing sequence.
  CHECK(!ui.actionAllowed("JOG","E,1",100)&&!ui.actionAllowed("JOG","Z,1",100)); // Actual cold/unhomed motion stays protected.
  CHECK(ui.ingest("STATE",idle,100));
  ui.onEncoder(3,Click,100); CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(true,100));
  CHECK(sink.sent.back().verb == "PSTART" && sink.sent.back().payload == "7,42");
  CHECK(!ui.model().filesComplete); // every PSTART consumes the local selection cache
  CHECK(ui.model().state == PrintState::Idle); feedback(ui,"PSTART",100,printing);
  CHECK(!ui.actionAllowed("PSTART","7,42",100));
  CHECK(!ui.actionAllowed("CD","UP",100));
  go(ui,Screen::Print,0); CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().verb == "PAUSE");
  CHECK(ui.model().state == PrintState::Printing); feedback(ui,"PAUSE",100,paused);
  go(ui,Screen::Print,1); CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().verb == "RESUME"); feedback(ui,"RESUME",100,printing);
  go(ui,Screen::Print,2); CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().verb == "PSTOP"); feedback(ui,"PSTOP");
  CHECK(!ui.actionAllowed("PSTART","7,42",100)); // idle again still requires a new LIST
  ui.open(Screen::Files,100);
  for (unsigned i = 0; i < 20; ++i) CHECK(ui.ingest("FILE",(std::to_string(i)+",0,43,"+std::string(80,'a')).c_str(),100));
  CHECK(ui.model().fileCount == FileCapacity); CHECK(ui.model().filesTruncated);
  CHECK(std::strlen(ui.model().files[0].name) == 64); CHECK(ui.ingest("LIST_END","0,20,43",100));
  ui.onEncoder(2,Click,100); CHECK(sink.sent.back().verb == "LIST" && sink.sent.back().payload == "1");
  CHECK(ui.model().fileCount == 0); CHECK(ui.ingest("LIST_END","1,20,43",100));
  CHECK(!ui.ingest("FILE","0,0,43,late",100));
  ui.open(Screen::Files,100); CHECK(ui.ingest("FILE","0,1,44,child",100)); CHECK(ui.ingest("LIST_END","0,1,44",100));
  const auto count = sink.sent.size(); ui.onEncoder(2,Click,100); CHECK(sink.sent.size() == count); // no phantom next page
  ui.onEncoder(1,Click,100); CHECK(ui.screen() == Screen::Confirm);
  MockPainter painter; paintAll(ui,painter,100); CHECK(painter.lines[3].find("OPEN DIRECTORY") != std::string::npos);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().verb == "PSTART" && sink.sent.back().payload == "0,44");
  CHECK(!ui.model().filesComplete); CHECK(ui.ingest("ACK","PSTART",100));
  ui.tick(100); CHECK(sink.sent.back().verb == "LIST" && sink.sent.back().payload == "0");
  CHECK(ui.ingest("FILE","1,0,45,inside.gcode",100)); CHECK(ui.ingest("LIST_END","0,2,45",100));
  CHECK(ui.model().fileCount == 1 && std::string(ui.model().files[0].name) == "inside.gcode");
  ui.onEncoder(1,Click,100); CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(true,100));
  CHECK(sink.sent.back().verb == "CD" && sink.sent.back().payload == "UP");
  CHECK(!ui.model().filesComplete); CHECK(!ui.actionAllowed("PSTART","1,45",100));
  CHECK(ui.ingest("ACK","CD",100)); ui.tick(100); CHECK(sink.sent.back().verb == "LIST");
  CHECK(ui.ingest("LIST_END","0,0,46",100)); // empty directory still commits a generation
  CHECK(ui.model().filesComplete && ui.model().fileGeneration == 46);
  ui.onEncoder(0,Click,100); CHECK(ui.screen() == Screen::Confirm); CHECK(ui.confirm(true,100));
  CHECK(sink.sent.back().verb == "CD" && sink.sent.back().payload == "ROOT");
  feedback(ui,"CD"); ui.tick(100); CHECK(sink.sent.back().verb == "LIST");
  CHECK(ui.ingest("LIST_END","0,0,47",100));
  CHECK(!ui.actionAllowed("CD","DOWN",100)); CHECK(!ui.actionAllowed("CD","ROOT,47",100));
  ui.open(Screen::Files,100); CHECK(ui.ingest("STATE",idle,3000)); ui.tick(5101);
  CHECK(!ui.model().filesComplete); CHECK(std::string(ui.message()).find("listing timed out") != std::string::npos);
}

void fileGenerationSafety() {
  Sink sink; UiController ui(sink); ready(ui); ui.open(Screen::Files,100);
  CHECK(ui.ingest("FILE","0,0,10,first.gcode",100));
  CHECK(!ui.ingest("FILE","1,0,11,different-generation.gcode",100));
  CHECK(!ui.model().fileGenerationValid && !ui.model().filesComplete && ui.model().fileCount == 0);
  CHECK(!ui.ingest("LIST_END","0,2,10",100)); CHECK(!ui.actionAllowed("PSTART","0,10",100));
  ui.open(Screen::Files,100); CHECK(ui.ingest("FILE","0,0,11,first.gcode",100));
  CHECK(!ui.ingest("LIST_END","0,1,12",100)); CHECK(!ui.model().filesComplete);
  ui.open(Screen::Files,100); CHECK(ui.ingest("FILE","0,0,12,chosen.gcode",100)); CHECK(ui.ingest("LIST_END","0,1,12",100));
  CHECK(ui.requestAction("PSTART","0,12",100)); const auto count = sink.sent.size();
  // A fresh correlated listing can arrive during a confirmation. Old generation
  // must not be substituted, even if the new file occupies the same index.
  ui.open(Screen::Files,100); CHECK(ui.ingest("FILE","0,0,13,replacement.gcode",100)); CHECK(ui.ingest("LIST_END","0,1,13",100));
  CHECK(!ui.requestAction("PSTART","0,12",100)); CHECK(sink.sent.size() == count+1);
  CHECK(ui.requestAction("PSTART","0,13",100));
  ui.invalidateLink(); CHECK(!ui.confirm(true,100)); CHECK(!ui.model().fileGenerationValid);
  ready(ui); ui.open(Screen::Files,100);
  CHECK(!ui.ingest("FILE","0,1,0,invalid",100)); CHECK(!ui.ingest("FILE","0,1,65536,invalid",100));
  CHECK(!ui.ingest("LIST_END","0,0,0",100)); CHECK(!ui.ingest("LIST_END","0,0,65536",100));
  CHECK(ui.ingest("FILE","0,1,65535,dir",100));
  CHECK(ui.ingest("LIST_END","0,1,65535",100)); confirmed(ui,"PSTART","0,65535");
  CHECK(sink.sent.back().payload == "0,65535");
  CHECK(ui.ingest("STATE",idle,3000)); const auto sent = sink.sent.size(); ui.tick(5100);
  CHECK(!ui.model().filesComplete); CHECK(!ui.pending());
  for (unsigned i = unsigned(sent); i < sink.sent.size(); ++i) CHECK(sink.sent[i].verb != "PSTART");
}

void maintenanceAndPainting() {
  Sink sink; UiController ui(sink); ready(ui); MockPainter painter;
  ui.setUpdating(false); CHECK(ui.linkFresh(100)); // setter is safe in a parent poll loop
  CHECK(paintAll(ui,painter,100) == 16); CHECK(painter.clears == 1 && painter.writes == 15);
  CHECK(ui.paint(painter,100)); CHECK(painter.writes == 15);
  CHECK(ui.ingest("STATE","0,43,66,201,0,31,0,31,41,11,1,7,0",101));
  CHECK(paintAll(ui,painter,101) == 2); CHECK(painter.writes == 17);
  paintAll(ui,painter,3101); CHECK(painter.styles[0] == RowStyle::Warning);
  ready(ui); ui.open(Screen::Home,100); paintAll(ui,painter,100);
  ready(ui,100); ui.open(Screen::Main,100); painter.fail = 4;
  // All other rows can finish without claiming completion of the failed row.
  for (unsigned i = 0; i < 30; ++i) CHECK(!ui.paint(painter,100));
  const auto writes = painter.writes; painter.fail = -1; CHECK(ui.paint(painter,100)); CHECK(painter.writes == writes+1);
  ui.invalidatePaint(); CHECK(!ui.paint(painter,100)); CHECK(painter.clears == 2);
  paintAll(ui,painter,100);
  ui.open(Screen::Info,100); CHECK(ui.ingest("INFO",std::string(140,'R').c_str(),100)); paintAll(ui,painter,100);
  CHECK(painter.lines[6].find("host-test-revision") != std::string::npos); CHECK(painter.lines[9] == std::string(8,'R'));
  CHECK(ui.maintenanceAllowed(100)); confirmed(ui,"LOCAL_UART_UPDATE","");
  CHECK(ui.updating()); CHECK(sink.sent.back().verb == "LOCAL_UART_UPDATE");
  CHECK(ui.maintenanceStateSafe(100)); CHECK(!ui.maintenanceAllowed(100));
  ui.setUpdating(true); CHECK(ui.updating() && ui.linkFresh(100));
  ui.setStatusText(std::string(150,'U').c_str()); CHECK(std::strlen(ui.message()) == 70);
  const auto count = sink.sent.size(); ui.tick(10000); ui.onEncoder(5,Click,10000); CHECK(sink.sent.size() == count);
  CHECK(!ui.maintenanceStateSafe(10000));
  CHECK(ui.ingest("CAPS","1,511,120,120,120,170,250,100",10000)); CHECK(ui.ingest("STATE",idle,10000));
  CHECK(ui.ingest("INFO","Readonly%20maintenance%20revision",10000));
  CHECK(ui.linkFresh(10000) && ui.maintenanceStateSafe(10000));
  CHECK(!ui.maintenanceAllowed(10000)); CHECK(!ui.requestAction("HOME","A",10000));
  for (const char* v : {"ACK","ERROR","FILE","LIST_END","JOB","FANS"}) CHECK(!ui.ingest(v,"",10000));
  CHECK(!ui.ingest("JOB","cube.gcode,100,10",10000));
  CHECK(!ui.ingest("FANS","37,48",10000)); CHECK(!ui.ingest("ERROR","BUSY,Rejected",10000));
  CHECK(ui.ingest("STATE",printing,10001)); CHECK(!ui.maintenanceStateSafe(10001));
  CHECK(ui.ingest("STATE","0,0,0,200,200,30,0,30,40,10,0,7,0",10002)); CHECK(!ui.maintenanceStateSafe(10002));
  CHECK(ui.ingest("STATE",idle,10003)); CHECK(ui.maintenanceStateSafe(10003));
  for (const auto& action : std::vector<Submission>{{"TEMP","E,200"},{"FAN","0,100"},{"BABYSTEP","Z,0.01"},{"CD","ROOT"},{"LOCAL_OTA_UPDATE",""}})
    CHECK(!ui.requestAction(action.verb.c_str(),action.payload.c_str(),10003));
  CHECK(sink.sent.size() == count); // telemetry acceptance never unlocks actions
  ui.setUpdating(false); CHECK(!ui.linkFresh(100)); ready(ui);
  CHECK(ui.ingest("STATE","0,0,0,200,200,30,0,30,40,10,0,7,0",100)); CHECK(!ui.maintenanceAllowed(100));
  CHECK(!ui.requestAction("LOCAL_OTA_UPDATE","",100)); ready(ui);
  CHECK(ui.requestAction("LOCAL_OTA_UPDATE","",100)); CHECK(ui.ingest("STATE",printing,100)); CHECK(!ui.confirm(true,100));
  ready(ui); confirmed(ui,"LOCAL_OTA_UPDATE",""); CHECK(ui.updating());
}

void jobTelemetryAndPolling() {
  Sink sink; UiController ui(sink); ready(ui); MockPainter painter;
  CHECK(ui.ingest("JOB","cube%2Ctest%25.gcode,4294967295,123456",100));
  CHECK(std::string(ui.model().jobName) == "cube,test%.gcode");
  CHECK(ui.model().jobTotalBytes == UINT32_MAX && ui.model().jobReadPos == 123456);
  paintAll(ui,painter,100); CHECK(painter.lines[6].find("cube,test%.gcode") != std::string::npos);
  CHECK(painter.lines[7].find("123456 / 4294967295") != std::string::npos);
  paintAll(ui,painter,5100); CHECK(painter.lines[7].find("STALE JOB") != std::string::npos);
  const auto old = ui.model();
  for (const char* bad : {"bad%0A,100,1","bad%,100,1","cube,100,101","cube,4294967296,0",
       "cube,100,-1","cube,nan,0","cube,100","cube,100,1,extra",",100,1"}) {
    CHECK(!ui.ingest("JOB",bad,200)); CHECK(ui.model().jobReadPos == old.jobReadPos);
    CHECK(ui.model().lastJobAt == old.lastJobAt);
  }
  CHECK(ui.ingest("JOB",(std::string(100,'N')+",100,10").c_str(),200)); CHECK(std::strlen(ui.model().jobName) == 64);
  CHECK(ui.ingest("JOB",",0,0",200)); CHECK(ui.model().jobValid && !*ui.model().jobName);
  ui.open(Screen::Print,200); paintAll(ui,painter,200); CHECK(painter.lines[9] == "FILE: none");
  ready(ui,0); ui.tick(0); CHECK(sink.sent.back().verb == "HELLO");
  CHECK(ui.ingest("STATE",printing,1000)); ui.tick(1000); CHECK(sink.sent.back().verb == "STATE");
  ui.tick(1500); CHECK(sink.sent.back().verb == "INFO");
  ui.tick(2000); CHECK(sink.sent.back().verb == "JOB" && sink.sent.back().payload.empty());
  CHECK(ui.ingest("STATE",paused,3000)); ui.tick(4000); CHECK(sink.sent.back().verb == "JOB");
  const auto count = sink.sent.size(); CHECK(ui.ingest("STATE",idle,5000)); ui.tick(6000);
  for (unsigned i = unsigned(count); i < sink.sent.size(); ++i) CHECK(sink.sent[i].verb != "JOB");
  for (const auto& action : sink.sent) CHECK(action.verb == "HELLO" || action.verb == "STATE" || action.verb == "INFO" || action.verb == "JOB");
  ui.invalidateLink(); CHECK(!ui.model().jobValid);
}

void fanControls() {
  Sink sink; UiController ui(sink); ready(ui); CHECK(!ui.actionAllowed("FAN","0,100",100));
  CHECK(ui.ingest("CAPS","1,511,120,120,120,170,250,100",100));
  for (const char* bad : {"1,0","1,40","1,100","2,0","01,50","0,101","0,-1","0,nan","0,1.5","0,100,0","","0"})
    CHECK(!ui.requestAction("FAN",bad,100));
  CHECK(!ui.actionAllowed("FAN","1,0",100)); CHECK(!ui.actionAllowed("FAN","1,100",100));
  CHECK(ui.ingest("FANS","37,40",100)); // request below hot floor, effective is motion-reported
  CHECK(ui.model().fanTarget[0] == 37 && ui.model().fanTarget[1] == 40);
  CHECK(!ui.ingest("FANS","101,50",100)); CHECK(!ui.ingest("FANS","1,101",100));
  CHECK(!ui.ingest("FANS","1,1.5",100)); CHECK(!ui.ingest("FANS","1,50,2",100));
  CHECK(ui.model().fanTarget[0] == 37 && ui.model().fanTarget[1] == 40);
  MockPainter painter; ui.open(Screen::Fans,100); paintAll(ui,painter,100);
  CHECK(painter.lines[9].find("request 37%") != std::string::npos && painter.lines[9].find("EFFECTIVE 40%") != std::string::npos);
  CHECK(painter.lines[6].find("40% minimum at 50 C") != std::string::npos);
  CHECK(painter.lines[7].find("PB3 controller fan") != std::string::npos);
  CHECK(painter.styles[6] == RowStyle::Disabled && painter.styles[7] == RowStyle::Disabled);
  CHECK(painter.lines[10].find("part-cooling + heatbreak") != std::string::npos);
  for (const auto& line : painter.lines) {
    CHECK(line.find("255 C") == std::string::npos);
    CHECK(line.find("unresolved") == std::string::npos);
  }
  CHECK(ui.model().maxHotend == 250); // fan policy never changes CAPS heater limits
  const auto count = sink.sent.size(); ui.onEncoder(0,Click,100); ui.onEncoder(INT_MAX,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(ui.screen() == Screen::Confirm && ui.selection() == 0); CHECK(sink.sent.size() == count);
  paintAll(ui,painter,100); CHECK(painter.lines[3].find("hot floor stays active") != std::string::npos);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().verb == "FAN" && sink.sent.back().payload == "0,100");
  CHECK(ui.model().fanTarget[0] == 37 && ui.model().fanTarget[1] == 40); feedback(ui,"FAN");
  CHECK(ui.model().fanTarget[0] == 37 && ui.model().fanTarget[1] == 40); // ACK is not fan feedback
  CHECK(ui.ingest("FANS","100,100",100)); CHECK(ui.model().fanTarget[1] == 100);
  ui.open(Screen::Fans,100); ui.onEncoder(0,Click,100); ui.onEncoder(INT_MIN,NoEvent,100); ui.onEncoder(0,Click,100);
  CHECK(ui.confirm(true,100)); CHECK(sink.sent.back().payload == "0,0"); feedback(ui,"FAN");
  CHECK(ui.ingest("FANS","0,40",100)); ui.open(Screen::Fans,100); paintAll(ui,painter,100);
  CHECK(painter.lines[9].find("request 0%") != std::string::npos && painter.lines[9].find("EFFECTIVE 40%") != std::string::npos);
  CHECK(painter.lines[5].find("hot floor remains") != std::string::npos);
  go(ui,Screen::Fans,1); CHECK(ui.screen() == Screen::Confirm && ui.selection() == 0);
  CHECK(ui.confirm(false,100)); const auto cancelled = sink.sent.size();
  go(ui,Screen::Fans,1); CHECK(sink.sent.size() == cancelled); CHECK(ui.confirm(true,100));
  CHECK(sink.sent.back().payload == "0,0"); feedback(ui,"FAN"); CHECK(ui.model().fanTarget[1] == 40);
  const auto readOnly = sink.sent.size();
  for (unsigned i = 2; i < 4; ++i) { go(ui,Screen::Fans,i); CHECK(ui.screen() == Screen::Fans); CHECK(sink.sent.size() == readOnly); }
  go(ui,Screen::Fans,4); CHECK(ui.screen() == Screen::Settings); CHECK(sink.sent.size() == readOnly);
  CHECK(ui.ingest("STATE","0,0,0,49,0,30,0,30,40,10,0,7,0",100));
  CHECK(ui.model().fanTarget[1] == 40); // temperature changes do not synthesize effective PWM
  CHECK(ui.ingest("FANS","0,0",100)); CHECK(ui.model().fanTarget[1] == 0);
  CHECK(ui.ingest("STATE","0,0,0,50,0,30,0,30,40,10,0,7,0",100));
  CHECK(ui.model().fanTarget[1] == 0); CHECK(ui.ingest("FANS","0,40",100));
  CHECK(ui.ingest("FANS","65,65",100)); // a higher slicer/manual request wins on the MCU
  ui.open(Screen::Fans,100); paintAll(ui,painter,100); CHECK(painter.lines[4].find("65%") != std::string::npos);
  CHECK(ui.ingest("STATE",printing,100)); confirmed(ui,"FAN","0,100"); feedback(ui,"FAN",100,printing);
  CHECK(ui.ingest("STATE",paused,100)); confirmed(ui,"FAN","0,60"); feedback(ui,"FAN",100,paused);
  ui.tick(100); CHECK(sink.sent.back().verb == "HELLO");
  ui.tick(101); CHECK(sink.sent.back().verb == "FANS" && sink.sent.back().payload.empty());
  CHECK(ui.ingest("FANS","60,60",101)); CHECK(ui.model().fanTarget[0] == 60 && ui.model().fanTarget[1] == 60);
  CHECK(!ui.actionAllowed("FAN","0,100",4000));
  CHECK(ui.ingest("STATE","0,0,0,200,0,30,0,30,40,10,0,7,1",100)); CHECK(!ui.actionAllowed("FAN","0,100",100));
  ready(ui); CHECK(ui.ingest("CAPS","1,511,120,120,120,170,250,100",100));
  confirmed(ui,"FAN","0,100"); const auto sent = sink.sent.size(); CHECK(ui.ingest("STATE",idle,3000)); ui.tick(5100);
  CHECK(!ui.pending()); for (unsigned i = unsigned(sent); i < sink.sent.size(); ++i) CHECK(sink.sent[i].verb != "FAN");
  go(ui,Screen::Main,2,3000); CHECK(ui.screen() == Screen::Settings);
  ui.onEncoder(0,Click,3000); CHECK(ui.screen() == Screen::Fans); // reachable through Settings
  for (const auto& command : sink.sent) if (command.verb == "FAN") CHECK(command.payload.compare(0,2,"0,") == 0);
}

// Host-only register/pixel recorder; no hardware APIs or physical UART access.
struct DisplayBus final : mpsm::DisplayIo {
  bool held = false;
  unsigned bits = 8, pixelTransfers = 0, strobes = 0;
  std::vector<unsigned> bytes;
  bool claim() override { if (held) return false; held = true; return true; }
  void release() override { held = false; }
  bool configureSpi(std::uint32_t) override { return true; }
  bool pinMode(std::uint8_t, mpsm::PinMode) override { return true; }
  bool writePin(std::uint8_t gpio, bool high) override { if (gpio == 12 && !high) ++strobes; return true; }
  bool setWordBits(std::uint8_t n) override { bits = n; return true; }
  bool transferWord(std::uint16_t n) override { CHECK(held); if (bits == 8) bytes.push_back(n); else ++pixelTransfers; return true; }
  void delayMs(std::uint16_t) override {}
  void service() override {}
};
void clippedRenderer() {
  DisplayBus bus; mpsm::Display display(bus); CHECK(display.begin()); DisplayPainter painter(display);
  bus.bytes.clear(); bus.strobes = 0;
  CHECK(painter.fill(-10,-20,20,30,0xffff)); CHECK(bus.strobes == 100);
  CHECK(bus.bytes[11] == 0 && bus.bytes[23] == 9 && bus.bytes[35] == 0 && bus.bytes[47] == 9);
  bus.bytes.clear(); bus.strobes = 0; CHECK(painter.fill(853,479,INT_MAX,INT_MAX,0)); CHECK(bus.strobes == 1);
  CHECK(bus.bytes[5] == 3 && bus.bytes[11] == 85 && bus.bytes[17] == 3 && bus.bytes[23] == 85);
  bus.bytes.clear(); CHECK(painter.fill(INT_MIN,INT_MIN,INT_MAX,INT_MAX,0)); CHECK(bus.bytes.empty());
  CHECK(painter.fill(INT_MAX,INT_MAX,INT_MAX,INT_MAX,0)); CHECK(bus.bytes.empty());
  CHECK(painter.text(INT_MIN,0,"TEXT",0xffff,0)); CHECK(bus.bytes.empty());
  CHECK(painter.text(854,0,"TEXT",0xffff,0)); CHECK(bus.bytes.empty());
  CHECK(painter.text(0,480,"TEXT",0xffff,0)); CHECK(bus.bytes.empty());
  CHECK(!painter.text(0,0,"TEXT",0xffff,0,0)); CHECK(!painter.text(0,0,nullptr,0xffff,0));
   bus.pixelTransfers = bus.strobes = 0; CHECK(painter.text(-6,-4,"Ab9?!",0xffff,0)); CHECK(bus.strobes == 54*10);CHECK(bus.pixelTransfers>0&&bus.pixelTransfers<bus.strobes);
  CHECK(!painter.row(15,"invalid",RowStyle::Normal)); CHECK(painter.row(14,"Last row",RowStyle::Selected));
  CHECK(display.ready()); CHECK(!bus.held);
}

void malformedFuzz() {
  Sink sink; UiController ui(sink); ready(ui);
  std::uint32_t random = 0x12345678;
  for (unsigned i = 0; i < 5000; ++i) {
    char payload[180];
    random = random*1664525u+1013904223u;
    const unsigned length = random%179;
    for (unsigned n = 0; n < length; ++n) { random = random*1664525u+1013904223u; payload[n] = char(1+random%126); }
    payload[length] = 0;
    for (const char* v : {"STATE","CAPS","FILE","LIST_END","INFO","ACK","ERROR","JOB","FANS"}) ui.ingest(v,payload,i);
    CHECK(ui.model().fileCount <= FileCapacity); CHECK(sink.sent.empty());
  }
}
int main() {
  CHECK(sizeof(Model) < 2048); CHECK(sizeof(UiController) < 4096); CHECK(sizeof(DisplayPainter) < 2048);
  telemetryAndPolling(); safetyAndConfirmations(); hierarchyAndContextBack(); incrementalPainting(); axisThermalAndExtrusionMenus();
  babystepsAndTram(); filesAndPrint(); fileGenerationSafety(); maintenanceAndPainting();
  jobTelemetryAndPolling(); fanControls(); clippedRenderer(); malformedFuzz();
  std::cout << "PASS: nested menus/contextual back, one-row latest-view painting/fairness, bounded telemetry, safe polling, SD generations/CD, JOB bytes/name, fans, maintenance readonly refresh/action lock, paused XYZ babysteps, confirmations, stale/cold/homing/caps gates, ACK semantics, no replay, clipped RGB565 renderer, 5000-input fuzz. New UI changes hardware UNTESTED.\n";
}
