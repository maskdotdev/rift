#pragma once
#include <rift/fx/particles.hpp>

namespace rift::fx::detail {

// A flame is a bent, tapered ribbon. Build the silhouettes in temperature
// order so neighbouring lobes fuse into one hot mass at their bases.
struct Flame {
    int root, lean, height, radius, sway, delay;
};

inline void flames(Tile& tile, const Cue& cue, int ms, float lift) {
    constexpr Flame licks[]{
        {0, 5, 107, 24, 14, 0},   {-13, -18, 73, 16, 9, 31}, {10, 27, 89, 15, 11, 4},
        {-25, -23, 54, 11, 7, 7}, {22, 29, 45, 12, 8, 54},   {-7, -18, 101, 9, 11, 138},
        {20, 1, 73, 9, 7, 144},   {-30, -29, 31, 8, 6, 85},  {29, 35, 29, 6, 7, 20},
    };
    constexpr Ink levels[]{rim, shade, mid, bright, pale, core};
    constexpr float climb[]{1, .98f, .92f, .76f, .55f, .32f};
    constexpr float width[]{1, .96f, .89f, .76f, .58f, .41f};
    for (size_t index = 0; index < std::size(licks); ++index) {
        const auto& f = licks[index];
        const int phase = roll(cue.seed, int(index), 1024);
        const float bloom = ease(unit(float(ms - f.delay) / 188));
        const float taper = unit(1 - float(ms - 265 - f.delay) / 680);
        const float grow = bloom * taper;
        const int h = round_px(grow * (float(f.height) + 9 * wave(phase - ms * 2)));
        const int z = round_px(lift);
        if (h < 2) {
            continue;
        }
        for (int j = 0; j < h; ++j) {
            const float t = float(j) / float(h);
            const float bend = float(f.sway) * t *
                               (wave(j * 14 - ms * 2 + phase) + .37f * wave(j * 35 - ms * 3 + phase));
            const float motion = float(f.root) * (.7f + .3f * bloom) + float(f.lean) * ease(t);
            const int x = round_px(motion * taper + bend);
            const float tapering = (1 - t) * (1 + .4f * wave(phase + 18 * j - 2 * ms));
            const int r = std::max(1, round_px(float(f.radius) * grow * tapering));
            const int y = -z - j;
            int outer = r + 1;
            for (size_t level = 0; level < std::size(levels); ++level) {
                if (t >= climb[level]) {
                    break;
                }
                const float at = t / climb[level];
                const int inner =
                    level + 1 == std::size(levels) || t >= climb[level + 1]
                        ? -1
                        : std::min(outer, int(float(r) * width[level + 1] * (1 - .5f * at)));
                if (outer > inner) {
                    if (inner == -1) {
                        tile.heat(x - outer, x + outer, y, levels[level]);
                    } else {
                        tile.heat(x - outer, x - inner - 1, y, levels[level]);
                        tile.heat(x + inner + 1, x + outer, y, levels[level]);
                    }
                }
                outer = inner;
            }
        }
    }
}

inline void fire(Tile& tile, Writer& w, const Cue& cue, int ms) {
    const auto p = cue.palette;
    if (ms < 0) {
        const float f = 1 + float(ms) / 420;
        const int r = 51 - round_px(34 * smooth(f));
        w.glow(0, -9, 64, 42, p.mid, 40 + round_px(166 * f));
        w.stats.ground_end = w.size;
        seal(tile, ms, r, f > .65f ? bright : mid);
        tile.disc(0, -12, 3 + round_px(6 * f), 4 + round_px(6 * f), mid);
        tile.disc(0, -12, 2 + round_px(4 * f), 3 + round_px(4 * f), pale);
        tile.star(0, -12, 6 + round_px(15 * f), 9 + round_px(21 * f), bright, core);
        return;
    }
    const float hot = unit(1 - float(ms - 285) / 910);
    w.glow(0, -8, 113, 45, p.mid, round_px(198 * hot));
    w.glow(0, -45, 86, 94, p.shade, round_px(193 * hot));
    w.stats.ground_end = w.size;
    w.glow(0, -20, 74, 61, p.bright, round_px(190 * hot));
    // Separate smoke puffs accelerate away from the crown and shed their rim.
    for (int i = 0; i < 22; ++i) {
        const uint32_t seed = noise(cue.seed + uint32_t(i));
        const int age = ms - 84 - roll(seed, 0, 465);
        const float t = float(age) / float(450 + roll(seed, 1, 680));
        if (t <= 0 || t >= 1) {
            continue;
        }
        const int r = round_px(float(5 + roll(seed, 2, 10)) * 4 * t * (1 - t));
        const int x = (i & 1 ? 1 : -1) *
                      round_px(float(22 + roll(seed, 3, 52)) * ease(t) + 4 * wave(ms + i * 80));
        const int y = -8 - round_px(float(37 + roll(seed, 4, 77)) * ease(t));
        const int dir = (i & 1 ? 1 : -1);
        const int drift = round_px(float(r) * wave(ms + i * 256) * .55f);
        const int puff = r * 2 / 3;
        if (puff) {
            tile.disc(x, y + 2, puff, puff, ash);
            tile.disc(x + drift, y - puff, puff, puff + 1, smoke);
            tile.disc(x + dir * puff, y - 1, 1 + puff / 2, puff, smoke);
            tile.disc(x - dir * puff / 2, y, puff, puff, smoke);
            tile.arc(x - drift / 2, y, puff + 2, puff + 1, dir * 117 + 128, 177, ash);
        }
    }
    const float lift = 3 + unit(float(ms - 460) / 680) * 21;
    // Detached fire splinters give the top a broken, asymmetric contour.
    for (int i = 0; i < 44; ++i) {
        const uint32_t seed = noise(cue.seed + uint32_t(i) * 37);
        const float t = float(ms - roll(seed, 0, 520)) / float(422 + roll(seed, 1, 610));
        if (t <= 0 || t >= 1) {
            continue;
        }
        const int x = round_px(float(roll(seed, 2, 135) - 67) * ease(t) + 6 * wave(ms + i * 54));
        const int y = -6 - round_px(float(48 + roll(seed, 3, 76)) * ease(t));
        const int h = round_px((1 - t) * float(5 + roll(seed, 4, 14)));
        const int lean = round_px(wave(ms + 133 * i) * float(h) * .5f);
        tile.line({x, y}, {x + lean, y - h}, t < .52f ? mid : shade, h / 8);
        tile.line({x, y}, {x + lean / 2, y - h / 2}, t < .5f ? pale : bright);
    }
    flames(tile, cue, ms, lift);
    if (ms < 830) {
        const int radius = round_px(38 * unit(1 - float(ms - 180) / 650));
        tile.disc(0, -4, radius, std::max(1, radius / 5), bright);
        tile.disc(0, -5, radius * 3 / 4, radius / 6, pale);
        tile.disc(0, -5, radius / 2, radius / 8, core);
    }
    shock(tile, ms, 540, 80);
    if (ms < 110) {
        const float surge = 1 - float(ms) / 110;
        w.glow(0, -20, 122, 102, p.pale, round_px(225 * surge));
        burst(tile, cue.seed, surge, 0);
        tile.star(0, -15, round_px(65 * surge), round_px(40 * surge), pale, core);
    }
}

} // namespace rift::fx::detail
