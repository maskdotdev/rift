#pragma once
#include <rift/fx/ink.hpp>

namespace rift::fx::detail {

inline void spark(Writer& w, Palette p, int x, int y, int heat, int radius, int trail, bool halo) {
    const int halo_alpha = halo ? heat * 2 / 3 : 0;
    const int trail_alpha = trail ? heat * 3 / 4 : 0;
    const size_t cost =
        1u + unsigned(halo_alpha != 0) + unsigned(trail_alpha != 0) + unsigned(radius > 1);
    if (!w.admit(cost)) {
        return;
    }
    if (halo_alpha) {
        w.glow(x, y, 7 + radius, 7 + radius, p.mid, halo_alpha);
    }
    if (trail_alpha) {
        w.rect(x, y + std::min(0, trail), 1, std::abs(trail) + 1, p.mid, trail_alpha);
    }
    if (radius > 1) {
        w.rect(x - 1, y, 3, 1, p.bright, heat);
    }
    w.rect(x, y - radius + 1, 1, 2 * radius - 1,
           heat > 212   ? p.core
           : heat > 150 ? p.pale
           : heat > 90  ? p.bright
                        : p.mid,
           heat);
}

// 2400 ms closed orbits with per-particle speed, draft and gust. Paint the
// same prefix at every budget. Even UINT32_MAX requested particles cost at
// most min(particle_limit, caller's budget, mark capacity) iterations.
inline void embers(Writer& w, const Cue& cue) {
    const uint32_t count = std::min({cue.count, w.limit, uint32_t(w.out.size())});
    w.stats.dropped = cue.count - count;
    const auto t = cue.age_ms % 2400u;
    for (uint32_t i = 0; i < count; ++i) {
        if (w.size == w.out.size() || w.stats.particles == w.limit) {
            w.stats.dropped += count - i;
            break;
        }
        const auto a = noise(cue.seed, i), b = noise(a + 17);
        const auto u = int((a % 2400 + t * (1 + (b & 1))) % 2400);
        const int height = int((b >> 16) % 105) + 26;
        const int x = int((a >> 12) % 211) - 105 +
                      round_px(float(2 + ((b >> 4) & 7)) * wave(int(b % 1024) + u * 1024 / 2400));
        const int y = 12 - height * u / 2400;
        const int heat = std::max(1, int((a >> 24) + 55) * std::min({u, 2400 - u, 550}) / 700);
        spark(w, cue.palette, x, y, heat, 1, (b & 15) == 0 ? 2 : 0, (b & 31) == 1);
    }
}

// Gather inward for the warning, then trade the inward motion for ballistic
// fragments. Age is evaluated independently of the host's update cadence.
inline void shower(Writer& w, const Cue& cue, int elapsed) {
    const bool gather = elapsed < 0;
    const bool storm = cue.kind == Kind::storm;
    const int n = gather ? 34 : storm ? 106 : 142;
    for (int i = 0; i < n; ++i) {
        const auto seed = noise(cue.seed + uint32_t(i) * 17);
        const int angle = roll(seed, 1, 1024);
        if (gather) {
            const float k = unit((float(-elapsed) + float(roll(seed, 0, 141) - 70)) / 460);
            if (k <= 0 || k >= 1) {
                continue;
            }
            const int a = angle + round_px(430 * k);
            const float r = 4 + k * float(roll(seed, 4, 40) + 36);
            const int x = round_px(r * cosine(a));
            const int y = round_px(-14 - 38 * k + r * wave(a) * .42f);
            spark(w, cue.palette, x, y, 32 + round_px(216 * (1 - k)), 1, 0, i % 6 == 0);
            continue;
        }
        const int age = elapsed - roll(seed, 2, storm ? 225 : 412);
        const int life = (storm ? 310 : 520) + roll(seed, 3, storm ? 616 : 831);
        if (age < 0 || age >= life) {
            continue;
        }
        const float t = float(age) / float(life);
        const float reach = float(roll(seed, 4, 68) + 26);
        const int x = round_px(cosine(angle) * reach * ease(unit(t * 1.45f)) +
                               5 * wave(angle + round_px(1300 * t)) * t);
        const bool rise = !storm && (seed & 1);
        const float lift = float(23 + roll(seed, 5, 89));
        const float h = rise ? (6 + lift * ease(t)) : (4 * t * (1 - t) * lift * .65f);
        const int y = -4 - round_px(h + wave(angle) * 7 * t);
        const int heat = 16 + round_px(239 * (1 - t * t));
        const int trail = t < .2f ? 3 : (rise || t < .5f) ? 1 : -1;
        spark(w, cue.palette, x, y, heat, i % 9 == 0 && t < .6f ? 2 : 1, i % 3 == 0 ? trail : 0,
              i % 5 == 0);
    }
}

inline void seal(Tile& tile, int t, int radius, Ink color) {
    const int ry = std::max(radius / 5, 1);
    tile.arc(0, 0, radius, ry, 0, 1024, color);
    for (int i = 0; i < 8; ++i) {
        const int a = i * 128 + t;
        const int x = round_px(float(radius) * cosine(a));
        const int y = round_px(float(ry) * wave(a));
        tile.line({x, y - 1}, {x, y + 1}, pale);
        tile.arc(0, 0, radius + 5, ry + 2, a + 10, 84, mid);
    }
}

// A few hand-spaced rays make the landing readable even when the host
// jumps straight from the warning into the second half of the flash.
inline void burst(Tile& tile, uint32_t seed, float strength, int tilt) {
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 12; ++i) {
            const int a = 523 + 44 * i + roll(seed, i, 31) - 15 + tilt;
            const float reach = float(36 + roll(seed, 18 + i, 48)) * strength;
            const float len = pass ? reach * .66f : reach;
            const int dx = round_px(cosine(a) * len), dy = round_px(wave(a) * len * .82f);
            const Ink ink = pass ? core : i % 3 == 0 ? pale : bright;
            tile.line({0, -6}, {dx / 3, -6 + dy / 3}, ink, pass ? 2 : 3);
            tile.line({dx / 3, -6 + dy / 3}, {dx * 2 / 3, -6 + dy * 2 / 3}, ink, pass ? 0 : 1);
            tile.line({dx * 2 / 3, -6 + dy * 2 / 3}, {dx, -6 + dy}, ink);
        }
    }
}

inline void shock(Tile& tile, int ms, int end, int strength) {
    if (ms < 0 || ms >= end) {
        return;
    }
    const float t = float(ms) / float(end);
    const int rx = 14 + round_px(float(strength) * ease(t));
    for (int i = 0; i < 11; ++i) {
        const int angle = i * 93 + ms / 5;
        const int r = rx + ((i * 7) % 5);
        const int span = round_px(93 * (1 - t * t));
        tile.arc(0, 0, r, r / 5, angle, span,
                 t < .25f   ? core
                 : t < .57f ? bright
                            : mid,
                 t < .24f ? 1 : 0);
        tile.arc(0, -1, r - 6, (r - 6) / 5, angle + 3, span / 2, t < .55f ? pale : shade);
    }
}

} // namespace rift::fx::detail
