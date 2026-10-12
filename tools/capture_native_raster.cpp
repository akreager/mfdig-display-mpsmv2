// Real bounded native scene/raster + real display driver, HOST ONLY, no devices.
#include "app/approved_ui.hpp"
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <stdexcept>
#include <algorithm>
using namespace mpsm_ui;
struct Io : mpsm::DisplayIo {
  unsigned bits=8,words=0,pixels=0,services=0,registerWords=0;
  bool claim()override{return true;}void release()override{}
  bool configureSpi(std::uint32_t)override{return true;}
  bool pinMode(std::uint8_t,mpsm::PinMode)override{return true;}
  bool writePin(std::uint8_t gpio,bool high)override{if(gpio==12&&high)++pixels;return true;}
  bool setWordBits(std::uint8_t n)override{bits=n;return true;}
  bool transferWord(std::uint16_t)override{if(bits==16)++words;else ++registerWords;return true;}
  void delayMs(std::uint16_t)override{}void service()override{++services;}
};
struct Memory : SpanSink {
  std::vector<std::uint16_t> frame=std::vector<std::uint16_t>(854*480);
  Io io;mpsm::Display display{io};unsigned spans=0,changed=0;
  std::vector<unsigned> rows;
  Memory(){if(!display.begin())throw std::runtime_error("mock init");io.words=io.pixels=0;}
  bool write(unsigned x,unsigned y,unsigned count,const std::uint16_t* p)override{++spans;changed+=count;rows.push_back(y);for(unsigned n=0;n<count;++n)frame[y*854+x+n]=p[n];return display.writePixels({std::uint16_t(x),std::uint16_t(y),std::uint16_t(count),1},p,count);}
};
struct Sink : ActionSink {bool submit(const char*,const char*)override{return true;}};
struct Net : NetworkIo {bool scan()override{return false;}int scanResult()override{return 0;}bool scanRow(unsigned,ScanNetwork&)override{return false;}void releaseScan()override{}bool connect(const NetworkDraft&)override{return false;}bool connected(const char*,char (&)[16])override{return false;}void off()override{}};
void capture(const ApprovedScene& scene,const std::string& path){SceneRenderer renderer;Memory memory;unsigned calls=0;while(!renderer.paint(memory,scene)){if(++calls>2500)throw std::runtime_error("renderer never converged");}std::ifstream existing(path);if(existing.good())throw std::runtime_error("preserve existing capture");std::ofstream out(path,std::ios::binary);out<<"P6\n854 480\n255\n";for(auto p:memory.frame){const unsigned r=(p>>11)&31,g=(p>>5)&63,b=p&31;const unsigned char bytes[]={static_cast<unsigned char>((r<<3)|(r>>2)),static_cast<unsigned char>((g<<2)|(g>>4)),static_cast<unsigned char>((b<<3)|(b>>2))};out.write(reinterpret_cast<const char*>(bytes),3);}std::cout<<path<<": rows="<<calls<<", changedPixels="<<memory.changed<<", shiftedColors="<<memory.io.words<<", acceptanceStrobes="<<memory.io.pixels<<", spans="<<memory.spans<<"\n";}
void selection(ApprovedScene scene){SceneRenderer renderer;Memory memory;while(!renderer.paint(memory,scene)){}scene.tiles[2].focused=false;scene.tiles[3].focused=true;memory.rows.clear();memory.spans=memory.changed=memory.io.words=memory.io.pixels=0;unsigned calls=0;while(!renderer.paint(memory,scene,3)){if(++calls>1000)throw std::runtime_error("selection never converged");}bool drawnNew=false;for(auto y:memory.rows){if(y>=168)drawnNew=true;else if(drawnNew)throw std::runtime_error("old selection written after new");}if(!drawnNew||memory.changed>=7200)throw std::runtime_error("outline-only budget failed");std::cout<<"SELECTION_CHANGED pixels="<<memory.changed<<", shiftedColors="<<memory.io.words<<", strobes="<<memory.io.pixels<<", spans="<<memory.spans<<", old-before-new=true, scanlineCalls="<<calls<<"\n";}
void transition(const ApprovedScene& from,const ApprovedScene& to){SceneRenderer renderer;Memory memory;while(!renderer.paint(memory,from)){}memory.spans=memory.changed=memory.io.words=memory.io.pixels=memory.io.registerWords=0;unsigned calls=0;while(!renderer.paint(memory,to)){if(++calls>2500)throw std::runtime_error("page never converged");}std::cout<<"PAGE_CHANGED pixels="<<memory.changed<<", shiftedColors="<<memory.io.words<<", registerWords="<<memory.io.registerWords<<", strobes="<<memory.io.pixels<<", spans="<<memory.spans<<", scanlineCalls="<<calls<<"\n";}
int main(int argc,char** argv){if(argc!=2)return 2;const std::string path=argv[1];Sink sink;UiController owner(sink);ApprovedUi ui(owner);owner.ingest("CAPS","1,65535,120,120,120,170,250,100",100);owner.ingest("STATE","0,0,0,4,0,23,0,30,40,10,15,7,0",100);
  capture(ui.scene(100),path+"/main.ppm");selection(ui.scene(100));auto light=ui.scene(100);for(auto& t:light.tiles)t.theme=Theme::Light;capture(light,path+"/main-light.ppm");
  const auto main=ui.scene(100);ui.input(1,Click,100);transition(main,ui.scene(100));capture(ui.scene(100),path+"/prepare.ppm");ui.input(0,Click,100);ui.input(1,Click,100);capture(ui.scene(100),path+"/axis.ppm");
  owner.ingest("STATE","1,38,1800,200,200,60,60,30,40,10,15,7,1",101);ui.observe();capture(ui.scene(101),path+"/print.ppm");
  owner.ingest("STATE","0,0,0,4,0,23,0,30,40,10,15,7,0",102);Net netIo;NetworkManager net(netIo);ApprovedUi keyboard(owner,nullptr,&net);keyboard.input(2,Click,102);keyboard.input(1,Click,102);keyboard.input(1,Click,102);net.ssid("HostOnly");net.password("example123");keyboard.input(1,Click,102);capture(keyboard.scene(102),path+"/password-hidden.ppm");keyboard.input(2,Click,102);capture(keyboard.scene(102),path+"/password-visible.ppm");keyboard.input(-2,Click,102);keyboard.input(0,1,110);keyboard.input(0,NoEvent,2110);keyboard.input(0,2,2111);keyboard.input(6,Click,2112);capture(keyboard.scene(2112),path+"/password-control.ppm");
}
