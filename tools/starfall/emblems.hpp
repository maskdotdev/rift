#pragma once
#include "../combat-fx/insignia.hpp"
#include "scenery.hpp"
#include <rift/fx/library.hpp>
namespace art::starfall {
namespace lib = rift::fx::library;
// Each skill button is a miniature of a chosen frame. Specify crop centre,
// width and time in effect coordinates, independent of device resolution.
struct Crop {
    int x, y, side;
    unsigned ms;
};
inline constexpr Crop crops[]{
    {0, -22, 73, 181},    {0, -22, 77, 133},     {0, -22, 72, 247},     {-9, -22, 59, 205},
    {-14, -22, 69, 145},  {0, -25, 52, 333},     {0, -24, 62, 110},     {0, -39, 101, 616},
    {-6, -50, 121, 407},  {0, -38, 117, 658},    {0, -54, 59, 719},     {0, -52, 91, 679},
    {0, -40, 107, 783},   {3, -33, 92, 612},     {0, -30, 113, 556},    {0, -39, 103, 678},
    {-48, -37, 52, 304},  {-46, -37, 53, 413},   {-47, -39, 77, 444},   {-47, -26, 61, 387},
    {-58, -25, 104, 234}, {-37, -47, 59, 355},   {-49, -56, 94, 489},   {-44, -77, 67, 574},
    {-13, -22, 97, 406},  {0, -44, 135, 813},    {-37, -62, 129, 1067}, {0, -42, 95, 1657},
    {0, -26, 115, 1640},  {-24, -36, 119, 1034}, {0, -48, 124, 441},    {0, -42, 107, 840},
    {-4, -51, 138, 1898}, {-7, -83, 109, 2118},  {0, -23, 80, 612},     {0, -18, 61, 411},
    {0, -23, 68, 521},    {0, -53, 63, 728},     {0, -51, 31, 176},     {0, -26, 70, 275},
    {0, -51, 30, 1260},   {0, -11, 56, 833},     {0, -29, 84, 645},     {0, -59, 59, 772},
    {0, -20, 48, 624},    {0, -37, 69, 685},     {5, -31, 69, 546},     {2, -37, 113, 699},
    {0, -22, 93, 718},    {0, -42, 140, 889}};
static_assert(std::size(crops) == lib::catalog.size());
// Small silhouettes read more clearly than full weather fields and
// narrow flight paths at 26 pixels. These overrides use the same palette.
inline bool symbol(Pad s, const lib::Entry& e) {
    using K = lib::Kind;
    const auto& p = e.palette;
    auto arrow = [&](int x, int y, Ink face, int n) {
        s.line(x, y, x + n, y - n, p.mid);
        s.line(x + 1, y, x + n + 1, y - n, face);
        s.poly({{x + n + 2, y - n - 2}, {x + n + 1, y - n + 4}, {x + n - 4, y - n - 1}}, p.bright);
        s.line(x + n + 2, y - n - 2, x + n - 3, y - n - 1, p.core);
        s.line(x + 1, y - 1, x, y - 5, face);
        s.line(x + 2, y - 2, x + 5, y, face);
    };
    switch (e.kind) {
    case K::arrow:
        arrow(-8, 8, p.pale, 15);
        break;
    case K::volley:
        arrow(-9, 4, p.bright, 9);
        arrow(-3, 9, p.bright, 10);
        arrow(-8, 9, p.core, 16);
        break;
    case K::lance:
        s.poly({{-9, 8}, {-4, -2}, {9, -10}, {3, 2}}, p.mid);
        s.poly({{-7, 7}, {-2, -2}, {9, -10}, {0, 0}}, p.pale);
        s.line(-8, 8, 9, -10, p.core);
        s.line(-9, 4, -5, -3, p.bright);
        star(s, 3, -2, 2, p.core);
        break;
    case K::fireball:
    case K::meteor: {
        int sign = e.kind == K::meteor ? -1 : 1;
        s.poly({{-10, -10 * sign},
                {-1, -7 * sign},
                {-3, -9 * sign},
                {5, -3 * sign},
                {8, 3 * sign},
                {-1, 8 * sign},
                {-7, 3 * sign},
                {-4, 2 * sign},
                {-9, -4 * sign},
                {-6, -3 * sign}},
               p.mid);
        s.poly({{-7, -7 * sign}, {4, -1 * sign}, {5, 7 * sign}, {-2, 4 * sign}}, p.bright);
        s.oval(3, 3 * sign, 6, 6, p.bright);
        s.oval(3, 3 * sign, 4, 4, sign == 1 ? p.pale : p.rim);
        if (sign == 1) {
            s.oval(4, 3, 2, 3, p.core);
        } else {
            s.chain({{2, -7}, {3, -4}, {6, -2}, {2, -3}, {1, 0}}, p.mid);
            s.box(3, -3, 2, 2, p.pale);
        }
        break;
    }
    case K::missile:
        for (int i : {-1, 0, 1}) {
            s.chain({{-10, 7}, {-4, 5 + i * 3}, {3, 1 + 5 * i}, {8, -2 + 6 * i}}, p.mid);
            s.oval(6 - std::abs(i) * 3, -1 + 6 * i, 3, 3, p.bright);
            star(s, 6 - std::abs(i) * 3, -1 + 6 * i, 3, p.core);
        }
        break;
    case K::chain:
        s.chain({{-10, 7}, {-4, -4}, {-1, 2}, {4, -7}, {6, -4}, {10, -7}}, p.core);
        s.chain({{-10, 8}, {-4, -2}, {-1, 4}, {4, -5}, {6, -2}, {10, -6}}, p.bright);
        for (int i : {-1, 1}) {
            star(s, i * 7, -i * 4, 3, p.pale);
        }
        break;
    case K::rain:
        for (int i = -1; i <= 1; ++i) {
            const int x = i * 6, y = i == 0 ? 3 : -2;
            s.poly({{x + 2, y - 8}, {x + 2, y}, {x - 2, y + 3}, {x - 3, y}}, p.bright);
            s.line(x + 1, y - 6, x - 2, y, p.pale);
            s.dot(x - 1, y + 1, p.core);
        }
        s.line(-6, 8, -2, 7, p.bright);
        s.line(2, 7, 6, 8, p.bright);
        break;
    case K::storm:
        s.oval(-4, -5, 5, 3, p.mid);
        s.oval(1, -6, 5, 4, p.bright);
        s.oval(6, -4, 4, 3, p.mid);
        s.line(-9, -3, 9, -3, p.mid);
        s.poly({{0, -4}, {6, -4}, {1, 1}, {5, 1}, {-5, 10}, {-1, 3}, {-5, 3}}, p.pale);
        s.chain({{3, -4}, {-2, 2}, {3, 2}, {-5, 10}}, p.core);
        break;
    case K::snow:
        for (int i = 0; i < 6; ++i) {
            double k = i * 1.04719755;
            auto x = [&](int r, int v) { return rnd(r * std::sin(k) + v * std::cos(k)); };
            auto y = [&](int r, int v) { return rnd(r * std::cos(k) - v * std::sin(k)); };
            s.line(0, 0, x(10, 0), y(10, 0), p.pale);
            for (int sign : {-1, 1}) {
                s.line(x(4, 0), y(4, 0), x(7, 3 * sign), y(7, 3 * sign), p.bright);
            }
        }
        s.oval(0, 0, 2, 2, p.core);
        break;
    case K::wind:
        s.chain({{-9, -3}, {2, -3}, {5, -6}, {3, -8}, {0, -8}, {-1, -6}}, p.pale);
        s.chain({{-10, 0}, {7, 0}, {9, -2}, {8, -4}, {7, -4}}, p.core);
        s.chain({{-6, 3}, {4, 3}, {7, 5}, {6, 8}, {3, 8}, {2, 6}}, p.bright);
        s.line(-7, 1, 6, 1, p.mid);
        break;
    case K::fog:
        for (int i = 0; i < 5; ++i) {
            s.box(-8 + (i % 2) * 3, -6 + i * 3, 13 + i % 3, 1, i % 2 ? p.bright : p.pale);
            s.box(-11 + i % 3, -6 + i * 3, 2, 1, p.mid);
        }
        break;
    case K::fireflies:
    case K::petals:
        for (int j = 0; j < 5; ++j) {
            const int x = j == 0 ? 0 : j == 1 ? -6 : j == 2 ? 7 : j == 3 ? 5 : -6;
            const int y = j == 0 ? 0 : j == 1 ? 6 : j == 2 ? 4 : j == 3 ? -7 : -5;
            if (e.kind == K::fireflies) {
                s.halo(x, y, 6, 6, p.mid, .62);
                s.oval(x, y, j ? 1 : 2, j ? 1 : 2, p.bright);
                star(s, x, y, j ? 1 : 3, p.pale);
            } else {
                s.poly({{x - 2, y + 3}, {x - 2, y - 1}, {x + 2, y - 3}, {x + 3, y}, {x + 1, y + 2}},
                       p.mid);
                s.line(x - 2, y + 1, x + 1, y - 2, p.bright);
                s.dot(x, y - 2, p.pale);
            }
        }
        break;
    case K::aurora:
        for (int i = -9; i <= 9; ++i) {
            int y = rnd(3 * std::sin(i * .4));
            s.line(i, y - 7, i, y, p.shade);
            s.line(i, y - 4, i, y, p.mid);
            s.line(i, y - 2, i, y, p.bright);
            s.dot(i, y, p.pale);
        }
        star(s, -5, 6, 2, p.pale);
        break;
    case K::regen:
        s.box(-3, -8, 7, 17, p.mid);
        s.box(-8, -3, 17, 7, p.mid);
        s.box(-1, -7, 3, 15, p.pale);
        s.box(-7, -1, 15, 3, p.pale);
        star(s, 6, -6, 2, p.core);
        star(s, -6, 7, 1, p.core);
        break;
    case K::coins:
        for (int i = 0; i < 4; ++i) {
            const int y = 7 - i * 3;
            s.oval(-2, y, 7, 3, p.shade);
            s.oval(-2, y - 1, 7, 2, p.bright);
            s.box(-6, y, 2, 2, p.pale);
        }
        s.oval(4, -3, 5, 6, p.shade);
        s.oval(4, -4, 5, 6, p.bright);
        s.oval(4, -4, 3, 4, p.mid);
        s.box(3, -7, 2, 6, p.pale);
        star(s, -6, -6, 2, p.core);
        break;
    case K::xp:
        for (int j : {-1, 1}) {
            s.chain({{j * 9, -5}, {j * 8, 1}, {j * 4, 5}, {0, 6}}, p.bright);
            s.oval(j * 7, -4, 3, 3, p.mid);
            star(s, j * 7, -4, 1, p.pale);
        }
        s.oval(0, 4, 5, 5, p.bright);
        star(s, 0, 4, 4, p.core);
        break;
    default:
        return false;
    }
    return true;
}

inline void emblem(Pad s, const lib::Entry& e) {
    const auto& p = e.palette;
    constexpr int side = 26;
    Ink bg[side][side]{};
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const int d = std::min({x, y, 25 - x, 25 - y});
            const int corners = std::min(x, 25 - x) + std::min(y, 25 - y);
            if (corners < 3) {
                continue;
            }
            const double r = std::hypot(x - 12.5, y - 12.5);
            const double tint = std::max(0., 1. - r / 16.);
            auto ink = mix(0x0d1128, p.shade, .07 + .44 * tint);
            if (d == 0 || corners == 3) {
                ink = mix(0x222740, p.bright, .43);
            }
            if ((d == 1 && (x < 4 || y > 21)) || corners == 4) {
                ink = mix(0x121729, p.shade, .46);
            }
            s.dot(x, y, ink);
            bg[y][x] = ink;
        }
    }
    if (symbol(s.shift(13, 13), e)) {
        return;
    }
    std::array<rift::fx::Mark, lib::full_marks> scratch;
    const auto crop = crops[size_t(e.kind)];
    const auto sample = lib::sample(scratch, lib::cast(e.kind, crop.ms, 20194));
    if (sample.omitted) {
        std::abort();
    }
    constexpr int size = 22, N = 5, dim = N * size;
    Ink hi[dim][dim]{};
    for (int y = 0; y < dim; ++y) {
        for (int x = 0; x < dim; ++x) {
            hi[y][x] = bg[y / N + 2][x / N + 2];
        }
    }
    const double factor = double(dim) / crop.side;
    for (auto m : sample.marks) {
        const int cx = rnd((m.x - crop.x) * factor + dim / 2),
                  cy = rnd((m.y - crop.y) * factor + dim / 2);
        const int w = std::max(2, rnd(m.w * factor)), h = std::max(2, rnd(m.h * factor));
        for (int y = std::max(0, cy); y < std::min(dim, cy + h); ++y) {
            for (int x = std::max(0, cx); x < std::min(dim, cx + w); ++x) {
                double a = m.alpha / 255.;
                if (m.light) {
                    const double dx = (x - cx + .5) * 2 / w - 1., dy = (y - cy + .5) * 2 / h - 1.;
                    a *= std::pow(std::max(0., 1. - dx * dx - dy * dy), 4.) * .73;
                }
                hi[y][x] = mix(hi[y][x], m.rgb, a);
            }
        }
    }
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            int sum[3]{}, peak = 0;
            Ink best = 0;
            for (int j = 0; j < N; ++j) {
                for (int i = 0; i < N; ++i) {
                    const auto z = hi[y * N + j][x * N + i];
                    int lum = 0;
                    for (int k = 0; k < 3; ++k) {
                        const int value = int((z >> (k * 8)) & 255u);
                        sum[k] += value;
                        lum += value;
                    }
                    if (lum > peak) {
                        best = z;
                        peak = lum;
                    }
                }
            }
            Ink mean = 0;
            for (int k = 0; k < 3; ++k) {
                mean |= uint32_t(sum[k] / (N * N)) << (k * 8);
            }
            s.dot(x + 2, y + 2, mix(mean, best, .58));
        }
    }
}
inline void wordmark(Pad s) {
    static constexpr int rows[][11]{
        {62, 99, 97, 112, 60, 30, 7, 3, 67, 99, 62},    // S
        {127, 107, 73, 8, 8, 8, 8, 8, 8, 8, 28},        // T
        {8, 12, 12, 20, 22, 22, 34, 63, 35, 35, 119},   // A
        {124, 50, 51, 51, 50, 60, 54, 51, 51, 51, 115}, // R
        {127, 51, 49, 48, 52, 60, 52, 48, 48, 48, 120}, // F
        {120, 48, 48, 48, 48, 48, 48, 48, 49, 51, 127}  // L
    };
    int pos = 0;
    for (int ch : {0, 1, 2, 3, 4, 2, 5, 5}) {
        for (int y = 0; y < 11; ++y) {
            for (int x = 0; x < 7; ++x) {
                if (rows[ch][y] & (64 >> x)) {
                    s.dot(pos + x, y + 1, 0x6b475b);
                    s.dot(pos + x, y, mix(0xffffe9, 0xffc279, .09 * y));
                }
            }
        }
        pos += 9;
    }
    auto badge = s.shift(91, 6);
    for (int i = 0; i < 4; ++i) {
        int x = (i == 0 ? 1 : i == 1 ? -1 : 0), y = (i == 2 ? 1 : i == 3 ? -1 : 0);
        badge.poly(
            {{x * 11, y * 11}, {x * 3 + y * 3, y * 3 + x * 3}, {0, 0}, {x * 3 - y * 3, y * 3 - x * 3}},
            i % 2 ? filigree : gold);
        badge.line(0, 0, x * 10, y * 10, 0xffffda);
    }
    badge.chain({{0, -7}, {7, 0}, {0, 7}, {-7, 0}, {0, -7}}, filigree);
    badge.oval(0, 0, 3, 3, teal);
    star(badge, 0, 0, 2, surf);
    badge.dot(-7, -6, filigree);
    badge.dot(7, 6, filigree);
}
inline void emblems() {
    // Share Rift's original five-by-seven lettering, white pixel and falloff.
    type();
    for (int y = 20; y < 72; ++y) {
        for (int x = 576; x < 768; ++x) {
            if (x >= 654 && x < 702 && y < 68) {
                image[y][x] = image[y + 6][x];
            } else if (x < 708 || y < 25 || x > 713 || y > 30) {
                image[y][x] = {};
            }
        }
    }
    for (int y = 72; y < 288; ++y) {
        for (int x = 576; x < 768; ++x) {
            image[y][x] = {};
        }
    }
    wordmark({0, 472, 150, 40, 4, 484});
    for (size_t i = 0; i < lib::catalog.size(); ++i) {
        int x = 578 + int(i % 7) * 27, y = 72 + int(i / 7) * 27;
        emblem({x, y, 26, 26, x, y}, lib::catalog[i]);
    }
}
} // namespace art::starfall
