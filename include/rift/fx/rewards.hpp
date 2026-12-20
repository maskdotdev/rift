#pragma once
#include <rift/fx/library/motifs.hpp>
namespace rift::fx::library::rewards {
namespace recipes {
using namespace detail;
inline void level(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int y = mix(-31, -65, out(ramp(f.t, -150, 372))) + dy(f.turn * 2, 2);
    b.glow(0, y, 101, 99, p.mid, 218);
    for (int i = 0; i < b.n(13, 5); ++i) {
        const int x = (i - b.n(6, 2)) * b.n(6, 10);
        const float u = f.cycle(i + 10, 2);
        b.rect(x, -scale(87, u), 1 + i % 2, 17, p.bright, scale(235, pulse(u)));
    }
    b.ground();
    // Three-pointed crown with a ruby clasp and a climbing double chevron.
    for (int s : {-1, 1}) {
        b.line(s * 13, y + 4, s * 17, y - 10, 5, p.bright);
        b.line(s * 17, y - 10, s * 8, y - 2, 4, p.pale);
        b.line(s * 8, y - 2, 0, y - 15, 5, p.bright);
        b.dot(s * 17, y - 11, p.core, 255, 3);
        for (int j = 0; j < 2; ++j) {
            const int v = y + 12 + 8 * j;
            b.line(0, v, s * 10, v + 6, 3, j ? p.mid : p.pale);
        }
    }
    b.rect(-14, y - 3, 29, 9, p.bright);
    b.rect(-13, y + 3, 27, 3, p.shade);
    b.rect(-12, y + 2, 25, 1, p.core);
    b.rect(-2, y - 4, 5, 6, 0xe54443);
    b.dot(-1, y - 3, p.core, 255, 2);
    glint(b, 0, y - 16, 4, p);
    b.body();
    if (!b.small) {
        for (int i = 0; i < 11; ++i) {
            const int angle = i * 1024 / 11 + f.turn / 2;
            b.line(dx(angle, 27), y + dy(angle, 24), dx(angle, 34), y + dy(angle, 30), 1, p.pale, 169);
        }
    }
    scatter(b, f, 0, -26, 24, 4, 68, 46, f.life);
}
inline void beacon(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int w = 5 + scale(12, 1.f - out(ramp(f.t, 0, 354)));
    const int y = -19 + dy(f.turn * 2, 3);
    b.glow(0, -49, 73, 193, p.mid, 233);
    b.rect(-w, -135, 2 * w, 134, p.bright, 108);
    b.rect(-1, -135, 3, 134, p.pale, 211);
    b.ring(0, -1, 26, 5, p.bright, 195);
    b.ground();
    gem(b, 0, y, 10, 15, p);
    glint(b, -3, y - 6, 4, p);
    b.body();
    for (int i = 0, n = b.particles(28, 8); i < n; ++i) {
        const int x = pick(f.hash(i + 100), 45) - 22;
        const float t = f.cycle(i, 2);
        const int v = -scale(112, t);
        const int a = scale(246, pulse(t));
        b.rect(x, v, i % 2 + 1, i % 5 + 3, p.pale, a);
        if (!b.small && i % 5 == 1) {
            b.star(x, v, 3, p.core, a);
        }
    }
}
inline void rarity(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int y = -37 + dy(f.turn * 2, 3);
    const int r = 15 + scale(15, out(ramp(f.t, 0, 137)));
    b.glow(0, y, 106, 103, p.mid, 228);
    b.ring(0, y, r, r, p.bright, 184);
    for (int i = 0; i < b.n(12, 4); ++i) {
        int a = f.turn + i * 1024 / b.n(12, 4);
        b.line(dx(a, r + 4), y + dy(a, r + 4), dx(a, r + 10), y + dy(a, r + 10), 2, p.pale, 209);
    }
    b.ground();
    // A brilliant cut. Keep edges opaque for a small inventory slot.
    b.taper(0, y - 14, 0, y - 5, 10, 21, p.pale);
    b.taper(0, y - 5, 0, y + 18, 21, 0, p.mid);
    b.taper(0, y - 5, 0, y + 18, 9, 0, p.bright);
    for (int s : {-1, 1}) {
        b.line(0, y - 14, s * 9, y - 5, 1, p.core);
        b.line(s * 9, y - 5, s * 11, y - 14, 1, p.shade);
        b.line(s * 9, y - 5, 0, y + 18, 1, p.pale);
        b.line(s * 21, y - 5, 0, y + 18, 2, p.shade);
    }
    b.rect(-20, y - 6, 41, 2, p.core);
    b.body();
    glint(b, -11, y - 13, 5 + dy(f.turn * 3, 2), p);
    glint(b, 13, y + 1, 4 + dy(f.turn * 3, 2), p);
    for (int i = 0, n = b.particles(15, 4); i < n; ++i) {
        int k = f.turn + i * 417;
        int reach = 35 + pick(f.hash(i), 13);
        b.star(dx(k, reach), y + dy(k, reach), 2, p.pale, 140 + dy(k * 3, 109));
    }
}
inline void forge(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int x = f.t < 0 ? scale(18, 1.f - f.pre) : scale(38, out(ramp(f.t, 0, 502)));
    const int y =
        -33 - (f.t < 0 ? scale(44, 1.f - f.pre * f.pre * f.pre) : scale(27, pulse(ramp(f.t, 0, 510))));
    const int a = f.t < 0 ? 255 : scale(255, 1.f - ramp(f.t, 126, 430));
    b.glow(0, -15, 97, 67, p.mid, f.t < 0 ? 101 : 227);
    b.ground();
    // Anvil, white hot billet and a descending hammer.
    b.rect(-20, -5, 40, 6, 0x25213f);
    b.taper(0, -6, 0, -15, 17, 9, 0x464463);
    b.taper(-4, -15, -4, -23, 12, 25, 0x303049);
    b.rect(-29, -24, 51, 4, 0x918698);
    b.rect(-14, -27, 27, 4, p.bright);
    b.rect(-12, -27, 22, 2, p.pale);
    b.line(x, y, x + 28, y + 11, 6, 0x6a303b, a);
    b.line(x, y - 1, x + 28, y + 10, 2, p.bright, a);
    b.rect(x - 8, y - 9, 17, 15, 0x514369, a);
    b.rect(x - 8, y - 10, 17, 3, 0xcdc5cf, a);
    b.rect(x - 9, y + 3, 19, 3, 0x9e9bae, a);
    b.rect(x - 5, y - 5, 2, 7, 0x837498, a);
    b.body();
    if (f.t >= 0) {
        glint(b, 0, -27, mix(17, 3, out(f.life)), p, scale(247, 1.f - smooth(f.life)));
        scatter(b, f, 0, -27, 54, 9, 69, 43, f.life);
    }
}
inline void coins(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -8, 117, 51, p.mid, 143);
    b.ground();
    const int count = b.particles(25, 6);
    for (int i = 0; i < count; ++i) {
        auto hash = f.hash(i + 671);
        const int lag = pick(hash, 323);
        if (f.t < lag && i > 0) {
            continue;
        }
        const float t = ramp(f.t, i ? lag : 0, lag + 752);
        const int x = scale(pick(hash >> 8, 101) - 50, out(t));
        const int y = pick(hash >> 16, 13) - 8 - scale(36 + pick(hash, 53), pulse(t)) -
                      scale(5, pulse(ramp(f.t, lag + 752, lag + 984)));
        const int w = 1 + std::abs(dx(i * 71 + f.turn * 5, 5));
        b.oval(x, y, w + 1, 7, p.shade);
        b.oval(x - 1, y - 1, w, 6, p.bright);
        b.rect(x - w, y - 3, 1, 5, p.core);
        if (w >= 3) {
            b.rect(x - 1, y - 4, 2, 7, p.shade);
            b.rect(x - 1, y - 5, 2, 6, p.pale);
            if (!b.small && i % 4 == 0) {
                glint(b, x + 2, y - 4, 3, p);
            }
        }
    }
    b.body();
}
inline void xp(Brush& b, const Frame& f) {
    const auto& p = f.p;
    b.glow(0, -21, 66, 69, p.bright, f.t < 0 ? scale(99, f.pre) : 191);
    b.ground();
    const int count = b.particles(19, 6);
    for (int i = 0; i < count; ++i) {
        const auto n = f.hash(i);
        const int end = int(f.entry.time.impact_ms) + pick(n, 402);
        const float t = ramp(f.now, end - 691, end);
        if (t <= 0 || t >= 1) {
            continue;
        }
        const int size = 46 + pick(n >> 9, 42);
        const int k = i * 337 + scale(270, t * t);
        const int radius = scale(size, 1.f - t * t);
        const int x = dx(k, radius), y = -23 + dy(k, radius / 2) - scale(23, pulse(t));
        b.glow(x, y, 25, 25, p.mid, 216);
        b.oval(x, y, 3, 3, p.bright, 225);
        b.dot(x, y, p.core, 255, 3);
        if (!b.small) {
            b.line(x, y, x + dx(k - 88, 11), y + dy(k - 88, 7), 1, p.bright, 176);
        }
    }
    b.body();
    if (f.t >= 0) {
        int r = mix(6, 44, out(f.life));
        b.ring(0, -22, r, r, p.pale, scale(220, 1.f - f.life));
        glint(b, 0, -22, 11, p);
    }
}
inline void revive(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const float spread = out(ramp(f.t, -74, 355));
    const int y = -29 - scale(18, pulse(f.life));
    b.glow(0, y, 146, 136, p.bright, 182);
    for (int i = 0; i < 9; ++i) {
        b.rect(-3, -112 + i * 12, 7, 12, p.pale, 16 + i * 12);
    }
    for (int s : {-1, 1}) {
        for (int j = b.n(7, 3); j >= 0; --j) {
            const int i = j * b.n(1, 2);
            const int x = s * 6, v = y - 5 + i * 2;
            const int u = s * mix(14, 62 - i * 4, spread);
            const int z = y - 8 + i * 7 - scale(34 - i * 2, spread) + dy(f.turn * 2 + i * 13, 6);
            const int mx = (x + u * 2) / 3, my = (v + z) / 2 - 3 + i;
            if (!b.small) {
                b.line(x, v, mx, my, 9, p.mid, 240, 4);
                b.line(mx, my, u, z, 6, p.mid, 240, 4);
            }
            b.line(x, v - 1, mx, my - 1, 7, p.pale, 253, b.n(4, 5));
            b.line(mx, my - 1, u, z, b.n(4, 6), p.pale, 253, b.n(3, 4));
            if (!b.small) {
                b.line(mx - 3 * s, my - 3, u, z - 2, 2, p.core, 251, 2);
                b.line(x, v - 3, mx, my - 3, 2, p.core, 251, 5);
            }
        }
        if (!b.small) {
            for (int i = 0; i < 4; ++i) {
                const int xx = s * (10 + i * 6), v = y + 8 - i * 5;
                b.oval(xx, v, 4, 4, p.pale);
                b.arc(xx, v, 5, 4, 12, 444, 1, p.bright, 227, 6);
            }
        }
    }
    b.ground();
    b.arc(0, y - 25, 16, 4, 0, 1024, 2, p.bright);
    b.ring(0, y - 26, 16, 4, p.core);
    b.body();
    glint(b, 0, y + 6, 7, p);
    for (int i = 0, n = b.particles(24, 5); i < n; ++i) {
        int x = pick(f.hash(i), 97) - 48;
        float t = f.cycle(i, 2);
        b.rect(x, -scale(81, t), 2, 4, p.pale, scale(198, pulse(t)));
    }
}
inline void paint(Brush& b, const Frame& f) {
    if (f.t < 0 && f.cue.kind != Kind::forge && f.cue.kind != Kind::xp) {
        return charge(b, f);
    }
    b.alpha = scale(255, 1.f - smooth(ramp(f.t, int(f.entry.time.decay_ms - f.entry.time.impact_ms),
                                           int(f.entry.time.end_ms - f.entry.time.impact_ms))));
    switch (f.cue.kind) {
    case Kind::level:
        level(b, f);
        break;
    case Kind::beacon:
        beacon(b, f);
        break;
    case Kind::rarity:
        rarity(b, f);
        break;
    case Kind::forge:
        forge(b, f);
        break;
    case Kind::coins:
        coins(b, f);
        break;
    case Kind::xp:
        xp(b, f);
        break;
    case Kind::revive:
        revive(b, f);
        break;
    default:
        break;
    }
}
} // namespace recipes
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::rewards>(dst, c, budget, recipes::paint);
}
} // namespace rift::fx::library::rewards
