#pragma once
#include <rift/fx/library/motifs.hpp>
namespace rift::fx::library::elemental {
namespace recipes {
using namespace detail;
inline void inferno(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const float jump = out(ramp(f.t, -25, 175));
    const float rise = (.26f + .74f * jump) * (1.f - smooth(ramp(f.t, 394, 1000)));
    b.glow(0, -35, 137, 144, p.mid, 245);
    for (int i = -2; i <= 2; ++i) {
        if (b.small && std::abs(i) == 2) {
            continue;
        }
        const int k = f.turn * 5 + i * 231;
        const int height = scale(93 - std::abs(i) * 22 + dy(k, 9), rise);
        flame(b, i * 10, 1, height, 12 - std::abs(i) * 2, i * 13 + dx(k, 7), k, p);
    }
    b.ground();
    for (int s : {-1, 1}) {
        int angle = f.turn * 5 + s * 127;
        flame(b, s * 9, 0, scale(20 + dy(angle, 5), rise), 6, s * 7, angle, p, 236);
    }
    if (!b.small) {
        for (int i = 0; i < 7; ++i) {
            const int k = f.turn * 4 + i * 73;
            const int x = (i % 2 ? -1 : 1) * (17 + pick(f.hash(i), 14));
            const int y = -scale(11 + pick(f.hash(i + 1), 45), jump) + dy(k, 5);
            flame(b, x, y, 8 + dy(k, 4), 2, dx(k, 4), k, p, 216);
        }
        b.arc(0, -4, mix(14, 46, jump), 7, 36, 445, 2, p.pale, 240);
    }
    b.glow(0, -16, 57, 64, p.pale, 188);
}
inline void thunder(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int beat = f.t / 78;
    const int a = std::max(0, 255 - scale(255, ramp(f.t, 205, 475)));
    b.glow(0, -49, 105, 162, p.mid, a);
    if (a) {
        const int src = f.cue.source_x / 5;
        const auto seed = f.hash(beat);
        if (!b.small) {
            for (int i : {-1, 1}) {
                const int segment = i < 0 ? 4 : 7;
                const int split =
                    src + (0 - src) * segment / 13 + pick(noise(seed, uint32_t(segment)), 29) - 14;
                bolt(b, split, -126 + 125 * segment / 13, i * (32 + pick(f.hash(beat + i), 18)), -16, 1,
                     6, 8, seed + uint32_t(i), p, a * 2 / 3);
            }
        }
        bolt(b, src, -126, 0, -1, b.n(3, 2), 13, 14, seed, p, a);
    }
    glint(b, 0, -13, mix(19, 4, f.life), p);
    if (!b.small) {
        for (int i = 0; i < 4; ++i) {
            const int k = 228 * i + f.turn / 2;
            b.arc(0, -5, 17 + i * 6, 5 + i, k, 139, 2, p.bright, 212);
        }
    }
}
inline void glacier(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const float fall = 1.f - smooth(ramp(f.t, 538, 1080));
    const int outer = b.small ? 1 : 2;
    for (int j = 0; j <= 2 * outer; ++j) {
        const int i = j == 0 ? 0 : (j % 2 ? -1 : 1) * ((j + 1) / 2);
        const int rank = std::abs(i);
        const float pop = out(ramp(f.t, -30 + rank * 38, 135 + rank * 38)) * fall;
        const int h = scale(82 - rank * 16, pop);
        const int x = i * 13, y = 1 + rank;
        const int u = x + scale(i * 11 + (i ? 0 : 4), pop);
        spire(b, x, y, u, y - h, 10, p);
        if (!b.small && h > 9) {
            b.glow(u, y - h + 7, 25, 33, p.pale, 139);
            b.star(u, y - h + 2, 3, p.core);
            const int middle = x + (u - x) / 3;
            b.line(middle - 7, y - h / 3 - 4, middle + 3, y - h / 3 + 6, 1, p.pale, 211);
        }
    }
    b.ground();
    for (int side : {-1, 1}) {
        const int height = scale(23, out(ramp(f.t, 28, 273)) * fall);
        spire(b, side * 12, 3, side * 19, 3 - height, 6, p, 225);
    }
    if (!b.small) {
        for (int i = 0; i < 5; ++i) {
            const auto n = f.hash(i);
            const int x = (i % 2 ? 1 : -1) * (8 + pick(n, 40));
            const int y = -8 - scale(pick(n >> 7, 56), pulse(f.life));
            gem(b, x, y, 2, 5, p, 210);
        }
    }
}
// Slabs separate sideways, exposing the incandescent fault below them.
inline void rupture(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int height = scale(68, out(ramp(f.t, -20, 162)) * (1.f - smooth(ramp(f.t, 345, 919))));
    b.glow(0, -11, 151, 101, p.bright, 217);
    const int pieces = b.n(3, 2);
    for (int sign : {-1, 1}) {
        for (int j = pieces - 1; j >= 0; --j) {
            const int x = sign * (12 + j * 18);
            const int h = height * (7 - j * 2 + (sign < 0 ? 0 : 1)) / 8;
            const int wide = b.n(10, 12);
            const int stride = b.n(2, 1 + h / 8);
            for (int i = 0; i < h; i += stride) {
                const int offset = h - i;
                const int mid = x + sign * (i * (2 + j) / 9);
                const int shift = i < h * 2 / 3 ? 0 : sign * 3;
                const int r = std::min(wide, offset * 2);
                const int u = mid + shift - sign * r;
                const int v = -i;
                const int count = std::min(stride, offset);
                b.rect(mid + shift - r, v - count + 1, r * 2 + 1, count,
                       offset <= 5 ? p.bright : p.rim);
                if (!b.small) {
                    b.rect(u - (sign < 0 ? 8 : 0), v - count + 1, 9, count,
                           offset < 6 ? p.pale : p.shade);
                    if (offset > 7) {
                        b.rect(u - 1, v - count + 1, 3, count, i % 23 < 5 ? p.pale : p.mid, 243);
                    }
                } else {
                    b.rect(u - 1, v - count + 1, 3, count, p.bright, 220);
                }
            }
            if (h > 10 && !b.small) {
                const int cx = x + sign * (h * (2 + j) / 15);
                b.line(cx - 6, -h * 2 / 3 + 5, cx + 7, -h * 2 / 3 - 3, 2, p.mid);
                b.line(cx, -h * 2 / 3 + 1, cx + sign * 5, -h * 2 / 3 + 7, 1, p.pale);
            }
        }
    }
    b.glow(0, -9, 57, 61, p.bright, 233);
    if (!b.small) {
        for (int i = 0; i < 17; ++i) {
            const auto n = f.hash(i);
            const int x = (i % 2 ? 1 : -1) * (6 + pick(n, 51));
            const int y = -10 - scale(25 + pick(n >> 8, 59), pulse(std::min(1.f, f.life * 1.37f)));
            const int w = 3 + pick(n >> 16, 6);
            b.rect(x, y, w, w - 1, p.rim);
            b.rect(x, y, w, 2, p.bright);
            b.rect(x + w - 2, y + 1, 2, w - 2, p.shade);
        }
    }
}
inline void venom(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int count = b.n(8, 4);
    for (int i = 0; i < count; ++i) {
        const auto n = f.hash(i + 271);
        const int turn = f.turn * 2 + i * 314;
        const int x = pick(n, 48) - 24 + dx(turn, 6);
        const int y = -6 - scale(pick(n >> 8, 54), out(ramp(f.t, -18, 340))) + dy(turn, 6);
        const int r = mix(3, 8 + pick(n >> 16, 10), out(ramp(f.t, 0, 305)));
        b.oval(x, y, r, r, p.shade, 175);
        b.oval(x - 2, y - 2, r - 1, r - 1, p.mid, 184);
        if (!b.small) {
            b.arc(x - 1, y, r - 3, r - 4, 563, 245, 2, p.bright, 152);
        }
    }
    b.ground();
    // A skull coalesces out of the gas.
    const int y = -28 - scale(34, out(ramp(f.t, -6, 401))) + dy(f.turn * 2, 3);
    b.glow(0, y, 66, 67, p.bright, 205);
    b.oval(0, y, 15, 13, p.pale, 235);
    b.rect(-9, y + 7, 19, 10, p.pale, 235);
    for (int s : {-1, 1}) {
        b.oval(s * 7, y + 2, 4, 4, p.rim);
        b.line(s * 4, y, s * 11, y - 4, 3, p.rim);
        b.rect(4 * s - 1, y + 12, 2, 6, p.shade);
    }
    b.rect(-1, y + 6, 3, 3, p.rim);
    if (!b.small) {
        for (int i = 0; i < 5; ++i) {
            int x = (i % 2 ? 1 : -1) * (24 + pick(f.hash(i), 13));
            int v = -scale(78, f.cycle(i));
            b.ring(x, v, 3 + i % 2, 3 + i % 2, p.bright, 196);
            b.dot(x - 1, v - 2, p.core, 231, 2);
        }
    }
}
inline void radiance(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int w = 3 + scale(16, 1.f - smooth(f.life));
    b.glow(0, -55, 111, 185, p.mid, 216);
    b.rect(-w, -129, w * 2, 128, p.bright, 98);
    b.rect(-w / 3, -129, 1 + 2 * (w / 3), 128, p.pale, 155);
    const int y = -55 + dy(f.turn * 2, 4);
    const int angle = f.turn / 3;
    b.ring(0, y, 25, 25, p.bright, 211);
    if (!b.small) {
        b.ring(0, y, 29, 29, p.mid, 215);
        for (int i = 0; i < 12; ++i) {
            const int k = angle + i * 1024 / 12;
            b.line(dx(k, 30), y + dy(k, 30), dx(k, 38 + i % 2 * 5), y + dy(k, 38 + i % 2 * 5), 2,
                   p.pale, 221);
        }
        for (int i : {-1, 1}) {
            for (int j = 0; j < 4; ++j) {
                int x = i * (w + j * 7);
                b.rect(x, -97 + j * 12, 2, 100 - j * 12, p.bright, 164 - j * 26);
            }
        }
    }
    b.glow(0, y, 73, 73, p.pale, 203);
    b.taper(0, y - 39, 0, y, 0, 6, p.pale);
    b.taper(0, y, 0, -2, 6, 0, p.pale);
    b.rect(-29, y - 2, 59, 5, p.pale);
    b.rect(-1, y - 36, 3, 84, p.core);
    b.rect(-26, y, 53, 1, p.core);
}
inline void eclipse(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int y = -37 - dy(f.turn / 2, 6);
    const int r = 5 + scale(21, out(ramp(f.t, -16, 219)) * (1.f - smooth(ramp(f.t, 509, 1156))));
    b.glow(0, y, 138, 132, p.mid, 247);
    for (int i = 0; i < b.n(4, 1); ++i) {
        const int angle = f.turn * 2 + i * 173;
        b.arc(0, y, r + 8 + i * 5, r / 2 + i * 3, angle, 392, 2, p.bright, 175);
    }
    b.oval(0, y, r + 3, r + 3, p.mid, 203);
    b.oval(0, y, r + 1, r + 1, p.pale);
    b.oval(0, y, r, r, 0x090820);
    if (!b.small) {
        b.arc(-1, y, r, r, 609, 302, 2, p.core);
        b.arc(0, y, r - 4, r - 4, 109, 397, 2, p.shade, 175);
    }
    // Tilt the accretion disc over the dark core.
    const int count = b.n(51, 19);
    for (int i = 0; i < count; ++i) {
        const int x = (i - count / 2) * 2 * (r + 21) / count;
        const int v = y + 3 - x / 4 + dy(f.turn + i * 7, 2);
        b.rect(x, v - 2, b.n(3, 6), 6, p.mid, 184);
        b.rect(x, v, b.n(3, 6), 2, i % 8 == 0 ? p.core : p.pale, 240);
    }
}
inline void tide(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int x = mix(-25, 22, out(f.life));
    const float rise = .22f + .78f * out(ramp(f.t, 0, 265)) * (1.f - smooth(ramp(f.t, 433, 985)));
    const int h = scale(67, rise);
    const int step = b.n(1, 4);
    for (int i = 0; i < 86; i += step) {
        const int u = x + i - 46;
        const int height = 5 + scale(h, (1.f + wave(i * 9 - 256)) * .45f) + dy(f.turn * 3 + i * 31, 2);
        const int top = -height;
        b.rect(u, top, step, height, p.shade, 160);
        b.rect(u, top, step, height * 2 / 3, p.mid, 167);
        b.rect(u, top, step, 4 + height / 7, p.bright);
        b.rect(u, top - 1, step, 3, p.pale);
        if (!b.small) {
            b.rect(u, top + 13 + dy(i * 19, 4), 1, 2, p.bright, 137);
        }
    }
    if (b.small) {
        b.arc(x + 20, -h * 2 / 3, 23, 16, 553, 567, 4, p.pale, 231, 6);
    } else {
        const int y = -h * 2 / 3;
        for (int j = 0; j < 5; ++j) {
            b.arc(x + 19, y, 25 - j * 3, 18 - j * 2, 499, 664 - j * 42, 4,
                  j == 0   ? p.core
                  : j == 1 ? p.pale
                  : j == 2 ? p.bright
                           : p.mid,
                  234);
        }
        for (int j = 0; j < 14; ++j) {
            const int k = f.turn * 4 + j * 46;
            const int u = x + j * 6 - 42, v = -5 + dy(k, 4);
            b.oval(u, v, 6, 2 + j % 2, j % 4 ? p.pale : p.core, 219);
        }
    }
}
inline void cyclone(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int layers = b.n(8, 6);
    const int h = scale(86, .23f + .77f * out(ramp(f.t, 0, 211)));
    for (int i = 0; i < layers; ++i) {
        const int r = 8 + i * 38 / layers;
        const int y = -3 - i * h / layers;
        const int x = dx(f.turn * 2 + i * 62, r / 4);
        const int k = f.turn * 6 - i * 94;
        b.glow(x, y, r * 3, 21, p.mid, 120);
        b.arc(x, y, r, 4 + r / 7, k, 635, 3, p.bright, 215, b.small ? 9 : 0);
        if (!b.small) {
            b.arc(x, y - 2, r, 4 + r / 7, k + 287, 387, 1, p.core, 249);
            b.arc(x, y + 2, r + 4, 5 + r / 7, k - 108, 363, 1, p.mid, 154);
        }
    }
}
inline void paint(Brush& b, const Frame& f) {
    if (f.t < 0) {
        return charge(b, f);
    }
    b.alpha = scale(255, 1.f - smooth(ramp(f.t, int(f.entry.time.decay_ms - f.entry.time.impact_ms),
                                           int(f.entry.time.end_ms - f.entry.time.impact_ms))));
    const auto& p = f.p;
    const int radius = mix(13, 55, out(ramp(f.t, 0, 420)));
    b.glow(0, -2, 136, 23, p.mid, 214);
    b.ring(0, -1, radius, 3 + radius / 7, p.bright, scale(198, 1.f - f.life));
    b.ground();
    switch (f.cue.kind) {
    case Kind::inferno:
        inferno(b, f);
        break;
    case Kind::thunder:
        thunder(b, f);
        break;
    case Kind::glacier:
        glacier(b, f);
        break;
    case Kind::venom:
        venom(b, f);
        break;
    case Kind::radiance:
        radiance(b, f);
        break;
    case Kind::eclipse:
        eclipse(b, f);
        break;
    case Kind::tide:
        tide(b, f);
        break;
    case Kind::rupture:
        rupture(b, f);
        break;
    case Kind::cyclone:
        cyclone(b, f);
        break;
    default:
        break;
    }
    b.body();
    const int flash = scale(210, 1.f - ramp(f.t, 0, 92));
    b.glow(0, -18, 112, 104, p.pale, flash);
    scatter(b, f, 0, -16, 37, 6, 66, 32, f.life);
}
} // namespace recipes
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::elemental>(dst, c, budget, recipes::paint);
}
} // namespace rift::fx::library::elemental
