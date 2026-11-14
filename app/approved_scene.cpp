#include "approved_scene.hpp"
#include "native_font.hpp"
#include <algorithm>
#include <cstring>
#include <cmath>

namespace mpsm_ui {
namespace {
constexpr unsigned beginMenu[]={0,15,85,168,245,405,465,322};
constexpr unsigned endMenu[]={15,85,168,245,322,465,480,405};
constexpr unsigned beginPrint[]={0,15,145,230,307,405,465,405};
constexpr unsigned endPrint[]={15,145,230,307,405,465,480,405};
constexpr std::uint16_t rgb(unsigned hex){return ((hex>>19)&31)<<11|((hex>>10)&63)<<5|((hex>>3)&31);}
struct Palette {std::uint16_t background,foreground,muted,focus,accent,warning,card,quiet,line,focusText;};
Palette colors(Theme theme){return theme==Theme::Dark?
  Palette{rgb(0x111c27),rgb(0xeff5f7),rgb(0xa4b5c4),rgb(0x153c62),rgb(0x39baff),rgb(0xf0bd87),rgb(0x1b2a38),rgb(0x71889c),rgb(0x2a3b4b),rgb(0xb8e4ff)}:
  Palette{rgb(0xf4f7f7),rgb(0x20373d),rgb(0x546d76),rgb(0xd8edff),rgb(0x0069b4),rgb(0x94571b),rgb(0xffffff),rgb(0x728891),rgb(0xd6e0e1),rgb(0x00518e)};}
void rounded(std::uint16_t* pixels,unsigned y,int x,int top,int width,int height,int radius,std::uint16_t color){
  if(int(y)<top||int(y)>=top+height)return;
  const int dy=int(y)-top,edge=dy<radius?radius-dy-1:dy>=height-radius?dy-(height-radius):0;
  int inset=0;if(edge)inset=radius-int(std::sqrt(float(radius*radius-edge*edge)));
  std::fill(pixels+std::max(26,x+inset),pixels+std::min(828,x+width-inset),color);
}
int roundedInset(int row,int height,int radius){const int edge=row<radius?radius-row-1:row>=height-radius?row-(height-radius):0;return edge?radius-int(std::sqrt(float(radius*radius-edge*edge))):0;}
struct OutlineSpans {unsigned left=0,leftCount=0,right=0,rightCount=0;};
OutlineSpans outlineSpans(unsigned y,int top,int height){
  OutlineSpans spans;if(int(y)<top||int(y)>=top+height)return spans;
  const int row=int(y)-top,outer=roundedInset(row,height,12);spans.left=26+outer;
  if(row<2||row>=height-2){spans.leftCount=802-2*outer;return spans;}
  const int inner=2+roundedInset(row-2,height-4,10);spans.leftCount=unsigned(std::max(0,inner-outer));spans.right=828-inner;spans.rightCount=spans.leftCount;return spans;
}
void outline(std::uint16_t* pixels,unsigned y,int top,int height,std::uint16_t color){const auto spans=outlineSpans(y,top,height);std::fill(pixels+spans.left,pixels+spans.left+spans.leftCount,color);std::fill(pixels+spans.right,pixels+spans.right+spans.rightCount,color);}
std::uint16_t blend(std::uint16_t bg,std::uint16_t fg,unsigned a){const unsigned r=(((bg>>11)&31)*(15-a)+((fg>>11)&31)*a+7)/15,g=(((bg>>5)&63)*(15-a)+((fg>>5)&63)*a+7)/15,b=((bg&31)*(15-a)+(fg&31)*a+7)/15;return std::uint16_t((r<<11)|(g<<5)|b);}
unsigned fontScale(NativeFont font,unsigned scale){return font==NativeFont::Heading?1:font==NativeFont::Number?5:scale;}
unsigned width(const char* value,NativeFont font,unsigned scale=2){scale=fontScale(font,scale);unsigned result=0;for(;*value;++value)result+=nativeGlyph(font,std::uint8_t(*value)).advance*scale;return result;}
void text(std::uint16_t* pixels,unsigned y,const char* value,int x,int baseline,NativeFont font,std::uint16_t foreground,std::uint16_t background,int right,unsigned scale=2,unsigned cell=0){
  scale=fontScale(font,scale);
  if(int(y)<baseline-44*int(scale)||int(y)>baseline+12*int(scale))return;
  std::uint16_t levels[4];for(unsigned a=0;a<4;++a)levels[a]=blend(background,foreground,a*5);
  for(;*value&&x<right;++value){const auto g=nativeGlyph(font,std::uint8_t(*value));const int yy=int(y)-baseline-g.y*int(scale);
    const int glyphX=x+(cell?(int(cell)-int(g.advance*scale))/2:0);
    if(yy>=0&&yy<int(g.height*scale)){const unsigned row=unsigned(yy)/scale;
      for(unsigned src=0;src<g.width;src+=4){const auto b=nativeFontByte(g.offset+row*((g.width+3)/4)+src/4);for(unsigned part=0;part<4&&src+part<g.width;++part){const unsigned coverage=(b>>(6-part*2))&3;if(!coverage)continue;const int start=glyphX+(g.x+int(src+part))*int(scale);for(unsigned repeat=0;repeat<scale;++repeat){const int col=start+int(repeat);if(col>=26&&col<right&&col<828)pixels[col]=levels[coverage];}}}
    }
    x+=cell?cell:g.advance*scale;
  }
}
void centered(std::uint16_t* pixels,unsigned y,const char* value,int middle,int baseline,NativeFont font,std::uint16_t fg,std::uint16_t bg,int max,unsigned scale=2){const unsigned w=width(value,font,scale);text(pixels,y,value,middle-int(std::min(w,unsigned(max)))/2,baseline,font,fg,bg,middle+max/2,scale);}
void iconRow(std::uint16_t* pixels,unsigned y,const std::uint8_t* icon,int x,int top,unsigned size,std::uint16_t color){if(!icon||int(y)<top||int(y)>=top+int(size))return;const unsigned row=(y-top)*32/size;for(unsigned xx=0;xx<size;++xx){const unsigned col=xx*32/size;if(icon[row*4+col/8]&(128u>>(col%8)))if(x+int(xx)>=26&&x+int(xx)<828)pixels[x+xx]=color;}}
}
bool SceneTile::same(const SceneTile& o)const{return icon==o.icon&&style==o.style&&theme==o.theme&&focused==o.focused&&layout==o.layout&&(layout==TileLayout::Footer||printPage==o.printPage)&&page==o.page&&pages==o.pages&&std::memcmp(lines,o.lines,sizeof(lines))==0;}
void SceneTile::label(const char* value){std::memset(lines,0,sizeof(lines));layout=TileLayout::Text;if(!value)return;for(unsigned row=0;row<2&&*value;++row){unsigned n=0;while(n<63&&value[n]&&value[n]!='\n')++n;if(n==63&&value[n]){unsigned split=n;while(split&&value[split]!=' ')--split;if(split)n=split;}for(unsigned i=0;i<n;++i){const auto c=std::uint8_t(value[i]);lines[row][i]=(c>=32&&c<=126)||c==176?char(c):'?';}value+=n;while(*value==' '||*value=='\n')++value;}}
void SceneTile::carousel(const char* left,const char* current,const char* right){std::memset(lines,0,sizeof(lines));layout=TileLayout::Carousel;icon=Icon::None;std::strncpy(lines[0],left,30);std::strncpy(lines[0]+32,right,30);std::strncpy(lines[1],current,63);}
void SceneTile::preview(const std::uint8_t (&bits)[128]){layout=TileLayout::Preview32;icon=Icon::None;focused=false;std::memcpy(lines,bits,128);}
void SceneTile::header(const char* title,const char* status,Icon symbol,unsigned current,unsigned total,const char* subtitle){label(title);layout=TileLayout::Header;icon=symbol;std::strncpy(lines[1],status,15);std::strncpy(lines[1]+16,subtitle,47);page=std::uint8_t(std::min(current,20u));pages=std::uint8_t(std::min(total,20u));}
void SceneTile::footer(const char* hot,const char* bed,const char* filament){std::memset(lines,0,sizeof(lines));layout=TileLayout::Footer;icon=Icon::None;std::strncpy(lines[0],hot,31);std::strncpy(lines[0]+32,bed,31);std::strncpy(lines[1],filament,63);}
void SceneTile::number(const char* value,const char* unit,const char* hint,unsigned mode){std::memset(lines,0,sizeof(lines));layout=TileLayout::Number;icon=Icon::None;focused=false;page=std::uint8_t(mode);std::strncpy(lines[0],value,63);std::strncpy(lines[1],unit,31);std::strncpy(lines[1]+32,hint,31);}
unsigned SceneRenderer::firstRow(unsigned band,bool print){return band<8?(print?beginPrint:beginMenu)[band]:Height;}
unsigned SceneRenderer::lastRow(unsigned band,bool print){return band<8?(print?endPrint:endMenu)[band]:Height;}
void SceneRenderer::raster(const SceneTile& tile,unsigned band,unsigned y,const std::uint8_t* icon,std::uint16_t (&pixels)[Width]){
  const auto p=colors(tile.theme);std::fill(pixels,pixels+Width,p.background);
  if(tile.layout==TileLayout::Blank||band==0||band==6||band>=8||y<firstRow(band,tile.printPage)||y>=lastRow(band,tile.printPage))return;
  const bool focus=tile.focused||tile.style==TileStyle::Focus;const auto fg=tile.style==TileStyle::Disabled?p.quiet:tile.style==TileStyle::Warning?p.warning:p.foreground;
  if(tile.layout==TileLayout::Header){
    iconRow(pixels,y,icon,26,22,48,p.accent);text(pixels,y,tile.lines[0],88,59,NativeFont::Heading,fg,p.background,578);
    rounded(pixels,y,636,18,192,52,12,p.card);centered(pixels,y,tile.lines[1],732,55,NativeFont::Small,p.accent,p.card,172);
    for(unsigned n=0;tile.pages>1&&n<tile.pages;++n){const int x=573+(int(n)-(int(tile.pages)-1)/2)*20,dy=int(y)-44;if(std::abs(dy)<=5){const int half=int(std::sqrt(float(25-dy*dy)));std::fill(pixels+std::max(26,x-half),pixels+std::min(828,x+half+1),n==tile.page?p.accent:p.line);}}
    if(tile.printPage)text(pixels,y,tile.lines[1]+16,33,127,NativeFont::Subtitle,p.muted,p.background,820);
    return;
  }
  if(tile.layout==TileLayout::Footer){
    std::uint8_t mask[128];if(y>=420&&y<452){decodeIcon(Icon::Heat,mask);iconRow(pixels,y,mask,32,420,32,p.muted);decodeIcon(Icon::Bed,mask);iconRow(pixels,y,mask,302,420,32,p.muted);}
    text(pixels,y,tile.lines[0],78,453,NativeFont::Small,p.muted,p.background,284,2,20);text(pixels,y,tile.lines[0]+32,348,453,NativeFont::Small,p.muted,p.background,560,2,20);rounded(pixels,y,578,415,250,47,11,p.focus);centered(pixels,y,tile.lines[1],703,450,NativeFont::Small,p.focusText,p.focus,230);return;
  }
  if(tile.layout==TileLayout::Preview32){constexpr unsigned size=288,left=283,first=91;if(y>=first&&y<first+size){const unsigned row=(y-first)/9;for(unsigned x=0;x<size;++x){const unsigned bit=row*32+x/9;if(tile.previewData()[bit/8]&(0x80u>>(bit%8)))pixels[left+x]=fg;}}return;}
  if(tile.layout==TileLayout::Confirmation){
    const auto warning=tile.style==TileStyle::Warning?p.warning:p.foreground;
    centered(pixels,y,tile.lines[0],427,144,NativeFont::Body,warning,p.background,770);centered(pixels,y,tile.lines[1],427,208,NativeFont::Body,warning,p.background,770);
    for(unsigned index=0;index<2;++index){const int first=index?358:249;const bool selected=tile.page==index;rounded(pixels,y,26,first,802,86,12,p.card);if(selected)outline(pixels,y,first,86,p.accent);std::uint8_t mask[128];decodeIcon(index?Icon::Check:Icon::Back,mask);iconRow(pixels,y,mask,40,first+15,56,p.foreground);text(pixels,y,index?(tile.pages==1?"Confirm Stop":tile.pages==2?"Accept risk":"Confirm Changes"):"Cancel",112,first+57,NativeFont::Body,p.foreground,p.card,815);}
    return;
  }
  if(tile.layout==TileLayout::Number){
    centered(pixels,y,tile.lines[0],427,257,NativeFont::Number,p.accent,p.background,650);centered(pixels,y,tile.lines[1],427,318,NativeFont::Body,p.muted,p.background,600);
    rounded(pixels,y,26,156,110,126,12,p.card);rounded(pixels,y,718,156,110,126,12,p.card);centered(pixels,y,"-",81,247,NativeFont::Number,p.foreground,p.card,90);centered(pixels,y,"+",773,247,NativeFont::Number,p.foreground,p.card,90);
    if(tile.page==0){text(pixels,y,tile.lines[1]+32,32,432,NativeFont::Small,p.muted,p.background,420);rounded(pixels,y,428,380,400,83,12,p.focus);centered(pixels,y,"Finish",628,435,NativeFont::Body,p.focusText,p.focus,370);}
    else {centered(pixels,y,tile.lines[1]+32,427,367,NativeFont::Small,p.muted,p.background,770);rounded(pixels,y,26,407,802,56,12,p.focus);centered(pixels,y,tile.page==1?"Return to control":tile.page==3?"Calculate":"Finish editing",427,448,NativeFont::Subtitle,p.focusText,p.focus,780);}
    return;
  }
  if(tile.layout==TileLayout::Character){centered(pixels,y,tile.lines[0],427,300,NativeFont::Body,p.accent,p.background,575,4);return;}
  if(tile.layout==TileLayout::Carousel){centered(pixels,y,tile.lines[1],427,300,NativeFont::Body,p.accent,p.background,575);centered(pixels,y,tile.lines[0],180,369,NativeFont::Small,p.muted,p.background,260);centered(pixels,y,tile.lines[0]+32,674,369,NativeFont::Small,p.muted,p.background,260);return;}
  if(band==5){text(pixels,y,tile.lines[0],33,431,NativeFont::Small,fg,p.background,821);text(pixels,y,tile.lines[1],33,464,NativeFont::Small,fg,p.background,821);return;}
  if(band==1)return;
  const unsigned row=band==7?3:band-2;const int cardTop=(tile.printPage?153:91)+int(row)*77;
   const auto bg=p.card;rounded(pixels,y,26,cardTop,802,69,12,bg);if(focus)outline(pixels,y,cardTop,69,p.accent);iconRow(pixels,y,icon,40,cardTop+6,56,fg);
  const int x=tile.icon==Icon::None?40:112;
  if(tile.lines[1][0]){text(pixels,y,tile.lines[0],x,cardTop+29,NativeFont::Small,fg,bg,815);text(pixels,y,tile.lines[1],x,cardTop+60,NativeFont::Small,fg,bg,815);}else text(pixels,y,tile.lines[0],x,cardTop+48,NativeFont::Body,fg,bg,815);
}
void SceneRenderer::invalidate(){std::fill(known_,known_+8,false);active_=repairLine_=focusOnly_=confirmationOnly_=pageKnown_=erasing_=false;eraseMask_=0;cursor_=focusBurst_=0;}
void SceneRenderer::backgroundPainted(Theme theme){invalidate();printPage_=false;for(unsigned i=0;i<8;++i){displayed_[i]=SceneTile{};displayed_[i].theme=theme;displayed_[i].layout=TileLayout::Blank;known_[i]=true;}}
bool SceneRenderer::paint(SpanSink& sink,const ApprovedScene& desired,unsigned focus){
  if(!pageKnown_){pageKey_=desired.pageKey;pageKnown_=true;}
  else if(pageKey_!=desired.pageKey){pageKey_=desired.pageKey;erasing_=true;eraseMask_=0x9c;}
  if(!erasing_&&!active_&&printPage_!=desired.tiles[0].printPage){for(unsigned i:{1u,2u,3u,4u,7u})known_[i]=false;printPage_=desired.tiles[0].printPage;}
  if(!erasing_&&!active_&&known_[5]&&displayed_[5].layout==TileLayout::Confirmation&&desired.tiles[5].layout==TileLayout::Confirmation&&displayed_[5].page!=desired.tiles[5].page){
    bool onlySelection=true;
    for(unsigned i:{2u,3u,4u,7u,5u}){auto old=displayed_[i];old.page=desired.tiles[i].page;if(!known_[i]||!old.same(desired.tiles[i])||displayed_[i].page!=displayed_[5].page||desired.tiles[i].page!=desired.tiles[5].page)onlySelection=false;}
    if(onlySelection){transaction_=desired.tiles[5];oldConfirmation_=displayed_[5].page;confirmationStage_=0;y_=oldConfirmation_?358:249;confirmationOnly_=active_=true;}
  }
  if(confirmationOnly_){
    // Both buttons span several semantic bands. Retire the complete old outline
    // before drawing any new-border pixel, independent of band scan order.
    const auto p=colors(transaction_.theme);const int top=(confirmationStage_?transaction_.page:oldConfirmation_)?358:249;const auto spans=outlineSpans(y_,top,86);const auto color=confirmationStage_?p.accent:p.card;
    for(unsigned i=0;i<2;++i){const unsigned start=i?spans.right:spans.left,count=i?spans.rightCount:spans.leftCount;if(!count)continue;std::fill(next_+start,next_+start+count,color);if(!sink.write(start,y_,count,next_+start)){invalidate();return false;}}
    if(++y_==unsigned(top+86)){if(!confirmationStage_){confirmationStage_=1;y_=transaction_.page?358:249;}else{for(unsigned i:{2u,3u,4u,7u,5u}){displayed_[i]=transaction_;known_[i]=true;}confirmationOnly_=active_=false;}}
    return false;
  }
  if(!active_){
    int chosen=-1;
    if(erasing_){
      // Menu changes retire only the departing option bands. Header/footer use
      // direct changed-pixel updates; an unchanged temperature bar stays intact.
      for(unsigned i=0;i<8;++i)if(eraseMask_&(1u<<i)){
        if(!known_[i]||(printPage_==desired.tiles[0].printPage&&displayed_[i].same(desired.tiles[i]))){eraseMask_&=~(1u<<i);continue;}
        chosen=int(i);break;
      }
      if(chosen<0){erasing_=false;return false;}
    }
    // Retire every old selection before drawing a new one. Input is coalesced;
    // this is an ordered semantic transition, not another stored framebuffer.
    if(!erasing_)for(unsigned i:{2u,3u,4u,7u})if(known_[i]&&displayed_[i].focused&&!desired.tiles[i].focused&&!displayed_[i].same(desired.tiles[i])){chosen=int(i);break;}
    if(chosen<0&&focus<8&&focusBurst_<2&&(!known_[focus]||!displayed_[focus].same(desired.tiles[focus]))){chosen=int(focus);++focusBurst_;}
    if(chosen<0){for(unsigned i=0;i<8;++i){const unsigned candidate=(cursor_+i)%8;if(!known_[candidate]||!displayed_[candidate].same(desired.tiles[candidate])){chosen=int(candidate);cursor_=(candidate+1)%8;break;}}focusBurst_=0;}
    if(chosen<0)return true;
    band_=unsigned(chosen);transaction_=desired.tiles[band_];transactionErasing_=erasing_;
    if(erasing_){transaction_=SceneTile{};transaction_.theme=displayed_[band_].theme;transaction_.printPage=printPage_;transaction_.layout=displayed_[band_].layout;transaction_.pages=0;if(transaction_.layout!=TileLayout::Text&&transaction_.layout!=TileLayout::Header&&transaction_.layout!=TileLayout::Footer)transaction_.layout=TileLayout::Blank;}
    y_=firstRow(band_,printPage_);active_=true;auto old=displayed_[band_];old.focused=transaction_.focused;focusOnly_=!erasing_&&known_[band_]&&(band_==2||band_==3||band_==4||band_==7)&&transaction_.layout==TileLayout::Text&&transaction_.style!=TileStyle::Focus&&transaction_.lines[0][0]&&old.same(transaction_);if(!focusOnly_&&(!decodeIcon(transaction_.icon,newIcon_)||!decodeIcon(displayed_[band_].icon,oldIcon_))){active_=false;return false;}if(y_==lastRow(band_,printPage_)){displayed_[band_]=transaction_;known_[band_]=true;eraseMask_&=~(1u<<band_);active_=false;return false;}
  }
  if(focusOnly_){
    const auto p=colors(transaction_.theme);const unsigned row=band_==7?3:band_-2;const auto spans=outlineSpans(y_,(printPage_?153:91)+int(row)*77,69);const auto color=transaction_.focused?p.accent:p.card;
    for(unsigned i=0;i<2;++i){const unsigned start=i?spans.right:spans.left,count=i?spans.rightCount:spans.leftCount;if(!count)continue;std::fill(next_+start,next_+start+count,color);if(!sink.write(start,y_,count,next_+start)){focusOnly_=false;repairLine_=true;decodeIcon(transaction_.icon,newIcon_);decodeIcon(displayed_[band_].icon,oldIcon_);return false;}}
    if(++y_==lastRow(band_,printPage_)){displayed_[band_]=transaction_;known_[band_]=true;active_=false;}return false;
  }
  raster(transaction_,band_,y_,newIcon_,next_);raster(displayed_[band_],band_,y_,oldIcon_,previous_);
  // One LCD window costs 52 byte shifts plus GPIO/word-size setup. A bounded
  // same-color gap is cheaper than another window; never widen across scanlines.
  const unsigned gap=transaction_.layout==TileLayout::Footer?4:64;
  unsigned x=0;while(x<Width){if(known_[band_]&&!repairLine_&&next_[x]==previous_[x]){++x;continue;}const unsigned start=x++;unsigned end=x;while(x<Width){if(!known_[band_]||repairLine_||next_[x]!=previous_[x])end=++x;else if(x-end<gap)++x;else break;}x=end;if(!sink.write(start,y_,end-start,next_+start)){repairLine_=true;return false;}}
  repairLine_=false;if(++y_==lastRow(band_,printPage_)){displayed_[band_]=transaction_;known_[band_]=true;if(transactionErasing_)eraseMask_&=~(1u<<band_);active_=false;}return false;
}
}
