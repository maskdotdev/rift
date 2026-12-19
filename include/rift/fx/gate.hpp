#pragma once
#include <rift/fx/particles.hpp>

namespace rift::fx::detail {

struct Portal {
    int cx, cy, r, turn;
    XY polar(int angle, int radius) const {
        return {cx + round_px(cosine(angle) * float(radius)),
                cy + round_px(wave(angle) * float(radius))};
    }
};

inline Portal portal(int ms) {
    const float open =
        ms < 0 ? .12f + .31f * smooth(1 + float(ms) / 580) : .43f + .57f * ease(unit(float(ms) / 240));
    const float shut = smooth(unit(float(ms - 1190) / 565));
    const int r = round_px((open * (1 - shut)) * (43 + 2 * wave(ms)));
    return {0, -16 - round_px(37 * open * (1 - shut)) + round_px(2 * wave(ms / 2)), r, ms * 2 / 3};
}

// Draw differentially rotating streams, narrowing as they spiral into shadow.
template <int Sweep>
inline void stream(Tile& tile, Portal g, int start, int r0, int r1, int width, Ink c) {
    static_assert(Sweep > 0 && Sweep % 8 == 0);
    constexpr int taper_span = Sweep / 4;
    auto previous = g.polar(start, r0);
    if (width == 0) {
        for (int a = 8; a <= Sweep; a += 8) {
            const int r = r0 + (r1 - r0) * a / Sweep;
            const auto next = g.polar(start + a, r);
            if (a == 8) {
                tile.line(previous, next, c, 0, false);
            } else {
                tile.line_continue(previous, next, c, 0);
            }
            previous = next;
        }
        return;
    }
    int last_nib = -1;
    for (int a = 8; a <= Sweep; a += 8) {
        const int r = r0 + (r1 - r0) * a / Sweep;
        const auto next = g.polar(start + a, r);
        const int edge = a < Sweep - a ? a : Sweep - a;
        const int nib = width * (edge < taper_span ? edge : taper_span) / taper_span;
        if (nib <= last_nib) {
            tile.line_continue(previous, next, c, nib);
        } else {
            tile.line(previous, next, c, nib, false);
        }
        previous = next;
        last_nib = nib;
    }
}

inline void gate(Tile& tile, Writer& w, const Cue& cue, int ms) {
    const auto g = portal(ms);
    const auto p = cue.palette;
    const int r = g.r;
    const int t = g.turn + int(cue.seed & 1023u);
    const float open = float(r) / 45;
    w.glow(0, 0, 72, 18, p.mid, round_px(205 * open));
    w.stats.ground_end = w.size;
    w.glow(0, g.cy, 37 + 2 * r, 37 + 2 * r, p.mid, round_px(245 * open));
    if (r < 3) {
        const int k = std::max(0, 1820 - ms);
        tile.star(0, g.cy, k / 4, k / 5, bright, core);
        return;
    }
    seal(tile, g.turn, r + 4, shade);
    // Wide accretion arcs behind the mouth.
    for (int i = 0; i < 5; ++i) {
        const int a = t + i * 205;
        const int outer = r * (145 + roll(cue.seed, i, 52)) / 100;
        stream<352>(tile, g, a, outer, r, 1, shade);
        stream<296>(tile, g, a + 48, outer - 3, r, 0, bright);
        const auto q = g.polar(a, outer);
        tile.star(q.x, q.y, 3, 4, bright, core);
    }
    tile.disc(0, g.cy, r + 3, r + 3, shade);
    tile.disc(0, g.cy, r + 1, r + 1, pale);
    tile.disc(0, g.cy, r - 1, r - 1, mid);
    tile.disc(0, g.cy, r - 4, r - 4, rim);
    tile.disc(0, g.cy, r * 4 / 5, r * 4 / 5, deep);
    tile.disc(0, g.cy, r * 3 / 5, r * 3 / 5, abyss);
    for (int i = 0; i < 7; ++i) {
        const int a = i * 146 + t;
        const int end = (i % 2 ? 5 : 3) * r / 10;
        stream<456>(tile, g, a, r + 2, end, r / 13, shade);
        stream<336>(tile, g, a, r + 2, (end * 2 + r) / 3, r / 22, mid);
        stream<208>(tile, g, a, r + 1, (end + r * 2) / 3, 1, bright);
        stream<112>(tile, g, a + 20, r + 1, r - 3, 0, core);
        stream<352>(tile, g, a + 96, r * 2 / 3, r / 4, 0, rim);
    }
    for (int i = 0; i < 32; ++i) {
        const auto pt = g.polar(roll(cue.seed, i, 1024) + t / 3, (i * 17 % 55 + 10) * r / 100);
        tile.dot(pt.x, pt.y, i % 4 ? mid : pale);
    }
    // A second counter-rotating track of lozenges, in front of the spirals.
    if (r >= 21) {
        for (int i = 0; i < 12; ++i) {
            const int a = i * 1024 / 12 - g.turn / 2;
            const int outer = r * 5 / 4;
            const auto u = g.polar(a, outer + 3), v = g.polar(a, outer - 3);
            const auto l = g.polar(a - 8, outer), h = g.polar(a + 8, outer);
            tile.line(u, l, pale);
            tile.line(l, v, bright);
            tile.line(v, h, bright);
            tile.line(h, u, core);
            tile.arc(0, g.cy, outer, outer, a + 20, 44, mid);
        }
    }
    for (int i = 0; i < 3; ++i) {
        const auto pt = g.polar(t + i * 341, r);
        w.glow(pt.x, pt.y, 37, 37, p.bright, 142);
        tile.star(pt.x, pt.y, i ? 5 : 13, i ? 8 : 18, pale, core);
    }
    if (ms >= 0) {
        shock(tile, ms, 490, 79);
    }
    if (ms <= 270) {
        const int flash = ms < 0 ? 9 : 28 - ms / 10;
        tile.star(0, g.cy, flash, flash + 5, pale, core);
    }
}

inline void orbit(Writer& w, const Cue& cue, int ms) {
    const auto g = portal(ms);
    const int count = g.r < 3 ? 0 : std::min(98, 5 + g.r * 3);
    for (int i = 0; i < count; ++i) {
        const auto k = noise(cue.seed + uint32_t(31 * i));
        const int a = (roll(k, 0, 1024) + (ms + 580) * (1 + i % 2)) % 1024;
        const int r = g.r * (26 + (1024 - a) * 157 / 1024) / 100;
        const auto pt = g.polar(roll(k, 1, 1024) + a + g.turn, r);
        const int hot = 1 + round_px(wave(a / 2) * 247);
        spark(w, cue.palette, pt.x, pt.y, hot, i % 11 == 0 ? 2 : 1, 0, i % 9 == 0);
    }
}

} // namespace rift::fx::detail
