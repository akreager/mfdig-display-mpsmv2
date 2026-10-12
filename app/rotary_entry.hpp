// Reusable bounded English ASCII rotary entry. No transport or storage. MIT.
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace mpsm_ui {
class RotaryEntry {
public:
  enum class Phase : std::uint8_t { Launcher, Characters, Controls, Confirm };
  enum class Event : std::uint8_t { None, Done, Cancel };
  enum class Error : std::uint8_t { None, Full, Invalid };
  bool begin(const char* value,unsigned maximum,bool password=false) {
    if(!value||maximum>63)return false;
    const auto n=std::strlen(value);if(n>maximum)return false;
    for(unsigned i=0;i<n;++i)if(value[i]<32||value[i]>126)return false;
    std::memset(buffer_,0,sizeof(buffer_));std::strcpy(buffer_,value);maximum_=maximum;phase_=Phase::Launcher;selection_=0;
    upper_=symbols_=started_=quit_=revealed_=false;password_=password;alpha_=symbol_=0;visible_=255;error_=Error::None;return true;
  }
  Phase phase() const { return phase_; }
  unsigned selection() const { return selection_; }
  const char* value() const { return buffer_; }
  void displayed(char (&out)[64])const{
    const unsigned n=std::strlen(buffer_);
    for(unsigned i=0;i<n;++i)out[i]=password_&&!revealed_&&i!=visible_?'*':buffer_[i];
    out[n]=0;
  }
  Error error() const { return error_; }
  void invalid() { error_=Error::Invalid; phase_=Phase::Launcher;selection_=0; }
  char character() const { return symbols_?symbols()[symbol_]:char((upper_?'A':'a')+alpha_); }
  bool password()const{return password_;}
  bool revealed()const{return password_&&revealed_;}
  void hide(){revealed_=false;visible_=255;}
  unsigned launcherCount()const{return password_?4:3;}
  unsigned controlsCount() const { return (symbols_?5:6)+(password_?1:0); }
  const char* control(unsigned index) const {
    static const char* letters[]={"Switch Case","Symbols","Backspace","Cancel","Done","Quit"};
    static const char* other[]={"Alphabet","Backspace","Cancel","Done","Quit"};
    if(password_&&index==controlsCount()-1)return revealed_?"Hide Password":"Show Password";
    return symbols_?other[index%5]:letters[index%6];
  }
  void turn(int delta) {
    if(phase_==Phase::Characters) { if(symbols_)symbol_=wrap(symbol_,delta,unsigned(std::strlen(symbols())));else alpha_=wrap(alpha_,delta,26); }
    else if(phase_==Phase::Controls)selection_=wrap(selection_,delta,controlsCount());
    else selection_=unsigned(std::max<std::int64_t>(0,std::min<std::int64_t>(phase_==Phase::Launcher?int(launcherCount()-1):1,std::int64_t(selection_)+delta)));
  }
  void hold() { if(phase_==Phase::Characters){phase_=Phase::Controls;selection_=0;} }
  Event click() {
    if(phase_==Phase::Characters) { const auto n=std::strlen(buffer_);if(n==maximum_)error_=Error::Full;else{buffer_[n]=character();buffer_[n+1]=0;visible_=password_?std::uint8_t(n):255;error_=Error::None;}return Event::None; }
    if(phase_==Phase::Launcher) {
      if(selection_==0) { if(!started_){symbols_=upper_=false;alpha_=0;started_=true;}phase_=Phase::Characters;selection_=0;error_=Error::None; }
      else if(selection_==1 && *buffer_)confirm(false);
      else if(selection_==2&&password_){if(revealed_)hide();else revealed_=true;}
      else if(selection_==launcherCount()-1){hide();return Event::Cancel;}
      return Event::None;
    }
    if(phase_==Phase::Confirm) {
      if(!selection_){phase_=return_;selection_=0;return Event::None;}
      hide();return quit_?Event::Cancel:Event::Done;
    }
    if(password_&&selection_==controlsCount()-1){if(revealed_)hide();else revealed_=true;return Event::None;}
    const unsigned action=selection_+(symbols_?1:0);
    if(action==0){upper_=!upper_;phase_=Phase::Characters;selection_=0;}
    else if(action==1){symbols_=!symbols_;phase_=Phase::Characters;selection_=0;}
    else if(action==2){const auto n=std::strlen(buffer_);if(n)buffer_[n-1]=0;visible_=255;error_=Error::None;}
    else if(action==3){phase_=Phase::Characters;selection_=0;}
    else if(action==4&&*buffer_)confirm(false);
    else if(action==5)confirm(true);
    return Event::None;
  }
  Event back() {
    if(phase_==Phase::Launcher){hide();return Event::Cancel;}
    if(phase_==Phase::Confirm){phase_=return_;selection_=0;}
    else if(phase_==Phase::Controls){phase_=Phase::Characters;selection_=0;}
    else confirm(true);
    return Event::None;
  }
private:
  char buffer_[64]{};
  unsigned maximum_=7,selection_=0,alpha_=0,symbol_=0;
  Phase phase_=Phase::Launcher,return_=Phase::Launcher;
  bool upper_=false,symbols_=false,started_=false,quit_=false,password_=false,revealed_=false;
  Error error_=Error::None;
  std::uint8_t visible_=255;
  static const char* symbols(){return "0123456789 !@#$%^&*()-_=+[]{}\\|;:'\",.<>/?`~";}
  static unsigned wrap(unsigned index,int delta,unsigned size) { const auto n=(std::int64_t(index)+delta)%size;return unsigned(n<0?n+size:n); }
  void confirm(bool quit){return_=phase_;phase_=Phase::Confirm;selection_=0;quit_=quit;}
};
static_assert(sizeof(RotaryEntry)<112,"Bound reusable text entry");
}
