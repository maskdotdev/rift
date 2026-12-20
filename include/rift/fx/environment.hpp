#pragma once
#include <rift/fx/library/motifs.hpp>
namespace rift::fx::library::environment {
// Width of a weather cell, in art pixels. Place the origin at the centre
// of its ground line. Leave room for foreground splashes and light spill.
inline constexpr int cell_width = 320, cell_height = 144;
namespace recipes {
using namespace detail;

inline void rain(Brush& b, const Frame& f, bool storm) {
    const auto& p = f.p;
    const int rate = storm ? 2 : 1;
    if (const int flash = storm ? storm_flash(f.now) : 0) {
        const int alpha = std::min(248, flash);
        const int offset = f.now < 1270 ? -37 : 91;
        b.glow(offset, -82, 163, 181, p.bright, alpha);
        b.glow(0, -109, 253, 166, p.mid, alpha / 2);
        if (!b.small) {
            bolt(b, offset + 21, -150, offset, 0, 2, 10, 12, f.hash(f.now < 1270 ? 221 : 442), p,
                 alpha);
            b.glow(offset, -1, 99, 16, p.pale, alpha);
        } else {
            b.line(offset + 15, -137, offset, -3, 2, p.pale, alpha);
        }
    }
    // Use a single particle allowance for both depths, so lowering it
    // preserves all positions and only removes the end of the stream.
    const int count = b.particles(storm ? 132 : 140, storm ? 36 : 42);
    const int back = b.n(storm ? 79 : 94, 23);
    for (int i = 0; i < count; ++i) {
        if (i == back) {
            b.ground();
        }
        const bool front = i >= back;
        const auto n = f.hash(i + 310);
        const float t = f.cycle(i, rate * (4 + pick(n, 4)));
        const int floor = pick(n >> 8, 30) - 15;
        const int distance = front ? 18 : 8;
        const int x = pick(n >> 15, cell_width) - cell_width / 2 + scale((storm ? 62 : 26), t - .5f);
        const int y = mix(-cell_height, floor, sat(t * 1.19f));
        const int alpha = front ? 184 : 105;
        if (t < .84f) {
            const int size = distance + pick(n >> 4, 5);
            b.line(x, y, x + (storm ? size / 3 : size / 7), std::min(y + size, floor), 1,
                   front ? p.pale : p.bright, alpha, b.small ? 10 : 4);
        } else {
            const int span = 1 + scale(6, (t - .84f) * 6.25f);
            if (f.cue.surface == Surface::water) {
                b.rect(x - span, floor, 2 * span, 1, p.bright, 181 - span * 22);
                if (!b.small) {
                    b.rect(x - span / 2, floor + 2, 1 + span, 1, p.pale, 151 - span * 18);
                }
            } else {
                b.dot(x - span / 2, floor - span / 2, p.bright, alpha);
                if (!b.small) {
                    b.dot(x + span / 2, floor - span / 3, p.pale, alpha);
                }
            }
        }
    }
    if (count <= back) {
        b.ground();
    }
    b.body();
}

inline void snow(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int count = b.particles(164, 60);
    const int back = b.n(98, 35);
    for (int i = 0; i < count; ++i) {
        if (i == back) {
            b.ground();
        }
        const auto n = f.hash(433 + i);
        const int k = f.turn * (1 + i % 3) + i * 211;
        const float age = f.cycle(i, i >= back ? 2 : 1);
        const int x = pick(n, cell_width) - cell_width / 2 + dx(k, 9) + scale(48, age - .5f);
        const int y = mix(-cell_height, 4 + pick(n >> 11, 19), age);
        const int a = scale(i >= back ? 246 : 184, std::min(1.f, 14.f * pulse(age)));
        if (i % 9 == 2) {
            b.glow(x, y, 14, 14, p.bright, a / 3);
            b.star(x, y, 1 + (i % 4 == 1 ? 1 : 0), p.core, a);
        } else {
            b.dot(x, y, i >= back ? p.core : p.pale, a, i % 3 == 0 ? 2 : 1);
        }
        if (!b.small && age > .87f && f.cue.surface == Surface::snow) {
            b.rect(x - 3, 5 + pick(n >> 11, 19), 7, 1, p.pale, a / 2);
        }
    }
    if (count <= back) {
        b.ground();
    }
    b.body();
}
inline void fog(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int n = b.n(25, 12);
    for (int i = 0; i < n; ++i) {
        if (i == n * 2 / 3) {
            b.ground();
        }
        const auto h = f.hash(829 + i);
        const int k = i * 57 + f.turn;
        const float t = f.cycle(i + 80);
        const int x = mix(-206, 206, t) + dx(k, 12);
        const int y = 8 - pick(h >> 8, i < n * 2 / 3 ? 64 : 21) + dy(k * 2, 5);
        const int w = 83 + pick(h, 104);
        const int a = scale(102, std::min(1.f, 3.f * pulse(t)));
        b.glow(x, y, w, 32 + pick(h >> 16, 45), i % 3 ? p.mid : p.pale, a);
        b.glow(x + 29, y + 4, w * 2 / 3, 23, p.bright, a * 2 / 3);
        for (int j = 0; j < b.n(6, 3); ++j) {
            int span = w / 3 - dy(k * 3 + j * 42, 12);
            b.rect(x - span + dx(k + j * 62, 9), y + j * 2 - 5, 2 * span, 2, j < 2 ? p.pale : p.bright,
                   a / 6);
        }
    }
    b.body();
}
inline void drift(Brush& b, const Frame& f, bool petals) {
    const auto& p = f.p;
    if (!petals) {
        for (int j = 0; j < b.n(7, 3); ++j) {
            const int y = -8 - pick(f.hash(j), 86);
            const float t = f.cycle(250 + j, 2 + j % 2);
            const int x = mix(-188, 211, t);
            const int a = scale(188, pulse(t));
            b.rect(x - 58, y, 59, 1, p.bright, a);
            if (!b.small) {
                b.rect(x - 77, y - 3, 40, 1, p.pale, a / 2);
            }
            b.arc(x, y - 7, 11, 7, 256, -670, 1, p.pale, a);
            if (!b.small) {
                b.arc(x - 2, y - 7, 6, 4, 612, -464, 1, p.bright, a * 2 / 3);
            }
        }
    }
    const int count = b.particles(petals ? 83 : 57, petals ? 37 : 24);
    const int back = b.n(35, 14);
    for (int i = 0; i < count; ++i) {
        if (i == back) {
            b.ground();
        }
        const auto h = f.hash(i + 793);
        const int k = f.turn * (1 + i % 4) + i * 313;
        const float t = f.cycle(i, petals ? 1 : 2 + (i % 2));
        const int x = petals ? pick(h, cell_width) - cell_width / 2 + dx(k, 17) + scale(109, t - .5f)
                             : mix(-178, 178, t);
        const int y = petals ? mix(-cell_height, 16, t) + dy(k, 8) : -pick(h, 119) + dy(k, 11);
        const int a = scale(252, std::min(1.f, 5.f * pulse(t)));
        const int w = 1 + std::abs(dx(k * 2, i > back ? 3 : 2));
        const int angle = dy(k * 2, 2);
        b.rect(x, y, w, 2, i % 3 ? p.mid : p.bright, a);
        b.rect(x + angle, y - 1, w, 1, p.pale, a);
        if (!b.small) {
            b.rect(x - angle, y + 2, w, 1, p.shade, a);
            if (i % 4 == 0) {
                b.glow(x, y, 13, 9, p.mid, a / 2);
            }
        }
    }
    if (count <= back) {
        b.ground();
    }
    b.body();
}
inline void waterfall(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int r = 34;
    b.glow(0, -50, 141, 183, p.mid, 178);
    for (int i = 0; i < b.n(35, 13); ++i) {
        const auto h = f.hash(i + 9);
        const int w = b.n(2, 5);
        const int x = i * w - r + dy(f.turn + i * 52, 2);
        const int top = -105 + dy(f.turn * 3 + i * 11, 3);
        b.rect(x, top, w + 1, -top, i % 4 == 1 ? p.bright : p.mid, i % 3 ? 210 : 155);
        for (int j = 0; j < b.n(3, 1); ++j) {
            const int v = scale(105, f.cycle(i + j * 53, 4 + i % 4));
            b.rect(x, top + v, 1 + i % 2, std::min(5 + pick(h >> 7, 22), -top - v), p.pale,
                   j == 0 ? 210 : 118);
        }
        if (!b.small) {
            b.rect(x, top - 2, w + 1, 4, p.pale, 227);
        }
    }
    b.ground();
    b.glow(0, 0, 126, 32, p.bright, 200);
    for (int i = 0; i < b.n(16, 6); ++i) {
        const int x = -37 + i * b.n(5, 14);
        const int y = dy(i * 64 + f.turn * 3, 3);
        b.oval(x, y, 10, 6 + i % 4, p.pale, 211);
        if (!b.small) {
            b.oval(x - 1, y - 4, 8, 5, p.core, 220);
            b.arc(x, y - 3, 8, 4, 44, 352, 1, p.bright, 176);
        }
    }
    b.body();
    if (!b.small) {
        for (int i = 0; i < 3; ++i) {
            const float t = f.cycle(i, 2);
            const int x = i == 0 ? 0 : i == 1 ? -31 : 31;
            b.arc(x, 3, mix(17, 38, t), mix(3, 8, t), 20, 436, 1, p.pale, scale(219, 1.f - t));
        }
    }
    const int count = b.particles(53, 18);
    for (int i = 0; i < count; ++i) {
        const auto h = f.hash(667 + i);
        const float t = f.cycle(i, 3 + i % 4);
        const int x = pick(h, 94) - 47;
        const int y = -scale(9 + pick(h >> 8, 16), pulse(t));
        b.dot(x + scale(i % 2 ? 15 : -15, t), y, p.core, 233, 1 + i % 2);
    }
}
inline void fireflies(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int count = b.particles(68, 27), back = b.n(42, 17);
    for (int i = 0; i < count; ++i) {
        if (i == back) {
            b.ground();
        }
        const auto h = f.hash(771 + i);
        const int k = f.turn + i * 213;
        const int x = pick(h, cell_width) - cell_width / 2 + dx(k, 17) + dx(k * 2, 6);
        const int y = 2 - pick(h >> 10, 87) + dy(k * 2, 9) + dy(k * 3, 5);
        const int light = 137 + dy(k * 3, 118);
        const int r = 10 + light / 14;
        b.glow(x, y, r, r, p.bright, light * 3 / 4);
        b.dot(x, y, p.core, light, i % 3 ? 2 : 1);
        if (i % 3 == 0 && light > 188) {
            b.star(x, y, 2, p.pale, light);
        }
        if (!b.small) {
            b.dot(x + 2, y - 1, p.pale, light * 2 / 3);
            b.dot(x - 1, y - 2, p.mid, light / 2);
            if (y > -28) {
                b.glow(x, 5, 13, 4, p.bright, light / 2);
            }
        }
    }
    if (count <= back) {
        b.ground();
    }
    b.body();
}
inline void aurora(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int step = b.n(2, 8);
    for (int i = -160; i < 160; i += step) {
        const int k = f.turn + i * 5;
        const int y = -68 + dy(k, 16) + dy(i * 11 - f.turn, 6) + dy(i * 2 - f.turn, 16);
        const int height = 22 + std::abs(dy(i * 14 + f.turn * 2, 29)) + dy(k * 3, 7);
        const int a = 142 + dy(k - 44, 52);
        b.rect(i, y - height, step, height, p.mid, a / 3);
        b.rect(i, y - height * 3 / 5, step, height * 3 / 5, p.bright, a / 2);
        b.rect(i, y - height / 5, step, 1 + height / 5, p.pale, a * 2 / 3);
        if (!b.small) {
            b.glow(i, y - height / 4, 19, 32, p.bright, a / 2);
            b.rect(i, y - 1, step, 2, p.pale, a);
            if (!(i % 8)) {
                b.rect(i, y - height - 13, 1, height + 7, p.bright, a / 2);
            }
        }
    }
    const int count = b.particles(41, 13);
    for (int i = 0; i < count; ++i) {
        const auto n = f.hash(i);
        b.dot(pick(n, cell_width) - 160, -42 - pick(n >> 8, 92), p.core,
              142 + dy(i * 111 + f.turn * 3, 110));
    }
    b.ground();
    b.body();
}
inline void paint(Brush& b, const Frame& f) {
    switch (f.cue.kind) {
    case Kind::rain:
        rain(b, f, false);
        break;
    case Kind::storm:
        rain(b, f, true);
        break;
    case Kind::snow:
        snow(b, f);
        break;
    case Kind::fog:
        fog(b, f);
        break;
    case Kind::wind:
        drift(b, f, false);
        break;
    case Kind::petals:
        drift(b, f, true);
        break;
    case Kind::waterfall:
        waterfall(b, f);
        break;
    case Kind::fireflies:
        fireflies(b, f);
        break;
    case Kind::aurora:
        aurora(b, f);
        break;
    default:
        break;
    }
}
} // namespace recipes
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::environment>(dst, c, budget, recipes::paint);
}
} // namespace rift::fx::library::environment
