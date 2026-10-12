// HOST ONLY: renders the real UI and real font into a framebuffer for review.
// The target renderer remains strip-based; no target code/device is executed.
#include "ui.hpp"
#include "../app/painter.cpp"
#include <vector>
#include <fstream>
#include <iostream>
namespace mpsm_ui {
class PreviewPainter:public Painter {
 public:
  std::vector<std::uint16_t> pixels=std::vector<std::uint16_t>(854*480);
  bool clear()override{std::fill(pixels.begin(),pixels.end(),0);return true;}
  bool row(std::uint8_t index,const char* text,RowStyle style)override {
    if(index>=15)return false;
    const std::uint16_t bg=style==RowStyle::Selected?0x0250:0;
    const std::uint16_t fg=style==RowStyle::Disabled?0x8410:style==RowStyle::Warning?0xfd20:style==RowStyle::Title?0x07ff:0xffff;
    for(unsigned y=unsigned(index)*30u;y<unsigned(index)*30u+30u;y++)for(unsigned x=0;x<854;x++)pixels[y*854+x]=bg;
    for(unsigned c=0;text[c]&&c<70;c++)for(unsigned col=0;col<5;col++)for(unsigned r=0;r<7;r++) {
      const auto value=(column(text[c],col)&(1u<<r))?fg:bg;
      for(unsigned dx=0;dx<2;dx++)for(unsigned dy=0;dy<2;dy++) {
        unsigned x=6+c*12+col*2+dx,y=index*30+8+r*2+dy;
        if(x<854&&y<480)pixels[y*854+x]=value;
      }
    }
    return true;
  }
  void save(const char* path){std::ofstream out(path,std::ios::binary);out<<"P6\n854 480\n255\n";
    for(auto p:pixels){char bytes[3]={char(((p>>11)&31)*255/31),char(((p>>5)&63)*255/63),char((p&31)*255/31)};out.write(bytes,3);}}
};
}
struct Sink:mpsm_ui::ActionSink{bool submit(const char*,const char*)override{return true;}};
int main(int argc,char**argv){if(argc!=3){return 2;}Sink sink;mpsm_ui::UiController ui(sink);mpsm_ui::PreviewPainter painter;
ui.ingest("CAPS","1,511,120,120,120,170,235,90",100);
ui.ingest("STATE","1,45,783,199.8,200,59.9,60,60,60,12.34,100,7,1",100);
ui.ingest("INFO","Marlin%202.1.2.8%20F070CBT6%20UI1",100);
ui.ingest("JOB","test_cube.gcode,400000,180000",100);
ui.paint(painter,100);painter.save(argv[1]);ui.open(mpsm_ui::Screen::Main,100);ui.paint(painter,100);painter.save(argv[2]);
std::cout<<"Rendered host-only status/menu previews; no device access.\n";}
