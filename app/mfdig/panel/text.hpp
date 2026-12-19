#pragma once
// Measuring, fitting and scanline drawing for the generated panel font.
// Fitting never copies: a Fit keeps the head and tail lengths of the source.
#include "font.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace mfdig::panel {

constexpr unsigned char Ellipsis = 0x85;

inline int advance(Face face, unsigned char c) { return glyph(face, c).advance; }

inline int textWidth(const char* s, Face face, std::size_t n = ~std::size_t(0)) {
    int w = 0;
    for (std::size_t i = 0; s && i < n && s[i]; ++i) w += advance(face, static_cast<unsigned char>(s[i]));
    return w;
}

struct Fit {
    std::uint8_t head = 0, tail = 0;  // characters kept from the start and the end
    bool cut = false;                 // an ellipsis joins head and tail
    std::int16_t width = 0;
};

inline Fit fitEnd(const char* s, Face face, int width) {
    Fit f;
    const std::size_t len = std::strlen(s);
    const int total = textWidth(s, face);
    if (total <= width) {
        f.head = std::uint8_t(len);
        f.width = std::int16_t(total);
        return f;
    }
    const int e = advance(face, Ellipsis);
    int w = 0;
    std::size_t n = 0;
    while (n < len && w + advance(face, static_cast<unsigned char>(s[n])) + e <= width)
        w += advance(face, static_cast<unsigned char>(s[n++]));
    f.head = std::uint8_t(n);
    f.cut = true;
    f.width = std::int16_t(w + e);
    return f;
}

// Keep both ends of an identifier: "Job scan-20" ... "18-0042".
inline Fit fitMiddle(const char* s, Face face, int width) {
    Fit f = fitEnd(s, face, width);
    if (!f.cut) return f;
    const std::size_t len = std::strlen(s);
    int w = advance(face, Ellipsis);
    std::size_t head = 0, tail = 0;
    while (head + tail < len) {
        const bool front = head <= tail;
        const unsigned char c = static_cast<unsigned char>(front ? s[head] : s[len - 1 - tail]);
        const int a = advance(face, c);
        if (w + a > width) break;
        w += a;
        if (front) ++head;
        else ++tail;
    }
    f.head = std::uint8_t(head);
    f.tail = std::uint8_t(tail);
    f.cut = true;
    f.width = std::int16_t(w);
    return f;
}

inline std::uint16_t blend(std::uint16_t bg, std::uint16_t fg, unsigned a, unsigned scale) {
    const unsigned r = (((bg >> 11) & 31) * (scale - a) + ((fg >> 11) & 31) * a + scale / 2) / scale;
    const unsigned g = (((bg >> 5) & 63) * (scale - a) + ((fg >> 5) & 63) * a + scale / 2) / scale;
    const unsigned b = ((bg & 31) * (scale - a) + (fg & 31) * a + scale / 2) / scale;
    return std::uint16_t((r << 11) | (g << 5) | b);
}

// Draw n characters on scanline y; coverage blends over the pixels already there.
inline int drawRun(std::uint16_t* row, int y, const char* s, std::size_t n, int x, int baseline, Face face,
                   std::uint16_t fg, int left, int right) {
    for (std::size_t k = 0; k < n && s[k]; ++k) {
        const Glyph g = glyph(face, static_cast<unsigned char>(s[k]));
        const int top = baseline + g.y;
        if (g.width && y >= top && y < top + g.height && x < right) {
            const unsigned stride = (g.width + 3u) / 4u;
            const std::uint32_t rowOffset = g.offset + std::uint32_t(y - top) * stride;
            const int gx = x + g.x;
            for (unsigned i = 0; i < g.width; i += 4) {
                const std::uint8_t packed = bitmapByte(rowOffset + i / 4);
                if (!packed) continue;
                for (unsigned part = 0; part < 4 && i + part < g.width; ++part) {
                    const unsigned c = (packed >> (6 - 2 * part)) & 3u;
                    const int px = gx + int(i + part);
                    if (c && px >= left && px < right) row[px] = c == 3 ? fg : blend(row[px], fg, c, 3);
                }
            }
        }
        x += g.advance;
    }
    return x;
}

inline void drawFit(std::uint16_t* row, int y, const char* s, const Fit& f, int x, int baseline, Face face,
                    std::uint16_t fg, int left, int right) {
    static const char ellipsis[2] = {char(Ellipsis), 0};
    x = drawRun(row, y, s, f.head, x, baseline, face, fg, left, right);
    if (f.cut) x = drawRun(row, y, ellipsis, 1, x, baseline, face, fg, left, right);
    if (f.tail) drawRun(row, y, s + std::strlen(s) - f.tail, f.tail, x, baseline, face, fg, left, right);
}
}  // namespace mfdig::panel
