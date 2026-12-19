#pragma once
#include "shrine.hpp"

namespace art {
// Eight small loops share the unused strip to the right of the landscape.
// The spell itself is sampled live and never drawn into the atlas.
inline void keeper(int frame) {
    const Surface s{1921 + 23 * 3, frame * 144 + 46 * 3, 3, -23, 18, -46, 1};
    constexpr RGB black = 0x080c22, deep = 0x12233e, teal = 0x17606b, cloth = 0x22928f;
    constexpr RGB ice = 0x70d7c2, leather = 0x693744, brass = 0xe0a257;
    const double turn = frame * .78539816;
    const int bob = frame >= 3 && frame <= 6 ? 1 : 0;
    for (int x : {-5, 3}) {
        s.box(x - 2, -10, 6, 11, black);
        s.box(x + 2, -3, 4, 4, black);
        s.box(x - 1, -5, 4, 4, leather);
        s.box(x - 1, -5, 4, 1, brass);
        s.box(x + 2, -2, 3, 1, bronze);
    }
    // Woven mantle. The wave travels from shoulder to hem.
    for (int u = 0; u < 20; ++u) {
        const int x = -u - 2;
        const int y = -24 + u / 2 + rnd((u + 1.) * .18 * std::sin(turn - .33 * u));
        const int fall = 19 - u / 3 - std::max(0, u - 13) + (u % 4 == 1 ? 1 : 0);
        s.box(x, y - 1, 1, fall + 2, black);
        s.box(x, y, 1, fall - 1, deep);
        s.box(x, y, 1, fall / 2 + 1, teal);
        s.box(x, y, 1, 1 + (u % 3), cloth);
        s.dot(x, y - 1, ice);
        if (u > 2) {
            s.dot(x, y + fall - 3, bronze);
            s.dot(x, y + fall - 4, brass);
        }
    }
    s.polygon({{-6, -23}, {5, -23}, {9, -5}, {3, -3}, {-10, -5}}, black);
    s.polygon({{-4, -22}, {4, -22}, {6, -7}, {-7, -6}}, 0x292946);
    s.polygon({{-2, -19}, {2, -19}, {4, -5}, {-2, -5}}, 0x65344b);
    s.line(2, -19, 4, -6, brass);
    s.box(-6, -14, 12, 3, leather);
    s.box(-5, -14, 11, 1, bronze);
    s.box(1, -14, 3, 3, brass);
    s.dot(2, -13, black);
    s.box(-6, -13, 4, 5, black);
    s.box(-5, -13, 3, 3, bronze);
    s.dot(-4, -12, brass);
    // Arm, gauntlet and a forked lantern staff.
    s.line(12, 0, 15, -30, black);
    s.line(13, 0, 16, -30, bronze);
    s.line(14, -1, 17, -30, black);
    s.line(16, -26, 13, -30, brass);
    s.line(16, -26, 18, -30, brass);
    s.box(15, -27, 3, 2, brass);
    s.line(4, -20, 9, -17, black);
    s.box(5, -19, 9, 5, black);
    s.box(5, -18, 8, 3, teal);
    s.box(6, -18, 7, 1, ice);
    s.box(11, -19, 2, 5, brass);
    s.box(13, -18, 4, 3, leather);
    s.box(13, -18, 4, 1, brass);
    const int y = -23 + bob;
    // Cowl and gilded brim.
    s.polygon({{-9, y - 3},
               {-7, y - 11},
               {-12, y - 15},
               {-3, y - 16},
               {4, y - 13},
               {10, y - 4},
               {8, y + 2},
               {-4, y + 3}},
              black);
    s.polygon({{-8, y - 3},
               {-6, y - 11},
               {-10, y - 14},
               {-3, y - 15},
               {3, y - 12},
               {7, y - 7},
               {2, y - 8},
               {-3, y}},
              teal);
    s.line(-9, y - 14, -3, y - 15, ice);
    s.line(-3, y - 15, 3, y - 12, cloth);
    s.line(-6, y - 11, -1, y - 12, cloth);
    s.line(-8, y - 4, -2, y - 9, cloth);
    s.line(-2, y - 9, 5, y - 9, brass);
    s.line(5, y - 9, 9, y - 5, brass);
    s.line(-2, y - 9, -4, y - 2, brass);
    s.dot(1, y - 4, 0xc3ffff);
    s.box(5, y - 5, 2, 2, 0xbafff9);
    s.box(6, y - 4, 1, 1, ice);
    s.polygon({{-9, y - 3}, {-3, y}, {7, y - 1}, {7, y + 3}, {0, y + 5}, {-9, y + 1}}, teal);
    s.line(-6, y - 2, -1, y + 1, ice);
    s.line(-1, y + 1, 6, y, cloth);
    s.box(-1, y + 2, 3, 3, brass);
    s.dot(0, y + 3, candle);
    s.line(-10, y - 14, -12, y - 12, brass);
    s.box(-13, y - 12, 2, 3, gold);
}

inline void torch_fire(int frame) {
    const Surface s{16 * 3 + frame * 96, 1152 + 27 * 3, 3, -14, 14, -26, 1};
    for (int i = 0; i < 7; ++i) {
        const double a = frame * .785398 + i * 2.4;
        const int h = 9 - std::abs(i - 3) + rnd(3 * std::cos(a)) + (i == 3 ? 9 : 0);
        for (int j = 0; j < h; ++j) {
            const int x = (i - 3) * 2 + rnd(std::sin(a + j * .35) * j / 5.);
            const int r = 1 + (h - j) / 5;
            s.box(x - r, -j, r * 2 + 1, 1, 0xce3527);
            s.box(x - r + 1, -j, 2 * r - 1, 1, 0xff7913);
            if (j < h / 2) {
                s.dot(x, -j, 0xffed7d);
            }
        }
    }
    s.ellipse(0, -2, 7, 2, 0xffad24);
    s.ellipse(0, -2, 5, 2, 0xfff2a1);
    s.line(0, -2, rnd(std::sin(frame * .785398) * 2), -9, 0xffed7d);
}

inline void icons() {
    for (int i = 0; i < 8; ++i) {
        keeper(i);
        torch_fire(i);
    }
    // Three 24 x 24 spell icons, painted at a common baseline.
    const Surface fire{808, 1192, 3, -12, 11, -12, 11};
    fire.polygon({{-10, 2},
                  {-9, -6},
                  {-6, -1},
                  {-2, -4},
                  {0, -11},
                  {5, -7},
                  {5, -1},
                  {9, -5},
                  {10, 2},
                  {7, 8},
                  {2, 10},
                  {-4, 9}},
                 0xd42e2c);
    fire.polygon(
        {{-8, 2}, {-7, -2}, {-5, 1}, {1, -7}, {4, -2}, {4, 2}, {8, -1}, {7, 6}, {3, 9}, {-3, 9}},
        0xff7715);
    fire.polygon({{-5, 5}, {-4, 1}, {-2, 3}, {1, -3}, {4, 4}, {5, 6}, {2, 10}, {-2, 10}}, 0xffc737);
    fire.polygon({{-3, 7}, {1, 2}, {3, 7}, {1, 10}, {-1, 10}}, 0xfff8a4);
    fire.box(-8, -9, 2, 3, 0xffc737);
    fire.dot(7, -8, 0xffc737);
    const Surface storm{888, 1192, 3, -12, 11, -12, 11};
    storm.polygon({{2, -10}, {9, -10}, {3, -2}, {10, -2}, {-5, 11}, {-2, 2}, {-10, 2}}, 0x5049bb);
    storm.polygon({{1, -11}, {8, -11}, {0, -1}, {8, -1}, {-6, 10}, {-2, 1}, {-9, 1}}, 0x35c4ff);
    storm.polygon({{3, -10}, {6, -10}, {-2, 0}, {5, 0}, {-4, 7}, {0, 1}, {-6, 1}}, 0xdbfffc);
    storm.line(-9, -7, -5, -7, 0x9bffff);
    storm.line(-7, -9, -7, -5, 0x9bffff);
    storm.line(5, 7, 9, 7, 0x9bffff);
    storm.line(7, 5, 7, 9, 0x9bffff);
    const Surface gate{968, 1192, 3, -12, 11, -12, 11};
    gate.ellipse(0, 0, 9, 9, 0x521d8c);
    gate.ellipse(0, 0, 7, 7, 0x1b1239);
    for (int i = 0; i < 200; ++i) {
        const double a = i * .06, r = 10 - i / 22.;
        const int x = rnd(r * std::cos(a)), y = rnd(r * std::sin(a));
        gate.box(x - 1, y, 3, 2, 0xa43bed);
        gate.dot(x, y, 0xffb1fb);
    }
    gate.line(4, -6, 10, -6, 0xffdffe);
    gate.line(7, -9, 7, -3, 0xffdffe);
    // A separate crescent lets the camera frame it above the peaks on a phone.
    const Surface moon{1440, 1230, 2, -18, 18, -18, 18};
    for (int y = -18; y <= 18; ++y) {
        for (int x = -18; x <= 18; ++x) {
            const int d = x * x + y * y, inner = (x - 6) * (x - 6) + (y + 5) * (y + 5);
            if (d < 289 && inner >= 240) {
                moon.dot(x, y, d > 250 ? 0xb1d6ef : inner < 310 ? 0xc7dbeb : 0xf1f4eb);
            }
        }
    }
    // A soft grayscale falloff and a surrounded white texel.
    for (int y = 0; y < 112; ++y) {
        for (int x = 0; x < 112; ++x) {
            const double d = std::max(0., 1 - std::hypot(x - 55.5, y - 55.5) / 55.5);
            texel(1928 + x, 1160 + y, 0xffffff, rnd(255 * d * d));
        }
    }
    for (int y = 1160; y < 1176; ++y) {
        for (int x = 1880; x < 1896; ++x) {
            texel(x, y, 0xffffff);
        }
    }
}
} // namespace art
