#pragma once
#include "../../examples/shore/sheet.hpp"
#include "../starfall/actors.hpp"
#include "terrain.hpp"

namespace art::ford_art {
inline Pad sprite(ford::Cut s) {
    return {s.x, s.y, s.w, s.h, s.x + s.w / 2, s.y + s.h - 1};
}
inline void leaves(Pad p, int r, int ry, Ink low, Ink mid, Ink high) {
    // Branches in one tuft share a light direction.
    p.oval(0, 0, r, ry, low);
    for (int i = 0; i < r * 2; i++) {
        double a = i * 3.14159265 / r;
        const auto x = rnd((r - 1) * std::cos(a)), y = rnd((ry - 1) * std::sin(a));
        p.oval(x, y, 2 + pick(3), 2 + pick(2), low);
    }
    for (int y = ry; y >= -ry; y -= 2) {
        const int width = rnd(r * std::sqrt(std::max(0., 1. - double(y * y) / (ry * ry + .1))));
        for (int x = -width; x <= width; x += 2 + pick(4)) {
            auto t = p.shift(x, y);
            double k = std::clamp(.46 - .22 * x / r - .45 * y / ry + .06 * (pick(7) - 3), 0., 1.);
            Ink c = k > .58 ? mix(mid, high, (k - .58) * 2.38) : mix(low, mid, k * 1.72);
            t.oval(0, 0, 2 + pick(3), 1 + pick(3), c);
            t.line(0, 0, 2, -3, c);
            if (k > .58 || pick(5) == 0) {
                t.line(-2, -1, 0, -2, mix(c, high, .65));
                t.dot(2, 0, mix(c, high, .38));
            }
        }
    }
}
inline void bole(Pad p) {
    p.poly({{-14, 1},
            {-8, -6},
            {-5, -18},
            {-7, -50},
            {6, -55},
            {5, -30},
            {8, -9},
            {15, 1},
            {5, -1},
            {1, 1},
            {-4, -2}},
           0x231b2a);
    p.poly({{-11, 0},
            {-6, -7},
            {-4, -22},
            {-5, -49},
            {3, -42},
            {3, -18},
            {5, -5},
            {12, 0},
            {6, -2},
            {0, 0},
            {-4, -5}},
           0x72402b);
    p.chain({{-10, -1}, {-5, -8}, {-3, -17}, {-2, -30}}, 0xd08136);
    p.chain({{0, -1}, {2, -9}, {0, -19}, {4, -31}}, 0x381e28);
    p.chain({{0, -6}, {0, -12}, {-2, -14}, {-3, -24}}, 0x995537);
    for (int s : {-1, 1}) {
        auto x = 13 * s;
        p.poly({{s, -9}, {x, -23}, {24 * s, -48}, {x, -36}, {2 * s, -21}}, 0x301f27);
        p.chain({{2 * s, -15}, {x, -28}, {16 * s, -37}}, 0x77412b);
    }
}
inline void hardwood(Pad p, bool gold) {
    bole(p);
    auto a = [&](int x, int y, int r, double k) {
        auto mid = mix(gold ? 0x96702d : 0x10614a, gold ? 0xe3a93b : 0x76ad3b, k);
        auto high = mix(gold ? 0xd88732 : 0x3d9746, gold ? 0xffea7b : 0xd2e565, k);
        auto low = mix(gold ? 0x502335 : 0x12283a, gold ? 0xb04a26 : 0x1c6a39, k * .82);
        leaves(p.shift(x, y), r, r * 4 / 5, low, mid, high);
    };
    a(-3, -37, 17, .08);
    a(21, -43, 14, 0);
    a(-22, -46, 14, .09);
    a(6, -55, 19, .18);
    a(-11, -49, 15, .35);
    a(24, -57, 13, .16);
    a(3, -42, 10, .18);
    a(-28, -55, 10, .39);
    a(14, -65, 16, .46);
    a(-14, -63, 15, .64);
    a(4, -59, 10, .6);
    a(-3, -77, 15, .84);
    a(-21, -69, 10, .86);
    a(7, -78, 9, .8);
    a(-7, -83, 6, 1.);
}
inline void evergreen(Pad p, bool bright) {
    bole(p);
    for (int j = 0; j < 6; j++) {
        int y = -23 - j * 11 + pick(4), r = 29 - j * 4;
        auto low = mix(0x0b2534, 0x125148, j * .11);
        auto mid = mix(bright ? 0x246947 : 0x0c4952, bright ? 0xb1cc45 : 0x489779, j * .15);
        auto high = mix(bright ? 0x7fae40 : 0x318379, bright ? 0xe4eb73 : 0xb3e494, j * .16);
        auto t = p.shift(0, y);
        t.poly({{-r, 2},
                {-r / 2, -10},
                {1, -20},
                {r, 2},
                {r / 2, -1},
                {r / 3, 5},
                {1, 3},
                {-5, 6},
                {-r / 2, 0}},
               low);
        for (int x = r - 1; x >= -r; x -= 3) {
            const int length = std::abs(x) * 10 / r + 2 + pick(7);
            const int root = rnd(-16. + double(std::abs(x)) * 8 / r);
            const auto color = mix(mid, low, .06 * pick(6) + .24 + .28 * x / r);
            auto a = t.shift(x, root);
            a.poly({{-2, -3}, {3, 1}, {x / 5 + 3, length + 1}, {x / 5, length + 4}, {-4, length / 2}},
                   low);
            a.poly({{-2, -4}, {3, -1}, {x / 5 + 3, length - 3}, {x / 5, length + 1}, {-3, length / 2}},
                   color);
            a.chain({{-2, -2}, {-3, length / 3}, {x / 5 - 1, length - 1}},
                    mix(color, high, .26 + .16 * pick(4) - .22 * x / r));
            a.line(0, 1, 1, length / 3, mix(color, high, .31));
        }
    }
    p.poly({{-6, -80}, {-1, -96}, {3, -90}, {7, -82}, {1, -84}, {-1, -79}},
           bright ? 0xc0de4c : 0x65b794);
    p.line(-5, -84, -1, -96, bright ? 0xffeb76 : 0xaff2b9);
}
inline void boulder(Pad p) {
    p.poly({{-23, -4}, {-18, -13}, {-9, -22}, {6, -25}, {19, -15}, {22, -4}, {5, 0}, {-15, 0}},
           0x202437);
    p.poly({{-21, -6}, {-15, -15}, {-8, -21}, {6, -23}, {17, -15}, {20, -6}, {5, -2}, {-11, -2}},
           0x574b54);
    p.poly({{-20, -7}, {-14, -14}, {-7, -21}, {7, -20}, {3, -13}, {0, -6}, {-13, -4}}, 0x85807a);
    p.poly({{-15, -13}, {-8, -21}, {6, -23}, {14, -17}, {5, -15}, {-6, -14}}, 0xb9ac90);
    p.chain({{-19, -8}, {-10, -20}, {4, -23}}, 0xf4d598);
    p.chain({{2, -4}, {6, -13}, {13, -16}}, 0x323147);
    p.chain({{-9, -9}, {-7, -14}, {3, -16}}, 0xd9be90);
    leaves(p.shift(-6, -20), 8, 4, 0x314333, 0x728a3e, 0xccce67);
    leaves(p.shift(11, -6), 5, 3, 0x1c4236, 0x44783c, 0x9ebd40);
}
inline void pane(Pad p, bool lit) {
    const auto trim = lit ? 0xffa746 : 0x4b2d32;
    p.box(-6, -15, 13, 16, trim);
    p.box(-5, -14, 11, 14, lit ? 0xffdd6e : 0x1d3241);
    for (int a : {-4, 1}) {
        for (int b : {-13, -6}) {
            p.box(a, b, 4, 5, lit ? 0xfffa9c : 0x447373);
            p.line(a, b + 3, a + 3, b, lit ? 0xffffde : 0x80b2a3);
        }
    }
    p.box(0, -14, 1, 14, trim);
    p.box(-5, -8, 11, 1, trim);
}
inline void house(Pad p) {
    constexpr Ink wood = 0x8c462c, rim = 0x382233, lit = 0xffce77;
    // Mortar footing and oak half-timbers.
    p.box(-50, -50, 99, 48, rim);
    for (int i = -49; i < 48; i += 8) {
        p.box(i, -8, 7, 5, 0x77706b);
        p.box(i + 1, -8, 6, 2, 0xb49575);
    }
    p.box(-47, -43, 92, 34, 0xe6a65e);
    p.box(22, -43, 24, 34, 0xa06247);
    for (int y = -41; y <= -10; y += 4) {
        p.box(-47, y, 92, 1, y < -29 ? 0x664136 : 0xab6844);
        p.box(-45, y + 1, 65, 1, y < -29 ? 0xb7703e : 0xf7c578);
    }
    for (int x : {-48, -25, 2, 21, 42}) {
        p.box(x, -45, 5, 38, rim);
        p.box(x + 1, -40, 3, 32, wood);
        p.box(x + 1, -29, 1, 21, 0xffad52);
    }
    for (int x : {-35, 14, 34}) {
        auto t = p.shift(x, -13);
        t.box(-8, -17, 17, 18, rim);
        pane(t, false);
        t.box(-9, 1, 19, 3, rim);
        t.box(-8, 1, 18, 1, lit);
    }
    p.oval(-10, -23, 11, 10, rim);
    p.box(-21, -22, 23, 19, rim);
    p.oval(-10, -22, 8, 8, wood);
    p.box(-18, -22, 17, 17, wood);
    for (int x = -17; x <= -4; x += 4) {
        p.box(x, -25, 1, 19, 0x48252c);
        p.box(x + 1, -25, 1, 19, 0xd57e3b);
    }
    p.box(-18, -21, 17, 2, 0x452732);
    p.box(-18, -11, 17, 2, 0x452732);
    p.oval(-5, -16, 2, 2, 0x49242e);
    p.oval(-5, -17, 1, 1, 0xffd457);
    p.box(-22, -5, 26, 5, rim);
    p.box(-21, -5, 24, 2, lit);
    p.box(-24, -2, 30, 2, 0xc8854a);
    // Steep red shingle roof, ridge and chimney.
    p.box(25, -89, 13, 28, rim);
    p.box(27, -88, 8, 20, 0xd0945c);
    p.box(24, -92, 16, 6, rim);
    p.box(24, -92, 16, 2, 0xfbbb68);
    for (int i = 0; i < 3; i++) {
        p.box(26 + 2 * (i % 2), -84 + i * 5, 8, 2, 0x874733);
    }
    p.poly({{-59, -31}, {-35, -77}, {30, -77}, {60, -32}, {56, -27}, {-57, -27}}, rim);
    for (int i = 0; i < 8; i++) {
        int y = -76 + i * 6, a = -34 - i * 3, b = 29 + i * 4;
        for (int x = a; x < b; x += 7) {
            int w = std::min(8, b - x + 2);
            auto tile = mix(0x9b3040, 0xe76535, .12 * pick(8) + .12);
            p.box(x - 1, y, w, 8, 0x64253a);
            p.box(x - 1, y, w - 1, 6, tile);
            p.box(x - 1, y + 1, 1, 5, 0xf29149);
            p.box(x, y + 5, w - 2, 1, mix(tile, 0xffb652, .35));
        }
    }
    p.box(-38, -78, 72, 4, rim);
    p.box(-37, -78, 70, 2, 0xffb85c);
    p.box(-57, -31, 114, 3, rim);
    p.box(-57, -31, 114, 1, 0xf4853c);
    auto t = p.shift(-10, 0);
    t.poly({{-27, -33}, {-1, -70}, {27, -33}, {23, -27}, {-23, -27}}, rim);
    t.poly({{-21, -33}, {0, -62}, {20, -33}}, 0xf2bb68);
    for (int i = 0; i < 4; i++) {
        t.box(-8 - i * 3, -51 + i * 5, 17 + i * 6, 2, wood);
    }
    t.oval(0, -44, 8, 8, rim);
    t.oval(0, -44, 6, 6, 0x41718a);
    t.oval(0, -44, 3, 3, 0xfac662);
    for (int s : {-1, 1}) {
        t.line(0, -69, s * 26, -33, 0xffb657);
        t.line(0, -67, s * 26, -31, 0xd05336);
        t.line(0, -62, s * 23, -31, 0x713432);
        t.box(s * 25 - 1, -35, 4, 5, lit);
    }
    t.oval(0, -70, 3, 3, rim);
    t.oval(0, -71, 2, 2, lit);
    for (int i : {-48, 44}) {
        leaves(p.shift(i, -6), 8, 5, 0x29373a, 0x5c822f, 0xb2c253);
    }
    for (int i = 0; i < 5; i++) {
        leaves(p.shift(20 + 7 * i, -29 - pick(5)), 4, 2, 0x52522e, 0x829440, 0xe6ca4f);
    }
}
inline void lantern(Pad p, bool lit) {
    if (!lit) {
        p.box(-10, -43, 6, 43, 0x2c1f2e);
        p.box(-9, -42, 4, 41, 0x90442a);
        p.box(-9, -42, 1, 40, 0xe8a15c);
        p.box(-12, -41, 25, 4, 0x42242e);
        p.box(-11, -41, 23, 1, 0xffbe65);
        p.line(-6, -29, 3, -38, 0x452337);
        p.line(-7, -30, 3, -39, 0xbb6334);
        p.box(-12, -5, 10, 6, 0x3c2e3a);
        p.box(-11, -5, 8, 2, 0xcba266);
        p.box(6, -38, 2, 9, 0x2a1a28);
        p.oval(7, -32, 2, 2, 0x5a2e2e);
        p = p.shift(7, -17);
        p.box(-6, -12, 13, 13, 0x301e29);
        p.poly({{-8, -11}, {0, -16}, {8, -11}, {6, -10}, {-6, -10}}, 0x231e2c);
        p.line(-6, -12, 0, -15, 0xffb644);
        p.box(-6, -1, 13, 2, 0x472031);
    }
    p.box(-4, -10, 9, 9, lit ? 0xff8a1f : 0xab5935);
    p.box(-3, -10, 7, 8, lit ? 0xffdf50 : 0xffbf53);
    p.box(-2, -8, 5, 5, lit ? 0xffffc9 : 0xffe791);
    p.box(0, -10, 1, 9, lit ? 0xffba45 : 0x8d4a37);
    p.box(-3, -1, 7, 1, 0xffb238);
}
inline void critter(Pad p, bool sit) {
    // A scarlet, antlered river crab.
    constexpr Ink contour = 0x361f33, red = 0xd24636, coral = 0xff8854;
    for (int s : {-1, 1}) {
        auto t = p.shift(0, sit ? 1 : 0);
        t.chain({{s * 6, -12}, {s * 13, -9}, {s * 16, -11}}, contour);
        t.chain({{s * 6, -10}, {s * 14, -6}, {s * 15, -3}}, contour);
        t.chain({{s * 6, -11}, {s * 12, -8}, {s * 15, -10}}, coral);
        auto a = t.shift(s * 13, -16 + (sit ? 3 : 0));
        a.oval(0, 0, 6, 6, contour);
        a.oval(0, 0, 5, 5, red);
        a.oval(-1, -1, 4, 3, coral);
        a.poly({{-4, -2}, {-4, -9}, {1, -5}, {5, -8}, {4, -2}}, contour);
        a.poly({{-3, -2}, {-3, -7}, {1, -3}, {4, -6}, {4, -2}}, coral);
        a.line(-3, -4, -3, -1, 0xffdf88);
    }
    p.oval(0, -9, 12, 9, contour);
    p.oval(0, -10, 11, 7, red);
    p.oval(-2, -12, 8, 5, coral);
    p.oval(0, -6, 8, 4, 0xffba61);
    p.oval(0, -5, 6, 2, 0xffefb4);
    for (int s : {-1, 1}) {
        auto t = p.shift(s * 5, -15);
        t.oval(0, 0, 4, 5, contour);
        t.oval(0, -1, 3, 4, 0xfff7ba);
        t.oval(-1, -1, 2, 3, 0x211d32);
        t.dot(-1, -3, 0xffffff);
    }
    p.chain({{-2, -10}, {0, -9}, {2, -10}}, contour);
    p.poly({{-3, -18}, {0, -25}, {3, -18}}, 0xfcbd49);
    p.line(-1, -20, 0, -24, 0xffffbe);
}
inline void tiny() {
    auto grass = [](Pad p, int h) {
        for (int i = 0; i < 32; i++) {
            int x = pick(19) - 9, y = -pick(6), b = x + (pick(7) - 3) + x / 2;
            int a = y - 4 - pick(h);
            p.poly({{x - 1, y}, {b, a}, {x + 2, y}}, i < 16 ? 0x124636 : 0x436e31);
            p.line(x, y, b, a, i < 16 ? 0x4b842e : 0xaece43);
            if (h > 18 && i % 8 == 0) {
                p.box(b - 1, a - 5, 3, 6, 0x633128);
                p.box(b - 1, a - 5, 2, 5, 0xdf7c33);
                p.dot(b - 1, a - 5, 0xffc868);
            }
        }
    };
    grass(sprite(ford::reeds), 23);
    grass(sprite(ford::fern), 12);
    auto b = sprite(ford::shrub);
    for (int j = 0; j < 4; j++) {
        leaves(b.shift(-14 + 9 * j, -10 - pick(7)), 7 + pick(3), 5 + pick(5), 0x0d3d32, 0x457933,
               0xc4db52);
    }
    for (int j = 0; j < 15; j++) {
        int x = pick(33) - 16, y = -10 - pick(12);
        b.oval(x, y, 1, 1, 0xb72c3c);
        b.dot(x - 1, y - 1, 0xffb54f);
    }
    auto l = sprite(ford::lily);
    for (int i : {-1, 1}) {
        auto t = l.shift(6 * i, -3 - i * 2);
        t.oval(0, 0, 8, 3, 0x145449);
        t.oval(0, -1, 7, 3, 0x61ab3e);
        t.line(-5, -3, 0, -4, 0xdbe967);
    }
    l.oval(0, -7, 5, 2, 0xa43d7b);
    l.oval(0, -8, 4, 2, 0xff91c0);
    l.oval(0, -10, 2, 3, 0xffc3d4);
    l.line(-3, -10, 0, -8, 0xffebe0);
    l.line(0, -8, 3, -10, 0xfffcba);
    l.box(-1, -9, 2, 2, 0xffd34b);
    auto f = sprite(ford::fence);
    for (int i : {-1, 1}) {
        auto t = f.shift(i * 18, 0);
        t.box(-3, -27, 7, 28, 0x3e2431);
        t.box(-2, -26, 4, 25, 0xb55b2e);
        t.box(-2, -26, 1, 23, 0xffb86a);
        t.oval(0, -26, 4, 2, 0x713837);
        t.oval(0, -27, 3, 1, 0xeead61);
    }
    for (int y : {-19, -9}) {
        f.box(-24, y, 48, 7, 0x522837);
        f.box(-23, y, 46, 5, 0xbd692d);
        f.box(-23, y, 46, 1, 0xffc15b);
        for (int x : {-18, 18}) {
            f.box(x, y + 2, 2, 2, 0x482739);
        }
    }
}
} // namespace art::ford_art
