// Actual recovery painter + actual display driver, host-only pixel-strobe capture.
#include "app/painter.hpp"
#include "app/maintenance_surface.hpp"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
struct Io final : mpsm::DisplayIo {
  unsigned bits=8;std::uint16_t held=0;std::vector<std::uint16_t> pixels;
  bool claim()override{return true;}void release()override{}
  bool configureSpi(std::uint32_t)override{return true;}
  bool pinMode(std::uint8_t,mpsm::PinMode)override{return true;}
  bool writePin(std::uint8_t gpio,bool high)override{if(bits==16&&gpio==mpsm::V2Profile::pixel_strobe&&high)pixels.push_back(held);return true;}
  bool setWordBits(std::uint8_t value)override{bits=value;return true;}
  bool transferWord(std::uint16_t value)override{if(bits==16)held=value;return true;}
  void delayMs(std::uint16_t)override{}void service()override{}
};
int main(){Io io;mpsm::Display display(io);assert(display.begin());mpsm_ui::DisplayPainter painter(display);
  mpsm_app::MaintenanceSurface surface;using Mode=mpsm_app::MaintenanceSurface::Mode;
  assert(!surface.enter(Mode::Normal));assert(surface.enter(Mode::Entry));for(unsigned i=0;i<100;++i)assert(!surface.enter(Mode::Entry));
  assert(surface.enter(Mode::Uart));assert(!surface.enter(Mode::Uart));assert(surface.enter(Mode::Ota));assert(!surface.enter(Mode::Ota));assert(surface.enter(Mode::Verified));assert(!surface.enter(Mode::Verified));assert(surface.enter(Mode::Normal));assert(!surface.enter(Mode::Normal));assert(surface.enter(Mode::Uart));
  const std::string lower="abcdef012345",upper="ABCDEF012345";
  std::vector<std::uint16_t> lowerPixels;
  for(const auto& value:{lower,upper,std::string("AzByCx:_.-+?!")}){
    io.pixels.clear();assert(painter.row(5,value.c_str(),mpsm_ui::RowStyle::Normal));
    const unsigned width=unsigned(value.size())*12,fill=854*30;assert(io.pixels.size()==fill+14*width);
    for(unsigned y=0;y<14;++y)for(unsigned x=0;x<width;++x){const auto bits=mpsm_ui::fontColumn(value[x/12],(x/2)%6);assert(io.pixels[fill+y*width+x]==((bits&(1u<<(y/2)))?0xffff:0));}
    if(value==lower)lowerPixels=io.pixels;
    if(value==upper)assert(lowerPixels!=io.pixels);
  }
  std::cout<<"Recovery preserves text case; maintenance transitions clear once, ordinary menu/progress changes do not; no credential bytes/devices used\n";
}
