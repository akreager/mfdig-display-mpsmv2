#include "render.hpp"

#include <algorithm>

namespace mfdig::panel {
namespace {
// Band rows: header, status, job row, trends or list body, buttons.
constexpr unsigned BandStart[6] = {0, 71, 154, 194, 381, Height};

// One-character strings for icons.
const char iconChars[] = "phsmblafiudocxwqrkeg";
const char* icon(char c) {
    for (const char* p = iconChars; *p; ++p)
        if (*p == c) return p;
    return nullptr;
}

class Builder {
public:
    explicit Builder(Layout& l) : l_(l) {
        l_.count = 0;
        l_.overflow = false;
    }
    Item* add(ItemKind kind, int x0, int y0, int x1, int y1, std::uint16_t c) {
        if (l_.count == MaxItems) {
            l_.overflow = true;
            return nullptr;
        }
        Item& it = l_.item[l_.count++];
        it = Item{};
        it.kind = kind;
        it.x0 = std::int16_t(x0);
        it.y0 = std::int16_t(y0);
        it.x1 = std::int16_t(x1);
        it.y1 = std::int16_t(y1);
        it.color = c;
        return &it;
    }
    void fill(int x0, int y0, int x1, int y1, std::uint16_t c) { add(ItemKind::Fill, x0, y0, x1, y1, c); }
    void frame(int x0, int y0, int x1, int y1, std::uint16_t c, int thickness) {
        if (Item* it = add(ItemKind::Frame, x0, y0, x1, y1, c)) it->extra = std::uint8_t(thickness);
    }
    // Text at x (left edge) on baseline, already fitted.
    int text(const char* s, const Fit& f, Face face, int x, int baseline, std::uint16_t c) {
        if (!s || (!f.head && !f.tail && !f.cut)) return x;
        const int fi = int(face);
        if (Item* it = add(ItemKind::Text, x, baseline - FaceAscent[fi], x + f.width, baseline + FaceDescent[fi] + 1, c)) {
            it->s = s;
            it->fit = f;
            it->face = face;
            it->baseline = std::int16_t(baseline);
        }
        return x + f.width;
    }
    int left(const char* s, Face face, int x, int baseline, int width, std::uint16_t c, bool middle = false) {
        return text(s, middle ? fitMiddle(s, face, width) : fitEnd(s, face, width), face, x, baseline, c);
    }
    // Right-aligned at right; returns the left edge.
    int right(const char* s, Face face, int right, int baseline, int width, std::uint16_t c) {
        const Fit f = fitEnd(s, face, width);
        text(s, f, face, right - f.width, baseline, c);
        return right - f.width;
    }
    void glyphIcon(char c, int x, int top, std::uint16_t colour) {
        const char* s = icon(c);
        if (!s) return;
        Fit f;
        f.head = 1;
        const Glyph g = glyph(Face::Icon, static_cast<unsigned char>(c));
        f.width = std::int16_t(g.x + g.width);  // the inked extent, not the advance
        text(s, f, Face::Icon, x, top + FaceCap[int(Face::Icon)], colour);
    }

private:
    Layout& l_;
};

std::uint16_t dimmed(std::uint16_t c, bool dim) { return dim ? color::Disabled : c; }

char netIcon(Net n) {
    switch (n) {
        case Net::Server: return 'c';
        case Net::Lan: return 'w';
        case Net::Off: return 'x';
        default: return 'q';
    }
}
std::uint16_t netColor(Net n) {
    switch (n) {
        case Net::Server: return color::Ink;
        case Net::Lan: return color::Warning;
        case Net::Off: return color::Fault;
        default: return color::Secondary;
    }
}

void header(Builder& b, const HeaderView& h) {
    b.add(ItemKind::Logo, 26, 21, 57, 52, color::Accent);
    int right = 827;
    if (h.showNet) {
        b.glyphIcon(netIcon(h.net), right - 28, 24, netColor(h.net));
        right -= 28 + 12;
    }
    if (h.power) {
        b.glyphIcon(h.power, right - 28, 24, h.power == 'e' ? color::Ink : color::Warning);
        right -= 28 + 12;
    }
    if (h.bolt) {
        b.glyphIcon('b', right - 28, 24, color::Warning);
        right -= 28 + 8;
    }
    if (h.clock[0]) right = b.right(h.clock, Face::R22, right, 46, 120, color::Secondary) - 16;
    b.left(h.host, Face::B28, 72, 46, right - 72, h.dim ? color::Secondary : color::Ink);
    b.fill(26, 64, 828, 65, color::Outline);
}

void status(Builder& b, const StatusView& s) {
    const int left = s.band ? 38 : 26, right = s.band ? 815 : 827;
    if (s.band) b.fill(26, 73, 828, 151, color::FaultBand);
    const std::uint16_t titleColor = inkColor(s.titleInk);
    int percentWidth = s.percent[0] && !s.band ? textWidth(s.percent, Face::B40) : 0;
    int available = right - left - (percentWidth ? percentWidth + 24 : 0);
    const int full = textWidth(s.title, Face::B40);
    if (full <= available) {
        b.left(s.title, Face::B40, left, 112, available, titleColor);
    } else if (!percentWidth && full <= right - left) {
        b.left(s.title, Face::B40, left, 112, right - left, titleColor);
    } else {
        b.left(s.title, Face::B28, left, 108, available, titleColor);
    }
    if (percentWidth) b.right(s.percent, Face::B40, right, 112, percentWidth, color::Ink);
    if (s.bar) {
        const int width = right - left;
        const int filled = width * (s.barPercent > 100 ? 100 : s.barPercent) / 100;
        b.fill(left, 124, right, 140, color::Outline);
        if (filled) b.fill(left, 124, left + filled, 140, inkColor(s.barInk));
    } else if (s.reason[0]) {
        b.left(s.reason, Face::R22, left, 142, right - left, inkColor(s.reasonInk));
    }
}

void jobRow(Builder& b, const JobRowView& j) {
    constexpr int baseline = 178, gap = 24;
    if (!j.job) {
        b.left(j.text, Face::R22, 26, baseline, 801, dimmed(inkColor(j.ink), j.dim));
        return;
    }
    // Columns sit at the design positions and move left only to make room;
    // the identifier gives way first (its full form is under Menu > Job).
    const std::uint16_t secondary = dimmed(color::Secondary, j.dim);
    const int tilesX = 827 - textWidth(j.tiles, Face::R22);
    int edge = tilesX - gap;
    int etaX = edge;
    if (j.eta[0]) {
        etaX = std::min(470, edge - textWidth(j.eta, Face::R22));
        edge = etaX - gap;
    }
    const int elapsedX = std::min(265, edge - textWidth(j.elapsed, Face::R22));
    b.left(j.id, Face::R22, 26, baseline, elapsedX - gap - 26, dimmed(color::Ink, j.dim), true);
    b.left(j.elapsed, Face::R22, elapsedX, baseline, 801, secondary);
    if (j.eta[0]) b.left(j.eta, Face::R22, etaX, baseline, 801, secondary);
    b.left(j.tiles, Face::R22, tilesX, baseline, 801, secondary);
}

void tiles(Builder& b, const View& v) {
    for (unsigned i = 0; i < SeriesCount; ++i) {
        const TileView& t = v.tiles[i];
        const int x0 = 26 + int(i) * 203, x1 = x0 + 193;
        b.fill(x0, 197, x1, 374, color::Tile);
        const int labelEnd = b.left(t.label, Face::R18, x0 + 12, 227, 60, dimmed(color::Secondary, t.dim));
        const int room = x1 - 12 - labelEnd - 8;
        const Face valueFace = textWidth(t.value, Face::B21) <= room ? Face::B21 : Face::R18;
        b.right(t.value, valueFace, x1 - 12, 227, room, dimmed(t.fault && i == Box ? color::Fault : color::Ink, t.dim));
        b.fill(x0 + 6, 240, x1 - 6, 241, color::Grid);
        if (Item* chart = b.add(ItemKind::Chart, x0 + 6, 244, x0 + 6 + int(ChartWidth), 366, 0)) chart->extra = std::uint8_t(i);
        if (t.reference) {
            // The label sits on a patch of tile colour so the trend never hides it.
            const int y = 360 - t.referenceHeight;
            const int w = textWidth(t.referenceLabel, Face::R18);
            b.fill(x0 + 6, y - 9, x0 + 14 + w, y + 9, color::Tile);
            b.left(t.referenceLabel, Face::R18, x0 + 10, y + 6, 40, dimmed(color::Warning, t.dim));
        }
    }
}

void listBody(Builder& b, const ListView& l) {
    const int titleEnd = b.left(l.title, Face::B28, 26, 108, 520, color::Ink);
    if (l.corner[0]) b.right(l.corner, Face::R18, 827, 106, 827 - titleEnd - 24, inkColor(l.cornerInk));
    for (unsigned k = 0; k < l.count; ++k) {
        const RowView& r = l.rows[k];
        const int y0 = 122 + int(k) * 51, y1 = y0 + 48;
        if (r.focus) {
            b.fill(26, y0, 828, y1, color::Focus);
            b.frame(26, y0, 828, y1, color::Accent, 2);
        } else if (k + 1 < l.count && !l.rows[k + 1].focus) {
            b.fill(38, y1 + 1, 816, y1 + 2, color::Tile);
        }
        int x = 40;
        if (r.icon) {
            b.glyphIcon(r.icon, x, y0 + 10, inkColor(r.iconInk));
            x += 36;
        }
        int right = 815;
        if (r.kind == RowKind::Submenu) {
            b.glyphIcon('r', 815 - 24, y0 + 10, color::Secondary);
            right = 815 - 32;
        }
        const int available = right - x;
        const int lw = textWidth(r.label, Face::R22), vw = textWidth(r.value, Face::R22);
        Fit lf, vf;
        if (!r.value[0] || lw + 16 + vw <= available) {
            lf = fitEnd(r.label, Face::R22, available);
            vf = fitEnd(r.value, Face::R22, available - lf.width - 16);
        } else {
            int labelMax = available - vw - 16;
            if (labelMax < available / 3) labelMax = available / 3;
            lf = fitEnd(r.label, Face::R22, labelMax);
            vf = fitMiddle(r.value, Face::R22, available - lf.width - 16);
        }
        b.text(r.label, lf, Face::R22, x, y0 + 32, inkColor(r.labelInk));
        b.text(r.value, vf, Face::R22, right - vf.width, y0 + 32, inkColor(r.valueInk));
    }
}

void alertBody(Builder& b, const AlertView& a) {
    b.fill(26, 82, 828, 370, color::FaultBand);
    b.frame(26, 82, 828, 370, color::Fault, 2);
    const int headEnd = b.left(a.head, Face::B21, 48, 132, 300, color::Fault);
    if (a.counter[0]) b.right(a.counter, Face::R18, 805, 132, 805 - headEnd - 24, color::Secondary);
    if (textWidth(a.title, Face::B40) <= 757) b.left(a.title, Face::B40, 48, 195, 757, color::Ink);
    else b.left(a.title, Face::B28, 48, 190, 757, color::Ink);
    b.left(a.detail, Face::R22, 48, 247, 757, color::Ink);
    b.left(a.job, Face::R22, 48, 295, 757, color::Secondary);
    b.left(a.instruction, Face::B21, 48, 342, 757, inkColor(a.instructionInk));
}

void dialogBody(Builder& b, const DialogView& d) {
    b.left(d.title, Face::B28, 26, 108, 801, color::Ink);
    b.left(d.question, Face::B28, 26, 162, 801, color::Ink);
    int y = 210;
    for (unsigned i = 0; i < AskLines; ++i) {
        if (!d.line[i][0]) continue;
        if (i && d.lineInk[i] == Ink::Warning && d.lineInk[i - 1] != Ink::Warning) y += 21;
        b.left(d.line[i], Face::R22, 26, y, 801, inkColor(d.lineInk[i]));
        y += 37;
    }
    if (d.note[0]) b.left(d.note, Face::R22, 26, 374, 801, inkColor(d.noteInk));
}

// Large mark, name and the identity of the running image, centred in the safe area.
void splash(Builder& b, const SplashView& s) {
    constexpr int cell = 40, size = 3 * cell + 2 * (cell / 4), centre = (int(SafeLeft) + int(SafeRight)) / 2;
    if (Item* it = b.add(ItemKind::Logo, centre - size / 2, 92, centre - size / 2 + size, 92 + size, color::Accent))
        it->extra = cell;
    const auto centred = [&](const char* text, Face face, int baseline, std::uint16_t c) {
        const Fit f = fitEnd(text, face, int(SafeRight - SafeLeft));
        b.text(text, f, face, centre - f.width / 2, baseline, c);
    };
    centred(s.title, Face::B40, 306, color::Ink);
    centred(s.subtitle, Face::R22, 346, color::Secondary);
    b.fill(centre - 60, 372, centre + 60, 375, color::Accent);
    centred(s.footer, Face::R18, 446, color::Secondary);
}

void buttons(Builder& b, const ButtonView* buttons) {
    for (unsigned i = 0; i < 3; ++i) {
        const ButtonView& k = buttons[i];
        const int x0 = 26 + int(i) * 271, x1 = x0 + 260;
        if (k.focus) {
            b.fill(x0, 388, x1, 458, color::Focus);
            b.frame(x0, 388, x1, 458, color::Accent, 2);
        } else {
            b.frame(x0, 388, x1, 458, color::Outline, 2);
        }
        const std::uint16_t c = k.style == ButtonStyle::Stop       ? color::Fault
                                : k.style == ButtonStyle::Disabled ? color::Disabled
                                                                   : color::Ink;
        const int iconSpace = k.icon ? 36 : 0;
        const Fit f = fitEnd(k.label, Face::B28, 260 - 24 - iconSpace);
        const int start = (x0 + x1) / 2 - (iconSpace + f.width) / 2;
        if (k.icon) b.glyphIcon(k.icon, start, 409, k.icon == 's' ? color::Fault : c);
        b.text(k.label, f, Face::B28, start + iconSpace, 433, c);
    }
}

// Three by three squares, the top-right one in ink. extra is the square size (0: header size).
void drawLogo(const Item& it, unsigned y, std::uint16_t* row) {
    const int cell = it.extra ? it.extra : 9, pitch = cell + cell / 4;
    const int dy = int(y) - it.y0;
    if (dy % pitch >= cell) return;
    const int r = dy / pitch;
    for (int c = 0; c < 3; ++c) {
        const std::uint16_t colour = r == 0 && c == 2 ? color::Ink : it.color;
        for (int x = 0; x < cell; ++x) row[it.x0 + c * pitch + x] = colour;
    }
}

void drawChart(const TileView& t, const Item& it, unsigned y, std::uint16_t* row) {
    constexpr int base = 360;
    const int yy = int(y);
    const std::uint16_t line = t.dim ? color::DimLine : t.fault ? color::Fault : color::Accent;
    const std::uint16_t fill = t.dim ? color::DimFill : t.fault ? color::FaultFill : color::Fill;
    const bool grid = yy == 286 || yy == 323 || yy == base;
    const int refY = t.reference ? base - t.referenceHeight : -1000;
    int previousTop = -1;
    for (unsigned c = 0; c < ChartWidth; ++c) {
        std::uint16_t* p = row + it.x0 + int(c);
        const std::uint8_t h = t.column[c];
        if (grid) *p = color::Grid;
        if (h == NoSample) {
            previousTop = -1;
            if (yy == refY && c >= 36 && (c / 6) % 2 == 0) *p = t.dim ? color::Disabled : color::Warning;
            continue;
        }
        const int top = base - h;
        if (yy > top && yy <= base) *p = grid ? color::GridOverFill : fill;
        if (yy == refY && c >= 36 && (c / 6) % 2 == 0) *p = t.dim ? color::Disabled : color::Warning;
        // Two-pixel line joined to the previous sample.
        int a = top - 1, z = top;
        if (previousTop >= 0) {
            if (previousTop < a) a = previousTop - 1;
            if (previousTop > z) z = previousTop;
        }
        const bool clipped = t.clipped[c / 8] & (1u << (c % 8));
        if (yy >= a && yy <= z) *p = clipped ? color::Warning : line;
        previousTop = top;
    }
    // End marker at the newest sample.
    const std::uint8_t last = t.column[ChartWidth - 1];
    if (last != NoSample) {
        const int cy = base - last, dy = yy - cy;
        if (dy >= -3 && dy <= 3) {
            const int half = dy == -3 || dy == 3 ? 1 : dy == -2 || dy == 2 ? 2 : 3;
            for (int x = -half; x <= half; ++x) {
                const int px = it.x0 + int(ChartWidth) - 1 + x;
                if (px < it.x1 + 3) row[px] = color::Ink;
            }
        }
    }
}
}  // namespace

std::uint16_t inkColor(Ink ink) {
    switch (ink) {
        case Ink::Secondary: return color::Secondary;
        case Ink::Accent: return color::Accent;
        case Ink::Warning: return color::Warning;
        case Ink::Fault: return color::Fault;
        case Ink::Disabled: return color::Disabled;
        default: return color::Ink;
    }
}

void layout(const View& v, Layout& out) {
    Builder b(out);
    if (v.body == Body::Splash) {
        splash(b, v.splash);
        return;
    }
    header(b, v.header);
    switch (v.body) {
        case Body::Dashboard:
            status(b, v.status);
            jobRow(b, v.job);
            tiles(b, v);
            break;
        case Body::List: listBody(b, v.list); break;
        case Body::Alert: alertBody(b, v.alert); break;
        case Body::Dialog: dialogBody(b, v.dialog); break;
        case Body::Splash: break;
    }
    buttons(b, v.buttons);
}

void raster(const View& v, const Layout& l, unsigned y, std::uint16_t* row) {
    for (unsigned x = 0; x < Width; ++x) row[x] = color::Background;
    const int yy = int(y);
    for (unsigned i = 0; i < l.count; ++i) {
        const Item& it = l.item[i];
        if (yy < it.y0 || yy >= it.y1) continue;
        switch (it.kind) {
            case ItemKind::Fill:
                for (int x = it.x0; x < it.x1; ++x) row[x] = it.color;
                break;
            case ItemKind::Frame:
                if (yy < it.y0 + it.extra || yy >= it.y1 - it.extra) {
                    for (int x = it.x0; x < it.x1; ++x) row[x] = it.color;
                } else {
                    for (int k = 0; k < it.extra; ++k) row[it.x0 + k] = row[it.x1 - 1 - k] = it.color;
                }
                break;
            case ItemKind::Text:
                drawFit(row, yy, it.s, it.fit, it.x0, it.baseline, it.face, it.color, int(SafeLeft), int(SafeRight));
                break;
            case ItemKind::Chart: drawChart(v.tiles[it.extra], it, y, row); break;
            case ItemKind::Logo: drawLogo(it, y, row); break;
        }
    }
}

bool Renderer::paint(Sink& sink, const View& desired) {
    if (!active_) {
        if (initialized_ && !std::memcmp(&previous_, &desired, sizeof(View))) return true;
        std::memcpy(&target_, &desired, sizeof(View));
        layout(target_, after_);
        for (bool& b : band_) b = true;
        if (initialized_) {
            layout(previous_, before_);
            band_[0] = std::memcmp(&previous_.header, &target_.header, sizeof(HeaderView)) != 0;
            const bool sameBody = previous_.body == target_.body;
            if (sameBody && target_.body == Body::Dashboard) {
                band_[1] = std::memcmp(&previous_.status, &target_.status, sizeof(StatusView)) != 0;
                band_[2] = std::memcmp(&previous_.job, &target_.job, sizeof(JobRowView)) != 0;
                band_[3] = std::memcmp(previous_.tiles, target_.tiles, sizeof(target_.tiles)) != 0;
            } else if (sameBody) {
                const bool same = target_.body == Body::List    ? !std::memcmp(&previous_.list, &target_.list, sizeof(ListView))
                                  : target_.body == Body::Alert ? !std::memcmp(&previous_.alert, &target_.alert, sizeof(AlertView))
                                                                : !std::memcmp(&previous_.dialog, &target_.dialog, sizeof(DialogView));
                band_[1] = band_[2] = band_[3] = !same;
            }
            band_[4] = std::memcmp(previous_.buttons, target_.buttons, sizeof(target_.buttons)) != 0;
            // The splash spans every band.
            if (previous_.body == Body::Splash || target_.body == Body::Splash)
                for (bool& b : band_) b = previous_.body != target_.body || std::memcmp(&previous_.splash, &target_.splash, sizeof(SplashView)) != 0;
        }
        y_ = 0;
        active_ = true;
    }
    // Skip unchanged bands without composing them.
    for (unsigned b = 0; b < 5 && y_ < Height; ++b)
        if (y_ >= BandStart[b] && y_ < BandStart[b + 1] && !band_[b]) y_ = std::uint16_t(BandStart[b + 1]);
    if (y_ < Height) {
        raster(target_, after_, y_, row_);
        unsigned left = 0, end = Width;
        if (initialized_) {
            raster(previous_, before_, y_, old_);
            while (left < end && row_[left] == old_[left]) ++left;
            while (end > left && row_[end - 1] == old_[end - 1]) --end;
        }
        if (end > left && !sink.write(left, y_, end - left, row_ + left)) return false;
        ++y_;
    }
    if (y_ < Height) return false;
    std::memcpy(&previous_, &target_, sizeof(View));
    initialized_ = true;
    active_ = false;
    return !std::memcmp(&previous_, &desired, sizeof(View));
}
}  // namespace mfdig::panel
