#include "remote_api.hpp"
#include <cstdio>
#include <cstring>
#include <cmath>
namespace mpsm_ui {
namespace {
char lower(char c){return c>='A'&&c<='Z'?char(c-'A'+'a'):c;}
bool eqi(const char* a,const char* b){for(unsigned i=0;i<1024;++i){if(lower(a[i])!=lower(b[i]))return false;if(!a[i])return true;}return false;}
bool copy(char* out,unsigned size,const char* value){const auto n=std::strlen(value);if(n>=size)return false;std::memcpy(out,value,n+1);return true;}
bool decimal(const char* text,std::uint32_t& out,std::uint32_t max){if(!text||!*text)return false;std::uint32_t n=0;for(;*text;++text){if(*text<'0'||*text>'9')return false;const unsigned d=unsigned(*text-'0');if(d>max||n>(max-d)/10)return false;n=n*10+d;}out=n;return true;}
bool real(const char* text,float& out){if(!text||!*text)return false;bool negative=false,digit=false,dot=false;float n=0,place=.1f;if(*text=='-'||*text=='+')negative=*text++=='-';unsigned count=0;
  for(;*text;++text){if(++count>12)return false;if(*text=='.'){if(dot)return false;dot=true;}else if(*text>='0'&&*text<='9'){digit=true;if(dot){n+=(*text-'0')*place;place*=.1f;}else n=n*10+(*text-'0');}else return false;}out=negative?-n:n;return digit&&std::isfinite(out);}
int hex(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
struct Form {
  char storage[HttpRequest::BodyMax+1]{};char* keys[5]{};char* values[5]{};unsigned count=0;bool good=false;
  explicit Form(const char* body){if(!body||std::strlen(body)>HttpRequest::BodyMax)return;std::strcpy(storage,body);char* next=storage;
    while(*next){if(count==5)return;char* key=next;char* end=std::strchr(next,'&');if(end){*end=0;next=end+1;}else next+=std::strlen(next);
      char* value=std::strchr(key,'=');if(!value)return;*value++=0;
      if(!decode(key)||!decode(value)||std::strlen(key)>16||std::strlen(value)>64)return;
      for(unsigned i=0;i<count;++i)if(!std::strcmp(keys[i],key))return;
      keys[count]=key;values[count++]=value;
    }good=count>0;
  }
  const char* get(const char* key)const{for(unsigned i=0;i<count;++i)if(!std::strcmp(keys[i],key))return values[i];return "";}
  bool only(const char* a,const char* b=nullptr,const char* c=nullptr)const{for(unsigned i=0;i<count;++i)if(std::strcmp(keys[i],"action")&&std::strcmp(keys[i],a)&&(b?std::strcmp(keys[i],b):true)&&(c?std::strcmp(keys[i],c):true))return false;return true;}
  static bool decode(char* text){char* out=text;for(char* p=text;*p;++p){unsigned char c=static_cast<unsigned char>(*p);if(c=='+')c=' ';else if(c=='%'){if(!p[1]||!p[2]||hex(p[1])<0||hex(p[2])<0)return false;c=static_cast<unsigned char>(hex(p[1])*16+hex(p[2]));p+=2;}if(c<32||c>126)return false;*out++=char(c);}*out=0;return true;}
};
}
bool constantEqual(const char* a,const char* b){const auto na=std::strlen(a),nb=std::strlen(b);unsigned diff=unsigned(na^nb);const auto n=na>nb?na:nb;for(std::size_t i=0;i<n;++i)diff|=unsigned((i<na?a[i]:0)^(i<nb?b[i]:0));return !diff;}
bool requestId(const char* id){if(!id||std::strlen(id)!=16)return false;for(unsigned i=0;i<16;++i)if(hex(id[i])<0)return false;return true;}
bool remoteHost(const char* host,const char* ip){char withPort[72];std::snprintf(withPort,sizeof(withPort),"%s:80",ip);return eqi(host,ip)||eqi(host,withPort)||eqi(host,"mpsm.local")||eqi(host,"mpsm.local:80");}
bool remoteOrigin(const char* origin,const char* host){char expected[100];std::snprintf(expected,sizeof(expected),"http://%s",host);return eqi(origin,expected);}
unsigned httpAdmission(const HttpRequest& r,const char* authorization,const char* csrf,const char* ip){
  if(r.error||!r.complete)return 400;
  if(!remoteHost(r.host,ip)||(*r.origin&&!remoteOrigin(r.origin,r.host)))return 403;
  if(!constantEqual(r.authorization,authorization))return 401;
  if(!std::strcmp(r.method,"POST")&&(!remoteOrigin(r.origin,r.host)||!constantEqual(r.csrf,csrf)))return 403;
  return 200;
}
bool HttpRequest::feed(char c){if(error||complete)return complete;if(!headers){if((static_cast<unsigned char>(c)<32&&c!='\r'&&c!='\n'&&c!='\t')||static_cast<unsigned char>(c)>=127){error=400;return false;}if(headerBytes==HeaderMax){error=431;return false;}header[headerBytes++]=c;header[headerBytes]=0;
    if(headerBytes>=4&&!std::memcmp(header+headerBytes-4,"\r\n\r\n",4)){if(!parse())return false;headers=true;if(!contentLength)complete=true;}
  }else{if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>=127){error=400;return false;}if(bodyBytes==contentLength){error=400;return false;}body[bodyBytes++]=c;body[bodyBytes]=0;if(bodyBytes==contentLength)complete=true;}return complete;}
bool HttpRequest::parse(){char* line=header;char* end=std::strstr(line,"\r\n");if(!end){error=400;return false;}*end=0;char version[16]{},extra[2]{};
  if(std::sscanf(line,"%7s %95s %15s %1s",method,path,version,extra)!=3||(!eqi(version,"HTTP/1.1")&&!eqi(version,"HTTP/1.0"))||path[0]!='/'||(std::strcmp(method,"GET")&&std::strcmp(method,"POST"))){error=400;return false;}
  bool lengthSeen=false,typeSeen=false;line=end+2;
  while(*line){end=std::strstr(line,"\r\n");if(!end){error=400;return false;}*end=0;if(!*line)break;char* value=std::strchr(line,':');if(!value){error=400;return false;}*value++=0;while(*value==' '||*value=='\t')++value;
    char* target=nullptr;unsigned size=0;
    if(eqi(line,"Host")){target=host;size=sizeof(host);}else if(eqi(line,"Origin")){target=origin;size=sizeof(origin);}else if(eqi(line,"Authorization")){target=authorization;size=sizeof(authorization);}
    else if(eqi(line,"X-CSRF-Token")){target=csrf;size=sizeof(csrf);}else if(eqi(line,"X-Request-ID")){target=id;size=sizeof(id);}
    else if(eqi(line,"Transfer-Encoding")){error=400;return false;}
    else if(eqi(line,"Content-Length")){std::uint32_t n=0;if(lengthSeen||!decimal(value,n,BodyMax)){error=413;return false;}lengthSeen=true;contentLength=unsigned(n);}
    else if(eqi(line,"Content-Type")){if(typeSeen||!eqi(value,"application/x-www-form-urlencoded")){error=415;return false;}typeSeen=true;}
    if(target&&(!*value||*target||!copy(target,size,value))){error=400;return false;}line=end+2;
  }
  if(!*host||(!std::strcmp(method,"POST")&&(!lengthSeen||!contentLength||!typeSeen))){error=400;return false;}return true;
}
bool JsonBuffer::text(const char* value){const auto n=std::strlen(value);if(!good_||!size_||used_+n>=size_){good_=false;return false;}std::memcpy(out_+used_,value,n+1);used_+=n;return true;}
bool JsonBuffer::quoted(const char* value){text("\"");for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){if(*p=='"'||*p=='\\'){char c[3]{'\\',char(*p),0};text(c);}else if(*p<32||*p>=127){char c[7];std::snprintf(c,sizeof(c),"\\u%04x",unsigned(*p));text(c);}else{char c[2]{char(*p),0};text(c);}}return text("\"");}
bool JsonBuffer::number(double value){if(!std::isfinite(value))return text("null");char out[32];std::snprintf(out,sizeof(out),"%.3f",value);return text(out);}
bool RemoteApi::state(char* out,std::size_t size,std::uint32_t now)const{
  JsonBuffer j(out,size);const auto& m=owner_.model();const bool fresh=owner_.linkFresh(now);const auto& p=display_.filaments().active();
  j.text("{\"schema\":1,\"fresh\":");j.boolean(fresh);j.text(",\"reserved\":");j.boolean(owner_.updating()||owner_.calibrationExclusive()||owner_.motionSession().active||owner_.pidExclusive()||owner_.extruderExclusive());
  j.text(",\"caps\":");j.number(m.capsValid?m.capabilities:0);j.text(",\"state\":");j.number(unsigned(m.state));j.text(",\"progress\":");j.number(m.progress);j.text(",\"elapsed\":");j.number(m.elapsed);
  j.text(",\"hot\":");fresh?j.number(m.hot):j.text("null");j.text(",\"hotTarget\":");fresh?j.number(m.hotTarget):j.text("null");j.text(",\"bed\":");fresh?j.number(m.bed):j.text("null");j.text(",\"bedTarget\":");fresh?j.number(m.bedTarget):j.text("null");
  j.text(",\"maxHot\":");j.number(m.maxHotend<260?m.maxHotend:260);j.text(",\"maxBed\":");j.number(m.maxBed<100?m.maxBed:100);j.text(",\"positions\":[");for(unsigned i=0;i<4;++i){if(i)j.text(",");fresh?j.number(m.position[i]):j.text("null");}j.text("]");
  const auto& cache=display_.printCache();const bool cached=cache.active(now),preview=cached&&cache.selected().previewValid;
  j.text(",\"job\":");j.quoted(fresh&&m.jobValid&&std::uint32_t(now-m.lastJobAt)<5000?m.jobName:"");j.text(",\"eta\":");cached&&cache.selected().seconds?j.number(cache.remaining(now)):j.text("null");j.text(",\"preview\":");j.boolean(preview);
  j.text(",\"previewBits\":\"");if(preview){const char hex[]="0123456789abcdef";for(auto b:cache.selected().preview){const char pair[3]{hex[b>>4],hex[b&15],0};j.text(pair);}}j.text("\",\"feed\":");owner_.ratesFresh(now)?j.number(m.feedPercent):j.text("null");j.text(",\"flow\":");owner_.ratesFresh(now)?j.number(m.flowPercent):j.text("null");
  j.text(",\"jobEpoch\":");owner_.jobGuardFresh(now)?j.number(owner_.jobGuard().epoch):j.text("null");j.text(",\"stopping\":");j.boolean(owner_.jobGuardFresh(now)&&owner_.jobGuard().stopping);
  j.text(",\"jobRevision\":");j.number(owner_.jobRevision());
  j.text(",\"fanRequested\":");fresh&&m.fanValid[0]?j.number(m.fanTarget[0]):j.text("null");j.text(",\"fanEffective\":");fresh&&m.fanValid[1]?j.number(m.fanTarget[1]):j.text("null");
  j.text(",\"profile\":{\"id\":");j.number(p.id);j.text(",\"revision\":");j.number(display_.filaments().revision());j.text(",\"name\":");j.quoted(p.name);j.text(",\"hot\":");j.number(p.hot);j.text(",\"bed\":");j.number(p.bed);j.text("},\"displayVersion\":");j.quoted(FirmwareRevision);j.text(",\"motionVersion\":");j.quoted(m.infoValid?m.motionRevision:"");
  j.text(",\"network\":{\"ssid\":");j.quoted(network_.connectedSsid());j.text(",\"ip\":");j.quoted(network_.address());j.text(",\"mdns\":");j.boolean(network_.mdns());j.text("},\"allowed\":{");
  const char* names[]={"hot","bed","pair","feed","flow","fan","home","pause","resume","jogX","jogY","jogZ","jogE"};
  const char* verbs[]={"TEMP","TEMP","TEMP_PAIR","FEED","FLOW","FAN","HOME","PAUSE","RESUME","JOG","JOG","JOG","JOG"};
  const char* payloads[]={"E,0","B,0","0,0","100","100","0,0","A","","","X,0.1","Y,0.1","Z,0.1","E,1"};
  for(unsigned i=0;i<13;++i){if(i)j.text(",");j.quoted(names[i]);j.text(":");bool allowed=owner_.actionAllowed(verbs[i],payloads[i],now);
    if(i>=9&&i<12){char negative[16];std::snprintf(negative,sizeof(negative),"%c,-0.1",payloads[i][0]);allowed=allowed||owner_.actionAllowed("JOG",negative,now);}j.boolean(allowed);}
  j.text(",\"stop\":");j.boolean(owner_.guardedStopAllowed(now));j.text(",\"liveZ\":");j.boolean(owner_.guardedZAllowed(now));
  j.text("},\"message\":");j.quoted(owner_.message());j.text("}");return j.good();
}
bool RemoteApi::files(char* out,std::size_t size,std::uint32_t now)const{JsonBuffer j(out,size);const auto& m=owner_.model();j.text("{\"ready\":");j.boolean(owner_.linkFresh(now)&&m.filesComplete&&m.fileGenerationValid);j.text(",\"page\":");j.number(m.filePage);j.text(",\"total\":");j.number(m.fileTotal);j.text(",\"generation\":");j.number(m.fileGeneration);j.text(",\"entries\":[");
  for(unsigned i=0;i<m.fileCount;++i){if(i)j.text(",");const auto& f=m.files[i];j.text("{\"index\":");j.number(f.index);j.text(",\"directory\":");j.boolean(f.directory);j.text(",\"name\":");j.quoted(f.name);char payload[32];std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(f.index),static_cast<unsigned long>(f.generation));j.text(",\"allowed\":");j.boolean(owner_.actionAllowed("PSTART",payload,now));j.text("}");}j.text("]}");return j.good();}
bool RemoteApi::preflight(char* out,std::size_t size,std::uint32_t now)const{
  JsonBuffer j(out,size);const auto& c=display_.printCache();
  const bool ready=c.state()==PrintCache::State::Ready&&display_.remotePreflightValid(now);
  j.text("{\"schema\":1,\"status\":");j.number(unsigned(c.state()));j.text(",\"ready\":");j.boolean(ready);j.text(",\"ticket\":");j.quoted(ready?c.ticket():"");j.text(",\"index\":");j.number(c.file().index);j.text(",\"generation\":");j.number(c.file().generation);j.text(",\"name\":");j.quoted(c.file().name);j.text(",\"seconds\":");ready&&c.selected().seconds?j.number(c.selected().seconds):j.text("null");j.text(",\"previewBits\":\"");
  if(ready&&c.selected().previewValid){const char hex[]="0123456789abcdef";for(auto b:c.selected().preview){const char pair[3]{hex[b>>4],hex[b&15],0};j.text(pair);}}
  j.text("\",\"launchAllowed\":");j.boolean(ready&&c.launchAllowed(now));j.text("}");return j.good();
}
unsigned RemoteApi::command(const char* id,const char* body,std::uint32_t now){if(!requestId(id)||!body||std::strlen(body)>HttpRequest::BodyMax)return 400;
  for(const auto& old:receipts_)if(!std::strcmp(old.id,id)&&std::uint32_t(now-old.at)<300000)return std::strcmp(old.body,body)?409:old.code;
  const unsigned code=apply(body,now);auto& row=receipts_[cursor_++%4];std::strcpy(row.id,id);std::strcpy(row.body,body);row.at=now;row.code=code;return code;
}
void RemoteApi::invalidateApprovals(){for(auto& row:approvals_)row=Approval{};display_.invalidateRemotePreflight();}
bool RemoteApi::approvalValid(unsigned index,const char* ticket,std::uint32_t now)const{
  const auto& a=approvals_[index];const auto& g=owner_.jobGuard();
  return Ui1Extruder::token(ticket)&&!a.used&&constantEqual(ticket,a.token)&&std::uint32_t(now-a.at)<(index?60000u:15000u)&&
    owner_.jobGuardFresh(now)&&a.revision==owner_.jobRevision()&&a.epoch==g.epoch&&constantEqual(a.nonce,g.nonce)&&!g.stopping;
}
unsigned RemoteApi::approval(const char* kind,char* out,std::size_t size,std::uint32_t now){
  const unsigned index=!std::strcmp(kind,"stop")?0:!std::strcmp(kind,"z")?1:2;
  if(index==2)return 400;
  if(index==0?!owner_.guardedStopAllowed(now):!owner_.guardedZAllowed(now))return 409;
  Approval next;if(!owner_.freshIntent(next.token))return 503;
  std::strcpy(next.nonce,owner_.jobGuard().nonce);next.epoch=owner_.jobGuard().epoch;next.revision=owner_.jobRevision();next.at=now;
  JsonBuffer j(out,size);j.text("{\"ticket\":");j.quoted(next.token);j.text(",\"jobEpoch\":");j.number(next.epoch);j.text(",\"jobRevision\":");j.number(next.revision);j.text(",\"kind\":");j.quoted(kind);j.text("}");
  if(!j.good())return 503;
  approvals_[index]=next;return 200;
}
unsigned RemoteApi::apply(const char* body,std::uint32_t now){Form f(body);if(!f.good)return 400;const char* action=f.get("action");char payload[80]{};const char* verb=nullptr;std::uint32_t value=0;
  if(!std::strcmp(action,"hot")||!std::strcmp(action,"bed")){if(!f.only("value")||!decimal(f.get("value"),value,!std::strcmp(action,"hot")?260:100))return 400;verb="TEMP";std::snprintf(payload,sizeof(payload),"%c,%lu",!std::strcmp(action,"hot")?'E':'B',static_cast<unsigned long>(value));}
  else if(!std::strcmp(action,"off")){if(!f.only("action"))return 400;verb="TEMP_PAIR";std::strcpy(payload,"0,0");}
  else if(!std::strcmp(action,"preheat")){std::uint32_t revision=0;const auto& p=display_.filaments().active();if(!f.only("id","revision")||!decimal(f.get("id"),value,0xffffffff)||!decimal(f.get("revision"),revision,0xffffffff))return 400;if(value!=p.id||revision!=display_.filaments().revision())return 409;verb="TEMP_PAIR";std::snprintf(payload,sizeof(payload),"%u,%u",unsigned(p.hot),unsigned(p.bed));}
  else if(!std::strcmp(action,"feed")||!std::strcmp(action,"flow")||!std::strcmp(action,"fan")){if(!f.only("value")||!decimal(f.get("value"),value,300))return 400;verb=!std::strcmp(action,"feed")?"FEED":!std::strcmp(action,"flow")?"FLOW":"FAN";std::snprintf(payload,sizeof(payload),!std::strcmp(action,"fan")?"0,%lu":"%lu",static_cast<unsigned long>(value));}
  else if(!std::strcmp(action,"home")){const auto* axis=f.get("axis");if(!f.only("axis")||std::strlen(axis)!=1||!std::strchr("AXYZ",*axis))return 400;verb="HOME";std::strcpy(payload,axis);}
  else if(!std::strcmp(action,"jog")){const auto* axis=f.get("axis");float distance=0;if(!f.only("axis","distance")||std::strlen(axis)!=1||!std::strchr("XYZE",*axis)||!real(f.get("distance"),distance)||!distance||std::fabs(distance)>20)return 400;verb="JOG";std::snprintf(payload,sizeof(payload),"%c,%.3f",*axis,double(distance));}
  else if(!std::strcmp(action,"pause")||!std::strcmp(action,"resume")){if(!f.only("action"))return 400;verb=!std::strcmp(action,"pause")?"PAUSE":"RESUME";}
  else if(!std::strcmp(action,"stop")){
    if(!f.only("ticket","confirmed")||std::strcmp(f.get("confirmed"),"1"))return 400;
    if(!approvalValid(0,f.get("ticket"),now))return 409;
    auto& a=approvals_[0];a.used=true;return owner_.guardedStop(a.nonce,a.epoch,true,now)?202:409;
  }
  else if(!std::strcmp(action,"z_enable")){
    if(!f.only("ticket","accepted")||std::strcmp(f.get("accepted"),"1"))return 400;
    if(!approvalValid(1,f.get("ticket"),now)||!owner_.guardedZAllowed(now))return 409;
    approvals_[1].enabled=true;return 200;
  }
  else if(!std::strcmp(action,"z_end")){
    if(!f.only("ticket")||!Ui1Extruder::token(f.get("ticket"))||!constantEqual(f.get("ticket"),approvals_[1].token))return 409;
    approvals_[1].enabled=false;approvals_[1].used=true;return 200;
  }
  else if(!std::strcmp(action,"z_step")){
    float delta=0;if(!f.only("ticket","delta")||!real(f.get("delta"),delta)||std::fabs(std::fabs(delta)-.01f)>.000001f)return 400;
    if(!approvals_[1].enabled||!approvalValid(1,f.get("ticket"),now))return 409;
    return owner_.guardedZ(approvals_[1].nonce,approvals_[1].epoch,delta,now)?202:409;
  }
  else if(!std::strcmp(action,"list")){if(!f.only("page")||!decimal(f.get("page"),value,65535))return 400;if(display_.page()==NativePage::Files||owner_.model().state!=PrintState::Idle||owner_.model().moving)return 409;return owner_.requestFilesPage(value,now)?202:409;}
  else if(!std::strcmp(action,"prepare_file")){std::uint32_t generation=0;if(!f.only("index","generation")||!decimal(f.get("index"),value,65535)||!decimal(f.get("generation"),generation,65535))return 400;return display_.prepareRemoteFile(value,generation,now)?202:409;}
  else if(!std::strcmp(action,"cancel_file")){if(!f.only("action"))return 400;display_.cancelRemoteFile();return 200;}
  else if(!std::strcmp(action,"file")){std::uint32_t generation=0;if(!f.only("index","generation","ticket")||!decimal(f.get("index"),value,65535)||!decimal(f.get("generation"),generation,65535))return 400;
    const auto& m=owner_.model();for(unsigned i=0;i<m.fileCount;++i)if(m.files[i].index==value&&m.files[i].generation==generation&&!m.files[i].directory)return display_.launchRemoteFile(value,generation,f.get("ticket"),now)?202:409;
    if(*f.get("ticket"))return 400;
    verb="PSTART";std::snprintf(payload,sizeof(payload),"%lu,%lu",static_cast<unsigned long>(value),static_cast<unsigned long>(generation));}
  else if(!std::strcmp(action,"parent")){if(!f.only("action"))return 400;verb="CD";std::strcpy(payload,"UP");}
  else return 501; // no raw G-code, remote maintenance, flash/reset or unnegotiated operations
  if(!owner_.actionAllowed(verb,payload,now))return 409;
  return owner_.requestApprovedAction(verb,payload,now)?202:409;
}
}
