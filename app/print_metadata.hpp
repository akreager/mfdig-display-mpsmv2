// Bounded comment parser and pre-launch cache; never reads SD during printing. MIT.
#pragma once
#include "ui.hpp"
#include <algorithm>
#include <cstring>
#include <cstdio>
namespace mpsm_ui {
struct PrintMetadata {
  std::uint32_t seconds=0;
  char material[8]{};
  std::uint8_t preview[128]{};
  bool previewValid=false,binary=false;
};
class MetadataParser {
public:
  void feed(const std::uint8_t* bytes,unsigned count);
  void finish(){if(used_&&!overflow_)line();used_=0;overflow_=false;}
  void boundary(){used_=0;overflow_=false;} // a tail window may begin inside a line
  const PrintMetadata& result()const{return result_;}
private:
  PrintMetadata result_;
  char text_[128]{};unsigned used_=0,rows_=0;
  bool overflow_=false,previewBad_=false;
  void line();
};
class PrintCache {
public:
  enum class State : std::uint8_t { Empty, Reading, Ready, Unavailable, Failed };
  explicit PrintCache(UiController& owner):owner_(owner){}
  bool begin(const FileEntry& file,std::uint32_t now);
  void tick(std::uint32_t now);
  void cancel(){owner_.cancelFileRead();if(state_==State::Reading)state_=State::Failed;}
  State state()const{return state_;}
  const PrintMetadata& selected()const{return parser_.result();}
  const FileEntry& file()const{return file_;}
  const char* ticket()const{return state_==State::Ready?token_:"";}
  const char* selectionToken()const{return token_;}
  bool launchAllowed(std::uint32_t now)const;
  bool launch(std::uint32_t now);
  bool active(std::uint32_t now)const;
  std::uint32_t remaining(std::uint32_t now)const{return active(now)&&selected().seconds>owner_.model().elapsed?selected().seconds-owner_.model().elapsed:0;}
private:
  UiController& owner_;MetadataParser parser_;FileEntry file_{};
  State state_=State::Empty;char token_[33]{},launchBinding_[33]{};
  std::uint32_t cursor_=0,total_=0,started_=0,launchAt_=0,attachedEpoch_=0;
  bool totalKnown_=false,tail_=false,skipLine_=false,launched_=false,attached_=false;
};
static_assert(sizeof(PrintCache)<512,"Metadata cache is records plus a 128-byte bitmap, not a framebuffer");
}
