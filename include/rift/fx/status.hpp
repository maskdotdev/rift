#pragma once
#include <rift/fx/library/motifs.hpp>
namespace rift::fx::library::status {
namespace recipes {
using namespace detail;
inline void ward(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int r = 31 + dy(f.turn, 1);
    b.glow(0, -23, 92, 93, p.mid, 141);
    b.oval(0, -23, r, r, p.mid, 48);
    b.arc(0, -23, r, r, 510, 519, 2, p.bright, 195);
    b.ground();
    b.arc(0, -23, r, r, 0, 512, 2, p.bright, 210);
    b.arc(0, -23, r - 1, r - 1, 602, 164, 2, p.pale, 230);
    if (!b.small) {
        b.arc(0, -23, r - 3, r - 3, 43, 197, 1, p.pale, 208);
        // A moving specular band reveals the hexes on the shell.
        for (int j = -2; j <= 2; ++j) {
            for (int i = -3; i <= 3; ++i) {
                const int x = i * 10 + (j % 2) * 5, y = j * 9;
                if (x * x + y * y > 590) {
                    continue;
                }
                const int a = 78 + dy(f.turn + x * 12 - y * 6, 67);
                for (int k = 0; k < 3; ++k) {
                    const int t = 85 + k * 1024 / 6;
                    b.line(x + dx(t, 6), y - 23 + dy(t, 6), x + dx(t + 171, 6), y - 23 + dy(t + 171, 6),
                           1, p.bright, a);
                }
            }
        }
    }
    b.body();
    glint(b, dx(f.turn, r), -23 + dy(f.turn, r), 5, p);
    glint(b, dx(f.turn + 500, r), -23 + dy(f.turn + 500, r), 3, p);
}
inline void burning(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -13, 74, 92, p.mid, 191);
    for (int i = -2; i <= 2; ++i) {
        const int k = f.turn * 3 + i * 229;
        flame(b, i * 8, 0, 30 + dy(k, 10), 7, dx(k, 7), k, p, 223);
    }
    b.ground();
    for (int i : {-1, 1}) {
        const int k = f.turn * 4 + i * 92;
        flame(b, i * 13, 1, 14 + dy(k, 6), 6, dx(k, 4), k, p);
    }
    b.body();
    for (int i = 0, n = b.particles(24, 6); i < n; ++i) {
        const int x = pick(f.hash(i + 317), 43) - 21 + dx(f.turn * 3 + i, 4);
        float t = f.cycle(i, 2);
        b.rect(x, -scale(60, t), i % 2 + 1, 2 + i % 4, i % 3 ? p.bright : p.pale, scale(238, 1.f - t));
    }
}
inline void frozen(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -17, 84, 75, p.mid, 188);
    for (int i : {-1, 1}) {
        spire(b, 17 * i, 0, 29 * i, -32, 8, p, 240);
    }
    b.ground();
    // The ice is translucent over the actor, brightest along the facets.
    for (int i = 0; i < 6; ++i) {
        const int a = -256 + i * 1024 / 6;
        const int x = dx(a, 26), y = -22 + dy(a, 30);
        const int u = dx(a + 171, 26), v = -22 + dy(a + 171, 30);
        b.line(x, y, u, v, 2, p.bright, 221);
        if (!b.small) {
            b.line(x, y, -6, -16, 1, p.pale, 131);
            b.line(x, y, u, v, 1, p.pale, 238);
        }
    }
    b.oval(0, -22, 23, 26, p.bright, 64);
    for (int i : {-1, 1}) {
        spire(b, i * 13, 3, i * 20, -17, 6, p, 212);
    }
    b.body();
    const int x = dx(f.turn, 15);
    b.line(x - 4, -39, x + 6, -23, 2, p.pale, 191);
    glint(b, -12, -44, 3 + dy(f.turn * 2, 1), p);
    glint(b, 19, -11, 4 + dy(f.turn * 2, 1), p);
}
inline void starfish(Brush& b, int x, int y, int k, const Palette& p) {
    b.glow(x, y, 27, 27, p.bright, 202);
    for (int j = 0; j < 5; ++j) {
        const int a = k + j * 1024 / 5;
        b.line(x, y, x + dx(a, 6), y + dy(a, 6), 2, p.bright);
    }
    b.rect(x - 2, y - 2, 5, 5, p.pale);
    b.dot(x - 1, y - 1, p.core, 255, 2);
}
inline void stun(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int y = -52 + dy(f.turn, 2);
    b.arc(0, y, 22, 6, 512, 512, 1, p.bright, 183);
    b.ground();
    b.arc(0, y, 22, 6, 0, 512, 1, p.bright, 214);
    b.body();
    for (int i = 0; i < 3; ++i) {
        const int k = f.turn + i * 1024 / 3;
        starfish(b, dx(k, 22), y + dy(k, 7), f.turn * 2 + i * 92, p);
        if (!b.small) {
            b.arc(0, y, 26, 8, k - 151, 112, 1, p.pale, 151);
        }
    }
}
inline void bleed(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int beat = dy(f.turn * 2, 2);
    b.oval(0, 0, 17 + beat, 4, p.rim, 199);
    b.oval(0, -1, 13 + beat, 2, p.shade, 217);
    b.ground();
    for (int side : {-1, 1}) {
        int x = side * 18;
        for (int j = 0; j < 3; ++j) {
            const float t = f.cycle(j + 3 * side, 2);
            const int y = mix(-34, 0, t * t);
            const int u = x + dx(j * 328 + f.turn * 2, 4);
            b.rect(u - 1, y - 6, 2, 5, p.mid, 211);
            b.oval(u, y, 2, 3, p.mid, 231);
            b.dot(u, y - 2, p.bright);
        }
    }
    b.body();
    const int y = -53 + beat;
    b.glow(0, y, 33, 33, p.mid, 175);
    b.taper(0, y - 11, 0, y, 0, 6, p.mid);
    b.oval(0, y, 6, 6, p.mid);
    b.arc(0, y, 5, 5, 0, 500, 1, p.shade);
    b.rect(-3, y - 3, 2, 5, p.pale);
}
inline void regen(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -14, 65, 76, p.mid, 143);
    b.ring(0, 0, 22, 5, p.bright, 199);
    b.ground();
    for (int i = 0; i < 2; ++i) {
        const int x = i ? 17 : -17;
        b.rect(x - 1, -38, 2, 34, p.bright, 74);
        b.arc(0, -4, 24 - i * 4, 6, f.turn * 2 + i * 512, 338, 2, p.pale, 174);
    }
    b.body();
    for (int i = 0, n = b.particles(9, 5); i < n; ++i) {
        const float t = f.cycle(i, 1);
        const int x = (i % 2 ? 1 : -1) * (13 + pick(f.hash(i + 70), 8)) + dx(f.turn + i * 271, 5);
        const int y = mix(0, -59, t);
        const int r = 2 + i % 3;
        const int a = scale(250, pulse(t));
        b.glow(x, y, 19, 19, p.mid, a);
        b.rect(x - r, y - 1, 2 * r + 1, 3, p.bright, a);
        b.rect(x - 1, y - r, 3, 2 * r + 1, p.bright, a);
        b.star(x, y, r - 1, p.pale, a);
    }
}
inline void haste(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(-9, -15, 93, 41, p.mid, 118);
    for (int i = 0, n = b.particles(21, 8); i < n; ++i) {
        float t = f.cycle(i, 3);
        const int x = -4 - scale(56, t);
        const int y = -3 - pick(f.hash(i + 24), 33);
        b.rect(x, y, 10 + i % 18, 1 + i % 2, p.bright, scale(216, pulse(t)));
    }
    b.ground();
    // Winged boots leave three rising chevrons.
    for (int s : {-1, 1}) {
        for (int j = 0; j < 3; ++j) {
            const int x = s * (12 + j * 4);
            const int y = -5 - j * 4 + dy(f.turn * 3, 2);
            b.line(s * 8, -1, x + s * 5, y, 3, p.bright, 229);
            b.line(x, y + 1, x + 9 * s, y - 3, 2, p.pale);
        }
    }
    b.body();
    for (int i = 0; i < 3; ++i) {
        const int y = -48 - i * 6 + dy(f.turn * 2, 2);
        const int a = 157 + dy(f.turn * 2 - i * 141, 95);
        for (int s : {-1, 1}) {
            b.line(0, y, s * 6, y + 4, 2, p.pale, a);
        }
    }
}
inline void bind(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -7, 69, 42, p.shade, 177);
    b.ground();
    for (int s : {-1, 1}) {
        int prev = s * 25;
        for (int i = 0; i < 10; ++i) {
            const int x = s * (14 + dx(f.turn + i * 146, 5));
            const int y = -i * 3;
            b.line(prev, y + 3, x, y, 3, p.shade);
            b.line(prev, y + 2, x, y - 1, 1, p.bright);
            if (!(i % 2)) {
                b.line(x, y, x + s * 8, y - 4, 3, p.mid);
                b.line(x + s * 2, y - 1, x + s * 9, y - 6, 1, p.pale);
            }
            prev = x;
        }
    }
    for (int j = 0; j < 3; ++j) {
        const int y = -2 - j * 6;
        b.arc(0, y, 18, 4, 0, 512, 3, p.shade, 251);
        if (!b.small) {
            b.arc(0, y - 1, 18, 4, 0, 512, 1, p.bright, 235);
        }
    }
    b.body();
}
inline void suspend(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -26, 83, 109, p.shade, 173);
    b.ring(0, 0, 24, 5, p.bright, 219);
    for (int i = 0; i < 3; ++i) {
        float t = frac(f.life + float(i) / 3.f);
        int y = -scale(65, t);
        b.arc(0, y, 27, 7, 512, 512, 2, p.bright, scale(229, pulse(t)));
    }
    b.ground();
    for (int i = 0; i < 3; ++i) {
        float t = frac(f.life + float(i) / 3.f);
        int y = -scale(65, t);
        b.arc(0, y, 27, 7, 0, 512, 1, p.pale, scale(216, pulse(t)));
    }
    b.body();
    for (int i = 0, n = b.particles(21, 6); i < n; ++i) {
        float t = f.cycle(i);
        const int x = (i % 2 ? 1 : -1) * (20 + pick(f.hash(i), 13));
        const int y = -scale(53, t);
        int w = i % 3 + 2;
        b.rect(x, y, w, w, p.shade, scale(248, pulse(t)));
        b.rect(x, y, w, 1, p.pale, scale(244, pulse(t)));
    }
}
inline void paint(Brush& b, const Frame& f) {
    switch (f.cue.kind) {
    case Kind::ward:
        ward(b, f);
        break;
    case Kind::burning:
        burning(b, f);
        break;
    case Kind::frozen:
        frozen(b, f);
        break;
    case Kind::stun:
        stun(b, f);
        break;
    case Kind::bleed:
        bleed(b, f);
        break;
    case Kind::regen:
        regen(b, f);
        break;
    case Kind::haste:
        haste(b, f);
        break;
    case Kind::bind:
        bind(b, f);
        break;
    case Kind::suspend:
        suspend(b, f);
        break;
    default:
        break;
    }
}
} // namespace recipes
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::status>(dst, c, budget, recipes::paint);
}
} // namespace rift::fx::library::status
