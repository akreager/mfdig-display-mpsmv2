#pragma once
// Immutable description of one screen. The renderer reads nothing else.
// Every view is zero-filled before it is built, so whole regions compare with memcmp.
#include "model.hpp"

namespace mfdig::panel {

enum class Ink : std::uint8_t { Ink, Secondary, Accent, Warning, Fault, Disabled };
enum class Body : std::uint8_t { Dashboard, Alert, List, Dialog, Splash };

struct HeaderView {
    char host[HostLen + 1];
    char clock[6];
    bool bolt;      // live undervoltage
    char power;     // main board power icon: 'e' on, 'g' off, 0 hidden
    bool showNet;
    Net net;
    bool dim;
};

struct StatusView {
    char title[48];
    Ink titleInk;
    char percent[6];
    bool bar;
    std::uint8_t barPercent;
    Ink barInk;
    char reason[ReasonLen + 24];
    Ink reasonInk;
    bool band;  // red fault band
};

struct JobRowView {
    bool notice;
    char text[ReasonLen + 24];  // notice or queue text
    Ink ink;
    bool job;
    char id[JobLen + 8];
    char elapsed[24], eta[24], tiles[28];
    bool dim;
};

constexpr unsigned ChartWidth = HistoryLength;  // one column per 5 s sample
constexpr std::uint8_t ChartHeight = 111;       // rows 249..360
constexpr std::uint8_t NoSample = 255;

struct TileView {
    char label[8];
    char value[24];
    std::uint8_t column[ChartWidth];  // height above the baseline, NoSample for a gap
    std::uint8_t clipped[(ChartWidth + 7) / 8];  // value outside the configured range
    bool above, below;                // any clipped sample above / below the range
    bool reference;
    std::uint8_t referenceHeight;
    char referenceLabel[8];
    bool fault, dim;
};

enum class RowKind : std::uint8_t { Info, Action, Submenu, Toggle };
struct RowView {
    char icon;       // icon glyph in the label column, 0 for none
    Ink iconInk;
    char label[MessageLen + 1];
    char value[JobLen + 24];
    Ink labelInk, valueInk;
    RowKind kind;
    bool focus;
};
constexpr unsigned VisibleRows = 5;
struct ListView {
    char title[40];
    char corner[64];  // notice or position, right of the title
    Ink cornerInk;
    RowView rows[VisibleRows];
    std::uint8_t count;
};

struct AlertView {
    char head[24];
    char title[48];
    char detail[FaultTextLen + 1];
    char job[FaultTextLen + 1];
    char instruction[ReasonLen + 24];
    Ink instructionInk;
    char counter[40];
};

struct DialogView {
    char title[40];
    char question[AskTextLen + 1];
    char line[AskLines][AskTextLen + 1];
    Ink lineInk[AskLines];
    char note[ReasonLen + 24];
    Ink noteInk;
};

// Boot splash: no header, no buttons. Identifies the running image.
struct SplashView {
    char title[24];
    char subtitle[40];
    char footer[80];
};

enum class ButtonStyle : std::uint8_t { Normal, Disabled, Stop };
struct ButtonView {
    char label[24];
    char icon;
    ButtonStyle style;
    bool focus;
};

struct View {
    HeaderView header;
    Body body;
    StatusView status;
    JobRowView job;
    TileView tiles[SeriesCount];
    ListView list;
    AlertView alert;
    DialogView dialog;
    SplashView splash;
    ButtonView buttons[3];
};
}  // namespace mfdig::panel
