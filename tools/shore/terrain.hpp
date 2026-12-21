#pragma once
#include "../../examples/shore/ford.hpp"
#include "../combat-fx/art.hpp"

namespace art::ford_art {
constexpr Pad world{0, 0, ford::width, ford::height, 0, 0};
inline double hash(int x, int y) {
    uint32_t n = uint32_t(x) * 0x9e3779b9u + uint32_t(y) * 0x61c88647u + uint32_t(x * y) * 0xac48bu;
    n = (n ^ (n >> 16)) * 0x45d9f3bu;
    return double((n ^ (n >> 16)) & 65535u) / 65535.;
}
inline double noise(double x, double y) {
    const int a = int(std::floor(x)), b = int(std::floor(y));
    const auto smooth = [](double t) { return t * t * (3 - 2 * t); };
    const double u = smooth(x - a), v = smooth(y - b);
    return std::lerp(std::lerp(hash(a, b), hash(a + 1, b), u),
                     std::lerp(hash(a, b + 1), hash(a + 1, b + 1), u), v);
}
inline double path(int x) {
    return x < 212 ? 198 - 33 * std::sin((212 - x) * .022) + 5 * std::sin(x * .044)
                   : 190 + 36 * std::sin((x - 410) * .019) - 5 * std::sin(x * .056);
}
inline void ground() {
    for (int y = 0; y < ford::height; y++) {
        const auto banks = ford::banks(y);
        for (int x = 0; x < ford::width; x++) {
            const double patches = noise(x / 33., y / 26.) * .6 + noise(x / 13., y / 12.) * .3 +
                                   noise(x / 6., y / 5.) * .1;
            const double seed = hash(x, y), tuft = noise(x / 2., y / 2.);
            const int shore = std::max(banks.west - x, x - banks.east);
            // Broken bands of grass, straw and a winding footpath.
            const double p = std::abs(y - path(x)) + (patches - .5) * 20 + (seed - .5) * 4;
            const double sun = noise(x / 105., y / 85.);
            const double t = std::floor((patches + tuft * .24 + sun * .45 + seed * .09) * 12.) / 12.;
            Ink green = t < .79    ? mix(0x0d3942, 0x38734e, (t - .28) * 1.96)
                        : t < 1.03 ? mix(0x38734e, 0x73a34e, (t - .79) * 4.16)
                                   : mix(0x73a34e, 0xc2cc68, (t - 1.03) * 2.6);
            if (p < 15) {
                const auto dirt = mix(0xa46f49, 0xe6bd78, patches * .65 + tuft * .35);
                green = mix(green, dirt, (15 - p) * .17);
            }
            if (shore < 6) {
                green = mix(green, 0xe5bc77, (6 - shore) * .16);
            }
            if (shore < 2) {
                green = mix(0xc98d52, 0xfce1a1, seed * .8);
            }
            world.dot(x, y, green);
        }
    }
    for (int i = 0; i < 14200; i++) {
        const int x = pick(640), y = pick(384);
        if (std::abs(y - path(x)) < 13 || ford::water_at(x, y)) {
            continue;
        }
        const auto g = world.get(x, y);
        const bool shade = pick(5) < 2;
        const auto ink = mix(g, shade ? 0x113d38 : 0xd4e462, .17 + .08 * pick(3));
        world.line(x, y, x + pick(3), y - 1 - pick(3), ink);
        if (pick(3) == 0) {
            world.line(x - 1, y, x - 2, y - 1 - pick(2), ink);
        }
    }
    for (int i = 0; i < 1600; i++) {
        const int x = pick(640), y = pick(384);
        if (ford::water_at(x, y)) {
            continue;
        }
        const bool track = std::abs(y - path(x)) < 14;
        const int r = pick(3) + 1;
        if (track) {
            world.box(x, y, r + 1, 1, 0x966949);
            world.box(x, y - 1, r, 1, pick(2) ? 0xefcb8d : 0xca9158);
        } else if (pick(5) == 0) {
            const Ink petals[]{0xffba4d, 0xfff0ae, 0xd59bf1, 0xf57a51};
            const auto color = petals[pick(4)];
            for (int j = 0; j < 3; j++) {
                auto a = world.shift(x + pick(11), y + pick(8));
                a.box(0, 0, 2, 2, 0x436837);
                a.box(0, -2, 2, 2, color);
                a.dot(0, -2, 0xfff6c6);
            }
        }
    }
}
inline void channel(bool rich) {
    static ford::Map depth;
    ford::mask(depth);
    for (int y = 0; y < ford::height; y++) {
        for (int x = 0; x < ford::width; x++) {
            const int d = depth[y * ford::width + x];
            if (!d) {
                continue;
            }
            const double shift = noise(x / 27., y / 20.);
            const double sand = noise(x / 4., y / 4.) - .5;
            const double sheen =
                noise(x / 24. + .4 * shift, y / 5.) * .65 + noise(x / 9., y / 2.) * .35;
            Ink sea;
            if (!rich) {
                sea = mix(0x154157, 0x266875, shift);
                if (d <= 2) {
                    sea = mix(sea, 0x76b3a4, d == 1 ? .76 : .27);
                }
            } else {
                const double t =
                    std::max(0., d - 2. + std::min(d, 12) * (shift - .5) * 1.6 + sand * 2.);
                sea = t < 6    ? mix(0x8eeaca, 0x30c7b1, t / 6)
                      : t < 16 ? mix(0x30c7b1, 0x1098a6, (t - 6) / 10)
                      : t < 32 ? mix(0x1098a6, 0x08608a, (t - 16) / 16)
                               : mix(0x08608a, 0x123d6f, (t - 32) / 23);
                sea = mix(sea, sheen > .49 ? 0x80fff2 : 0x0d2967, std::abs(sheen - .49) * .36);
                if (d < 12) {
                    sea = mix(sea, 0xfff2bd, (hash(x, y) * .16) * (1. - d * .08));
                }
                if (d == 1) {
                    sea = mix(sea, 0xe8ffde, .58 + .22 * shift);
                }
                if (d == 2 && shift > .62) {
                    sea = mix(sea, 0xecfff0, .36);
                }
                if (d == 4 && noise(x / 12., y / 11.) > .65) {
                    sea = mix(sea, 0xbbfff1, .38);
                }
                if (d > 11 && sheen > .73) {
                    sea = mix(sea, 0x7cffee, (sheen - .73) * .8);
                }
            }
            world.dot(x, y, sea);
        }
    }
    if (!rich) {
        return;
    }
    for (int i = 0; i < 950; i++) {
        const int x = pick(640), y = pick(384);
        const auto d = depth[y * 640 + x];
        if (d < 5 || d > 23) {
            continue;
        }
        const int size = 1 + pick(4);
        const auto sea = world.get(x, y);
        const auto stone = mix(sea, 0x1e5360, .35);
        world.oval(x, y, size, (size + 1) / 2, stone);
        world.oval(x - 1, y - 1, size - 1, size / 2, mix(stone, 0xb8cd8d, .36));
        world.line(x - size, y - 1, x - 1, y - size / 2 - 1, mix(sea, 0xb3fac6, .52));
    }
}
inline void dock() {
    auto p = world.shift(ford::pier_start, ford::pier_y);
    constexpr int end = ford::pier_end - ford::pier_start;
    p.box(0, -11, end, 23, 0x432b2c);
    p.box(1, 8, end, 5, 0x55312a);
    p.box(0, 12, end, 1, 0x301d27);
    for (int x = 0; x < end - 2; x += 5) {
        auto t = p.shift(x, -10 + pick(2));
        const auto board = mix(0xae623c, 0xdd9050, pick(6) * .2);
        t.box(0, 0, 5, 20, board);
        t.box(0, 19, 5, 2, 0x8b4d30);
        t.box(0, 0, 1, 20, 0x6c3931);
        t.box(1, 0, 4, 1, 0xf5bd70);
        t.box(1, 1, 1, 18, mix(board, 0xffdc8e, .52));
        t.box(3, 3 + pick(8), 1, 3 + pick(5), mix(board, 0x703832, .45));
        t.dot(2, 2, 0x61404a);
        t.dot(2, 16, 0x61404a);
    }
    for (int x : {6, 34, 57, 77}) {
        for (int y : {-10, 11}) {
            auto a = p.shift(x, y);
            a.box(-3, -5, 7, 9, 0x3f2d2c);
            a.box(-2, -4, 5, 7, 0x975335);
            a.box(-1, -4, 1, 7, 0xd78840);
            a.oval(0, -5, 4, 3, 0x382c30);
            a.oval(0, -5, 3, 2, 0xefa75b);
            a.oval(0, -5, 1, 1, 0x975335);
            a.line(-2, -1, 2, 0, 0xd7bb78);
            a.line(-2, -2, 2, -1, 0xffde9e);
        }
    }
    // Rope sags between the rear posts.
    for (int x = 6; x < 77; x++) {
        const int a = x < 34 ? 6 : x < 57 ? 34 : 57, b = x < 34 ? 34 : x < 57 ? 57 : 77;
        int y = -14 + rnd(5 * std::sin((x - a) * 3.14159265 / (b - a)));
        p.dot(x, y, 0x795234);
        p.dot(x, y - 1, 0xffdb8c);
    }
}
} // namespace art::ford_art
