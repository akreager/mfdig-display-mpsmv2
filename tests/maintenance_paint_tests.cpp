#include "../app/maintenance_paint.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
struct Painter : mpsm_ui::Painter {
  unsigned attempts=0;bool fail=false;unsigned last=0;
  bool clear() override {assert(false);return false;}
  bool row(std::uint8_t row,const char*,mpsm_ui::RowStyle) override {++attempts;last=row;return !fail;}
};
int main() {
  mpsm_app::MaintenancePaint paint;mpsm_app::MaintenancePaint::View view;Painter p;
  view.set(0,"WAITING",mpsm_ui::RowStyle::Title);
  for(unsigned i=0;i<15;++i) {const auto n=p.attempts;assert(!paint.paint(p,view));assert(p.attempts==n+1);}
  for(unsigned i=0;i<10000;++i) {assert(paint.paint(p,view));}
  assert(p.attempts==15);
  view.set(2,"UART 48 / 100 bytes");assert(!paint.paint(p,view));assert(p.last==2 && p.attempts==16);
  assert(paint.paint(p,view));
  view.set(2,"UART 96 / 100 bytes");p.fail=true;assert(!paint.paint(p,view));
  p.fail=false;assert(!paint.paint(p,view));assert(p.last==2);assert(paint.paint(p,view));
  view.set(0,"WAITING",mpsm_ui::RowStyle::Warning);assert(!paint.paint(p,view));assert(p.last==0);
  paint.reset();const auto n=p.attempts;assert(!paint.paint(p,view));assert(p.attempts==n+1);
  view.set(2,"old");view.set(2,"latest");assert(!std::strcmp(view.text[2],"latest"));
  std::cout<<"PASS: bounded dirty maintenance rows, no idle repaint, I/O retry and latest view\n";
}
