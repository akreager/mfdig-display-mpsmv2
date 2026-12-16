#pragma once
#include "native_font.hpp"
#include <algorithm>

namespace mpsm_ui::native_text {
inline std::uint16_t blend(std::uint16_t bg,std::uint16_t fg,unsigned a){const unsigned r=(((bg>>11)&31)*(15-a)+((fg>>11)&31)*a+7)/15,g=(((bg>>5)&63)*(15-a)+((fg>>5)&63)*a+7)/15,b=((bg&31)*(15-a)+(fg&31)*a+7)/15;return std::uint16_t((r<<11)|(g<<5)|b);}
inline unsigned fontScale(NativeFont font,unsigned scale){return font==NativeFont::Heading?1:font==NativeFont::Number?5:scale;}
inline unsigned width(const char* value,NativeFont font,unsigned scale=2){scale=fontScale(font,scale);unsigned result=0;for(;*value;++value)result+=nativeGlyph(font,std::uint8_t(*value)).advance*scale;return result;}
inline void text(std::uint16_t* pixels,unsigned y,const char* value,int x,int baseline,NativeFont font,std::uint16_t foreground,std::uint16_t background,int right,unsigned scale=2,unsigned cell=0){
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
inline void centered(std::uint16_t* pixels,unsigned y,const char* value,int middle,int baseline,NativeFont font,std::uint16_t fg,std::uint16_t bg,int max,unsigned scale=2){const unsigned w=width(value,font,scale);text(pixels,y,value,middle-int(std::min(w,unsigned(max)))/2,baseline,font,fg,bg,middle+max/2,scale);}
} // namespace mpsm_ui::native_text
