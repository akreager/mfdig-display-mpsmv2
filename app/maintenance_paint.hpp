#pragma once
#include "painter.hpp"
#include <cstdio>
#include <cstring>

namespace mpsm_app {
// No periodic repaint: one changed row per call, retry failed I/O, never queue
// old progress. Separate cache from normal UI so neither hides the other's rows.
class MaintenancePaint {
 public:
  static constexpr unsigned Rows = 15;
  struct View {
    char text[Rows][71]{};
    mpsm_ui::RowStyle style[Rows]{};
    void set(unsigned row,const char* value,mpsm_ui::RowStyle s=mpsm_ui::RowStyle::Normal) {
      if(row>=Rows)return;
      std::snprintf(text[row],sizeof(text[row]),"%s",value?value:"");style[row]=s;
    }
  };
  void reset(){valid_=0;next_=0;}
  bool paint(mpsm_ui::Painter& painter,const View& view) {
    for(unsigned n=0;n<Rows;++n) {
      const unsigned row=(next_+n)%Rows;
      if((valid_&(1u<<row)) && style_[row]==view.style[row] && !std::strcmp(text_[row],view.text[row]))continue;
      if(!painter.row(row,view.text[row],view.style[row]))return false;
      std::memcpy(text_[row],view.text[row],sizeof(text_[row]));style_[row]=view.style[row];
      valid_|=1u<<row;next_=(row+1)%Rows;return false;
    }
    return true;
  }
 private:
  char text_[Rows][71]{};
  mpsm_ui::RowStyle style_[Rows]{};
  unsigned valid_=0,next_=0;
};
}
