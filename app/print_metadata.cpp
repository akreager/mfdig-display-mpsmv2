#include "print_metadata.hpp"
#include <cmath>
namespace mpsm_ui {
namespace {
int hex(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
std::uint32_t crc(const std::uint8_t* b,unsigned count){std::uint32_t value=0xffffffff;for(unsigned i=0;i<count;++i){value^=b[i];for(unsigned n=0;n<8;++n)value=(value>>1)^((value&1)?0xedb88320u:0);}return value^0xffffffff;}
bool duration(const char* text,std::uint32_t& seconds){double total=0;unsigned groups=0;while(*text){while(*text==' ')++text;if(!*text)break;
  double n=0,place=.1;bool dot=false,digits=false;unsigned count=0;
  while((*text>='0'&&*text<='9')||*text=='.'){if(++count>10)return false;if(*text=='.'){if(dot)return false;dot=true;}else{digits=true;if(dot){n+=(*text-'0')*place;place*=.1;}else n=n*10+(*text-'0');}++text;}
  if(!digits)return false;
  while(*text==' ')++text;
  double factor=1;
  if(*text){factor=*text=='d'?86400:*text=='h'?3600:*text=='m'?60:*text=='s'?1:0;if(!factor)return false;++text;}else if(groups)return false;
  total+=n*factor;if(!std::isfinite(total)||total>31536000)return false;++groups;
  }if(!groups||total<=0)return false;seconds=std::uint32_t(std::ceil(total));return true;
}
}
void MetadataParser::feed(const std::uint8_t* bytes,unsigned count){for(unsigned i=0;i<count;++i){const unsigned char c=bytes[i];
  if(c==0){result_.binary=true;continue;}if(c=='\r')continue;
  if(c=='\n'){if(!overflow_)line();used_=0;overflow_=false;continue;}
  if(c<32&&c!='\t'){result_.binary=true;continue;}
  if(used_+1>=sizeof(text_)){overflow_=true;continue;}text_[used_++]=char(c);
}}
void MetadataParser::line(){text_[used_]=0;const char* value=text_;while(*value==' '||*value=='\t')++value;if(*value++!=';')return;while(*value==' ')++value;
  const char* time=nullptr;
  if(!std::strncmp(value,"UI1_TIME ",9))time=value+9;
  else if(!std::strncmp(value,"TIME:",5))time=value+5;
  else if(!std::strncmp(value,"estimated printing time",23)){const auto* equal=std::strchr(value,'=');if(equal)time=equal+1;}
  if(time&&!result_.seconds){std::uint32_t seconds;if(duration(time,seconds))result_.seconds=seconds;}
  const char* material=nullptr;
  if(!std::strncmp(value,"UI1_MATERIAL ",13))material=value+13;
  else if(!std::strncmp(value,"filament_type",13)){const auto* equal=std::strchr(value,'=');if(equal)material=equal+1;}
  if(material&&!*result_.material){while(*material==' ')++material;unsigned i=0;for(;i<7&&material[i]&&material[i]!=';';++i){if(material[i]<32||material[i]>126)break;result_.material[i]=material[i];}result_.material[i]=0;}
  if(!std::strncmp(value,"UI1_PREVIEW32 ",14)){
    result_.previewValid=false;
    value+=14;if(std::strlen(value)!=66||value[0]<'0'||value[0]>'3'||value[1]!=':'){previewBad_=true;return;}
    const unsigned row=unsigned(value[0]-'0');if(rows_&(1u<<row)){previewBad_=true;result_.previewValid=false;return;}
    for(unsigned i=0;i<32;++i){const int a=hex(value[2+i*2]),b=hex(value[3+i*2]);if(a<0||b<0){previewBad_=true;return;}result_.preview[row*32+i]=std::uint8_t(a*16+b);}rows_|=1u<<row;
  }
  if(!std::strncmp(value,"UI1_PREVIEW_CRC ",16)){
    result_.previewValid=false;
    value+=16;std::uint32_t expected=0;if(std::strlen(value)!=8){previewBad_=true;return;}for(unsigned i=0;i<8;++i){const int n=hex(value[i]);if(n<0){previewBad_=true;return;}expected=(expected<<4)|unsigned(n);}
    result_.previewValid=!previewBad_&&rows_==15&&crc(result_.preview,128)==expected;
  }
}
bool PrintCache::begin(const FileEntry& file,std::uint32_t now){
  if(file.directory||launched_||owner_.model().state!=PrintState::Idle)return false;
  cancel();parser_=MetadataParser{};file_=file;cursor_=total_=attachedEpoch_=0;totalKnown_=tail_=skipLine_=attached_=false;started_=now;
  if(!owner_.model().featuresValid||!(owner_.model().features&Ui1Features::FileRead)){state_=State::Unavailable;return true;}
  if(!owner_.freshIntent(token_)){state_=State::Failed;return false;}state_=State::Reading;return true;
}
void PrintCache::tick(std::uint32_t now){
  if(launched_){const auto& guard=owner_.jobGuard();if(attached_){if(!owner_.jobGuardFresh(now)||!guard.media||guard.stopping||(guard.state!=PrintState::Printing&&guard.state!=PrintState::Paused)||guard.epoch!=attachedEpoch_||std::strcmp(guard.nonce,launchBinding_)||std::strcmp(guard.fileTag,token_))attached_=false;}
    else if(owner_.jobGuardFresh(now)&&guard.media&&!std::strcmp(guard.fileTag,token_)&&!std::strcmp(guard.nonce,launchBinding_)&&(guard.state==PrintState::Printing||guard.state==PrintState::Paused)&&(owner_.model().state==PrintState::Printing||owner_.model().state==PrintState::Paused)){attached_=true;attachedEpoch_=guard.epoch;}
    if((attachedEpoch_&&!attached_)||(!attachedEpoch_&&std::uint32_t(now-launchAt_)>=5000)){launched_=false;state_=State::Empty;}
    return;
  }
  if(state_!=State::Reading)return;
  const auto& model=owner_.model();
  if(!owner_.linkFresh(now)||model.state!=PrintState::Idle||model.moving||!model.filesComplete||model.fileGeneration!=file_.generation||std::uint32_t(now-started_)>60000){cancel();return;}
  const auto& chunk=owner_.fileChunk();
  if(chunk.valid&&chunk.offset==cursor_&&!std::strcmp(chunk.token,token_)){
    if(totalKnown_&&total_!=chunk.total){cancel();return;}total_=chunk.total;totalKnown_=true;
    unsigned first=0;if(skipLine_){while(first<chunk.count&&chunk.bytes[first]!='\n')++first;if(first<chunk.count){++first;skipLine_=false;}}
    parser_.feed(chunk.bytes+first,chunk.count-first);cursor_+=chunk.count;owner_.cancelFileRead();
    if(parser_.result().binary){cancel();return;}
    if(cursor_>=total_||(tail_&&cursor_>=total_)){parser_.finish();state_=State::Ready;return;}
    if(!tail_&&cursor_>=8192){parser_.boundary();tail_=true;if(parser_.result().seconds&&parser_.result().previewValid){state_=State::Ready;return;}cursor_=std::max(cursor_,total_>8192?total_-8192:cursor_);skipLine_=true;}
  }
  if(!owner_.fileChunk().waiting&&!owner_.requestFileChunk(file_.index,file_.generation,cursor_,token_,now))state_=State::Failed;
}
bool PrintCache::launchAllowed(std::uint32_t now)const{
  if(state_==State::Reading||state_==State::Empty||selected().binary)return false;
  const auto n=std::strlen(file_.name);if(n>=4){const char* p=file_.name+n-4;if((p[0]=='.')&&(p[1]=='3')&&(p[2]=='m'||p[2]=='M')&&(p[3]=='f'||p[3]=='F'))return false;} // raw projects/archives never go to the G-code interpreter
  char payload[32];std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file_.index),static_cast<unsigned long>(file_.generation));return owner_.actionAllowed("PSTART",payload,now);
}
bool PrintCache::launch(std::uint32_t now){if(!launchAllowed(now))return false;char payload[96];const bool tagged=state_==State::Ready&&owner_.model().featuresValid&&(owner_.model().features&Ui1Features::TaggedLaunch)&&owner_.jobGuardFresh(now);
  if(tagged)std::snprintf(payload,sizeof(payload),"%s,%lu,%lu",token_,static_cast<unsigned long>(file_.index),static_cast<unsigned long>(file_.generation));else std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(file_.index),static_cast<unsigned long>(file_.generation));
  if(!owner_.requestApprovedAction(tagged?"PSTART_T":"PSTART",payload,now))return false;
  launched_=tagged;attached_=false;launchAt_=now;std::strcpy(launchBinding_,owner_.jobGuard().nonce);if(!tagged)state_=State::Empty;return true;
}
bool PrintCache::active(std::uint32_t now)const{return launched_&&attached_&&owner_.jobGuardFresh(now)&&owner_.jobGuard().media&&(owner_.jobGuard().state==PrintState::Printing||owner_.jobGuard().state==PrintState::Paused)&&owner_.jobGuard().epoch==attachedEpoch_&&!std::strcmp(owner_.jobGuard().fileTag,token_)&&!std::strcmp(owner_.jobGuard().nonce,launchBinding_)&&!owner_.jobGuard().stopping&&(owner_.model().state==PrintState::Printing||owner_.model().state==PrintState::Paused);}
}
