#pragma once
#include <rift/fx/particles.hpp>

namespace rift::fx::detail {

// Iterative midpoint displacement. The endpoints survive every refinement.
// A branch borrows an actual knot of its parent, never an approximate offset.
template <size_t N> inline auto bolt(XY from, XY to, uint32_t seed, int jitter) {
    static_assert(N >= 2 && (N & (N - 1)) == 0);
    std::array<XY, N + 1> path{};
    path.front() = from;
    path.back() = to;
    for (size_t gap = N; gap >= 2; gap /= 2) {
        for (size_t i = gap / 2; i < N; i += gap) {
            const auto a = path[i - gap / 2], b = path[i + gap / 2];
            const int r = roll(seed, int(i), jitter * 2 + 1) - jitter;
            const int len = std::max(1, std::max(std::abs(b.x - a.x), std::abs(b.y - a.y)));
            path[i] = {(a.x + b.x) / 2 + (b.y - a.y) * r / len,
                       (a.y + b.y) / 2 - (b.x - a.x) * r / len};
        }
        jitter = std::max(1, jitter * 5 / 8);
    }
    return path;
}
template <size_t N>
inline void strike(Tile& tile, const std::array<XY, N>& path, size_t start, size_t end, Ink ink,
                   int radius = 0) {
    if (start >= end) {
        return;
    }
    tile.line(path[start], path[start + 1], ink, radius, false);
    for (size_t i = start + 2; i <= end; ++i) {
        tile.line_continue(path[i - 1], path[i], ink, radius);
    }
}

inline void storm(Tile& tile, Writer& w, const Cue& cue, int ms) {
    const auto p = cue.palette;
    const XY from{std::clamp(int(cue.source_x), -95, 95), std::clamp(int(cue.source_y), -140, -14)};
    const float cooling = unit(1 - float(ms - 180) / 734);
    const float power = ms < 0 ? .5f * (1 + float(ms) / 480) : cooling;
    w.glow(0, 0, 108, 25, p.mid, round_px(238 * power));
    w.glow(0, -18, 84, 77, p.shade, round_px(184 * power));
    w.stats.ground_end = w.size;
    if (ms < 0) {
        const int r = 48 - round_px(27 * smooth(power * 2));
        seal(tile, -ms, r, bright);
        for (int i = 0; i < 3; ++i) {
            const int a = ms * 2 + i * 342;
            const XY tip{round_px(float(r) * cosine(a)), round_px(float(r) * wave(a) * .2f)};
            const auto leg = bolt<8>(tip, {0, -10 - round_px(power * 47)}, cue.seed + uint32_t(i), 5);
            strike(tile, leg, 0, 8, i ? bright : pale);
        }
        tile.star(0, -10 - round_px(power * 47), 8, 11, bright, core);
    }
    if (ms >= -235 && ms < 590) {
        const int beat = ms < 146 ? 0 : ms < 230 ? 1 : 2;
        const auto seed = noise(cue.seed + uint32_t(beat));
        auto main = bolt<32>(from, {0, -3}, seed, 19);
        // Two asymmetric switchbacks distinguish the trunk from its fine
        // branches. Keep both endpoints locked, even for a short HUD bolt.
        const int side_bias = (seed & 1u) ? 1 : -1;
        const int scale = std::min(140, -from.y);
        for (int i = 1; i < 32; ++i) {
            const int bend = i <= 10  ? 2 * i
                             : i < 14 ? 20 - (i - 10) * 10
                             : i < 23 ? -20 + (i - 14) * 4
                             : i < 26 ? 16 - (i - 23) * 8
                                      : -8 + (i - 26) * 8 / 6;
            main[size_t(i)].x += scale * bend * side_bias / 140;
        }
        const size_t head = ms < 0 ? size_t(27 * (235 + ms) / 235) : 32;
        const size_t tail = ms > 350 ? size_t((ms - 350) * 32 / 240) : 0;
        const int hot = ms < 0 ? 0 : ms < 86 ? 4 : ms < 182 ? 3 : ms < 320 ? 2 : 1;
        for (int i = 0; i < 10; ++i) {
            const size_t n = size_t(2 + i * 3);
            if (n > head || n < tail) {
                continue;
            }
            const auto root = main[n];
            const uint32_t fork = noise(seed + uint32_t(31 * i));
            const int side = i % 2 ? 1 : -1;
            const XY tip{root.x + side * (20 + roll(fork, 2, 50)),
                         std::min(4, root.y + 20 + roll(fork, 3, 55))};
            const auto arm = bolt<16>(root, tip, fork, 13);
            const size_t reach = ms < 0 ? std::min<size_t>(10, (head - n) * 2)
                                        : size_t(std::clamp(16 - (ms - 205) / 20, 0, 16));
            if (hot > 1 && i % 3 != 1) {
                const XY twig_tip{arm[7].x + side * (9 + roll(fork, 7, 22)),
                                  std::min(4, arm[7].y + 13 + roll(fork, 8, 26))};
                const auto twig = bolt<8>(arm[7], twig_tip, fork + 51, 6);
                if (reach > 7) {
                    strike(tile, twig, 0, reach / 2, bright);
                }
                strike(tile, arm, 0, reach, shade, 1);
                strike(tile, arm, 0, reach * 3 / 4, mid, 1);
                w.glow(arm[6].x, arm[6].y, 33, 32, p.mid, hot * 21);
            }
            strike(tile, arm, 0, reach, hot > 1 ? bright : mid);
            strike(tile, arm, 0, reach / 2, hot > 1 ? core : pale);
        }
        for (size_t i = tail; i <= head; i += 3) {
            w.glow(main[i].x, main[i].y, 33, 38, p.mid, 62 + hot * 35);
        }
        if (hot > 1) {
            strike(tile, main, tail, head, shade, hot + 2);
            strike(tile, main, tail, head, mid, hot + 1);
        }
        strike(tile, main, tail, head, hot ? bright : mid, hot);
        strike(tile, main, tail, head, hot ? core : pale, std::max(0, hot - 2));
        if (hot > 1) {
            tile.star(main[13].x, main[13].y, 7 + hot * 2, 7 + hot * 2, pale, core);
            tile.star(from.x, from.y, 13, 7, pale, core);
        }
        if (ms < 0) {
            tile.star(main[head].x, main[head].y, 6, 8, bright, core);
        }
    }
    if (ms < 0) {
        return;
    }
    shock(tile, ms, 465, 87);
    for (int i = 0; i < 8; ++i) {
        const int life = 478 + roll(cue.seed, i, 480);
        if (ms >= life) {
            continue;
        }
        const float t = float(ms) / float(life);
        const int r = round_px((32.f + float(roll(cue.seed, i + 9, 57))) * ease(unit(t * 3)));
        const int angle = i * 128 + 52;
        const XY tip{round_px(float(r) * cosine(angle)), round_px(.2f * float(r) * wave(angle))};
        const auto path = bolt<16>({0, -2}, tip, cue.seed + uint32_t(i + ms / 94 * 15), 7);
        const size_t tail = size_t(16 * t * t);
        strike(tile, path, tail, 16, t < .5f ? bright : mid, t < .17f ? 1 : 0);
        if (t < .6f) {
            strike(tile, path, tail, 14, core);
            w.glow(tip.x, tip.y, 18, 10, p.bright, 121);
        }
    }
    if (ms < 400) {
        const float surge = 1 - float(ms) / 400;
        w.glow(0, -6, 93, 75, p.bright, round_px(222 * surge));
        tile.disc(0, -5, round_px(21 * surge), round_px(8 * surge), pale);
        if (ms < 138) {
            burst(tile, cue.seed + 765, .8f * (1 - float(ms) / 138), -5);
        }
        tile.star(0, -7, round_px(44 * surge), round_px(32 * surge), bright, core);
    }
}

} // namespace rift::fx::detail
