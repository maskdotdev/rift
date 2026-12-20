#pragma once
#include "scenery.hpp"
namespace art::starfall {
constexpr Ink out = 0x0a0b21, indigo = 0x282154, iris = 0x4643a1, pool = 0x12608a, teal = 0x16a9b3,
              surf = 0x93fff2, gold = 0xe59d51, filigree = 0xffe497, brass = 0x945043, hair = 0xc2eafb,
              hair2 = 0x7584ce;
// A cloth mantle, tall travelling hat, two hanging star charms and a
// floating crystal staff. Each pose is baked, including the cape folds.
inline void mage(Pad p, int pose) {
    const bool cast = pose == 3, ready = pose == 2, gust = pose == 1;
    const int x = cast ? 5 : ready ? -2 : pose == 4 ? -4 : 0;
    const int y = cast ? 3 : ready ? -2 : gust ? -1 : pose == 4 ? 2 : 0;
    const int tail = cast ? -10 : gust ? -6 : ready ? -4 : pose == 4 ? 1 : 0;
    for (int side : {-1, 1}) {
        const int leg = side * (cast ? 9 : 6);
        p.box(leg - 3, -11, 7, 10, out);
        p.box(leg - 2, -7, 5, 6, indigo);
        p.box(leg - 1, -2, 7, 3, out);
        p.box(leg, -3, 5, 2, pool);
        p.box(leg - 2, -6, 5, 2, brass);
        p.box(leg, -6, 3, 1, gold);
    }
    auto s = p.shift(x, y);
    // Long dusk-purple scarf. Silhouette and folds change with the cast.
    int tip = std::max(-37 - x, cast ? -41 : gust ? -36 : -31);
    s.poly({{3, -28},
            {-11, -31},
            {-18, -23},
            {tip, -20 + tail},
            {tip + 6, -16 + tail},
            {tip + 1, -11 + tail},
            {-20, -12 + tail / 2},
            {-10, -7},
            {0, -12}},
           out);
    s.poly({{-3, -28},
            {-13, -27},
            {-20, -22},
            {tip + 2, -20 + tail},
            {tip + 9, -18 + tail},
            {tip + 5, -14 + tail},
            {-17, -15 + tail / 2},
            {-7, -13}},
           0x6234b4);
    s.chain({{-7, -27}, {-19, -22}, {tip + 2, -20 + tail}, {tip + 9, -18 + tail}}, 0xc573ff);
    s.chain({{tip + 7, -15 + tail}, {-18, -16 + tail / 2}, {-12, -18}}, 0xa55de1);
    // Cloak, broad gathered robe and trim.
    s.poly({{-4, -31},
            {8, -26},
            {6, -19},
            {15, -9 - y},
            {10, -9 - y},
            {12, -5 - y},
            {2, -8 - y},
            {-8, -4 - y},
            {-16, -7 - y},
            {-28, -3 - y + tail / 3},
            {-24, -11 - y},
            {-28, -12 + tail / 2},
            {-16, -18},
            {-11, -28}},
           out);
    s.poly({{-6, -28},
            {3, -19},
            {4, -12},
            {-9, -6 - y},
            {-18, -9 - y},
            {-25, -6 - y + tail / 3},
            {-20, -12},
            {-24, -13 + tail / 2},
            {-15, -17},
            {-11, -26}},
           indigo);
    s.poly({{-11, -26}, {-9, -19}, {-16, -13}, {-22, -12}, {-18, -15}, {-21, -15}, {-15, -18}}, iris);
    s.poly({{-6, -25}, {-6, -16}, {-12, -11}, {-16, -11}, {-11, -16}}, iris);
    s.chain({{-24, -6 - y + tail / 3}, {-17, -8 - y}, {-9, -6 - y}, {-3, -9 - y}}, gold);
    s.poly({{0, -24}, {6, -22}, {6, -16}, {12, -10 - y}, {6, -10 - y}, {2, -12 - y}, {0, -19}}, pool);
    s.poly({{0, -18}, {4, -12}, {9, -9 - y}, {5, -9 - y}, {0, -10 - y}, {-4, -9 - y}}, teal);
    s.line(4, -20, 10, -11 - y, fin);
    s.line(-5, -17, 6, -18, gold);
    s.box(-2, -19, 4, 3, brass);
    s.box(-1, -19, 3, 2, filigree);
    star(s, -13, -14, 1, filigree);
    // Windblown white hair, with violet in the shadows.
    s.poly({{-10, -38},
            {4, -40},
            {8, -32},
            {1, -25},
            {-4, -22},
            {-11, -19},
            {-9, -24},
            {-18, -21},
            {-13, -25},
            {-20, -25},
            {-14, -29}},
           out);
    s.poly({{-9, -37},
            {-1, -32},
            {-1, -27},
            {-6, -24},
            {-10, -22},
            {-7, -26},
            {-16, -23},
            {-10, -27},
            {-17, -26},
            {-12, -29}},
           hair2);
    s.poly({{-10, -35}, {-3, -36}, {-5, -29}, {-12, -25}, {-11, -28}, {-16, -27}, {-11, -31}}, hair);
    s.line(-10, -30, -15, -28, pearl);
    s.box(-3, -37, 14, 9, out);
    s.box(0, -34, 10, 6, 0x20142f);
    s.box(3, -33, 2, 3, 0x29dbe0);
    s.box(8, -33, 2, 3, 0x29dbe0);
    s.box(3, -33, 2, 2, pearl);
    s.box(8, -33, 2, 2, pearl);
    s.poly({{-6, -37}, {2, -37}, {0, -33}, {-3, -32}, {-5, -26}, {-7, -31}}, hair);
    s.line(-3, -35, -6, -29, pearl);
    s.box(-4, -28, 14, 3, pool);
    s.line(-5, -28, 5, -26, fin);
    s.box(0, -26, 4, 3, brass);
    s.box(1, -26, 2, 2, filigree);
    // A broad brim crosses the face and catches a thin rim of moonlight.
    s.poly({{-21, -37},
            {-13, -42},
            {-10, -50},
            {-14, -54},
            {-23, -52},
            {-18, -57},
            {-4, -59},
            {4, -54},
            {12, -43},
            {20, -40},
            {23, -37},
            {15, -34},
            {4, -35},
            {-9, -34},
            {-20, -35}},
           out);
    s.poly({{-13, -42},
            {-8, -50},
            {-14, -55},
            {-20, -54},
            {-15, -56},
            {-4, -57},
            {4, -52},
            {11, -42},
            {4, -40}},
           indigo);
    s.poly({{-19, -54}, {-12, -56}, {-5, -56}, {2, -52}, {9, -43}, {5, -45}, {-1, -49}, {-8, -53}},
           iris);
    s.poly({{-2, -54}, {3, -51}, {10, -42}, {5, -45}}, teal);
    s.chain({{-18, -56}, {-6, -58}, {2, -54}, {10, -44}}, 0x89e9ff);
    s.poly({{-12, -45}, {-7, -44}, {8, -46}, {11, -42}, {5, -40}, {-12, -41}}, pool);
    s.chain({{-12, -44}, {-6, -43}, {8, -45}}, teal);
    s.chain({{-12, -42}, {0, -41}, {10, -43}}, gold);
    s.poly({{-20, -37}, {-11, -40}, {8, -42}, {19, -39}, {21, -38}, {11, -37}, {0, -38}, {-11, -36}},
           iris);
    s.chain({{-20, -37}, {-7, -40}, {8, -42}, {19, -39}}, teal);
    s.chain({{-18, -36}, {-4, -38}, {11, -38}, {20, -37}}, filigree);
    s.oval(4, -43, 4, 4, brass);
    s.oval(4, -43, 3, 3, gold);
    s.oval(4, -43, 2, 3, teal);
    star(s, 4, -43, 2, surf);
    s.dot(-5, -49, 0x97bfee);
    s.line(-19, -54, -19, -50, gold);
    star(s, -19, -49, 1, filigree);
    s.line(-16, -35, -16, -31, brass);
    star(s, -16, -30, 1, filigree);
    // Gloved hand and staff head, migrating from rest to a thrust.
    const int hx = cast ? 21 : ready ? 10 : pose == 4 ? 8 : 14;
    const int hy = cast ? -26 : ready ? -31 : -21;
    const int tx = cast ? 33 : ready ? 15 : pose == 4 ? 11 : 21;
    const int ty = cast ? -32 : ready ? -53 : pose == 4 ? -40 : -44;
    const int bx = cast ? 5 : ready ? 5 : 10;
    const int by = cast ? -17 : ready ? -12 : -3;
    p.line(bx, by, tx, ty, out);
    p.line(bx - 1, by, tx - 1, ty, out);
    p.line(bx + 1, by, tx + 1, ty, filigree);
    p.line(bx, by, tx, ty, brass);
    p.box(bx - 1, by - 2, 4, 3, gold);
    p.poly({{x + 4, y - 25}, {hx, hy - 3}, {hx + 2, hy + 3}, {x + 4, y - 14}, {x + 1, y - 21}}, out);
    p.poly({{x + 4, y - 24}, {hx - 2, hy - 2}, {hx - 1, hy + 2}, {x + 5, y - 17}}, iris);
    p.line(x + 4, y - 24, hx - 2, hy - 2, teal);
    p.box(hx - 3, hy - 2, 5, 5, brass);
    p.box(hx - 2, hy - 2, 4, 2, filigree);
    auto tipper = p.shift(tx, ty);
    for (int d : {-1, 1}) {
        tipper.chain({{0, 6}, {5 * d, 3}, {6 * d, -2}, {4 * d, -4}}, brass);
        tipper.chain({{0, 5}, {4 * d, 2}, {5 * d, -2}}, filigree);
    }
    tipper.poly({{0, -7}, {4, 0}, {0, 5}, {-4, 0}}, pool);
    tipper.poly({{0, -6}, {3, 0}, {0, 4}, {-2, 0}}, teal);
    tipper.line(0, -5, 0, 2, pearl);
    tipper.line(-2, 0, 2, 0, surf);
}
inline void sentinel(Pad p, int pose) {
    const Ink iron = 0x243451, slate = 0x47567c, silver = 0x7685a6, glint = 0xcad1d3, coal = 0x161735,
              ruby = 0xbf2545, orange = 0xff7439;
    const bool guard = pose == 2, hit = pose == 3;
    const int tilt = hit ? 6 : guard ? -3 : 0;
    const int bob = pose == 1 ? -1 : hit ? 2 : guard ? 3 : 0;
    const auto s = p.shift(tilt, bob);
    for (int side : {-1, 1}) {
        const int leg = side * 10;
        auto foot = p.shift(leg, 0);
        foot.poly({{-5, -17}, {6, -16}, {8, -4}, {6, 0}, {-10, 0}, {-9, -5}, {-6, -7}}, out);
        foot.box(-4, -12, 10, 9, iron);
        foot.box(-5, -8, 11, 4, slate);
        foot.box(-4, -7, 6, 3, iron);
        foot.box(-8, -4, 13, 3, iron);
        foot.box(-7, -5, 6, 2, silver);
        foot.box(-6, -4, 9, 1, slate);
        foot.box(-4, -10, 7, 2, brass);
        foot.box(-3, -10, 5, 1, gold);
    }
    s.poly({{-16, -33},
            {-3, -38},
            {12, -34},
            {27, -30},
            {21, -19},
            {27, -8},
            {20, -9},
            {23, -3},
            {11, -9},
            {-11, -8},
            {-15, -16}},
           out);
    s.poly({{6, -32}, {24, -28}, {19, -20}, {24, -11}, {17, -13}, {20, -7}, {10, -11}}, 0x822043);
    s.chain({{20, -24}, {19, -18}, {22, -12}}, ruby);
    s.poly({{-16, -30}, {-2, -37}, {13, -31}, {10, -13}, {-8, -10}, {-15, -17}}, iron);
    s.poly({{-12, -30}, {-2, -34}, {7, -28}, {1, -19}, {-8, -18}}, slate);
    s.box(-12, -15, 24, 4, out);
    s.box(-8, -15, 11, 4, brass);
    s.box(-7, -15, 8, 1, gold);
    s.poly({{-7, -12}, {4, -12}, {4, -3}, {-2, 0}, {-7, -4}}, 0x781b3c);
    s.poly({{-6, -12}, {0, -12}, {-1, -3}, {-5, -6}}, ruby);
    s.line(-2, -12, -2, -5, gold);
    for (int side : {1, -1}) {
        const int x = side * (guard ? 14 : 19), y = -26 + (side == 1 ? 2 : 0);
        auto arm = s.shift(x, y);
        arm.oval(0, 0, 10, 10, out);
        arm.poly({{-10, -2}, {-4, -9}, {3, -10}, {10, -5}, {11, 2}, {0, 5}, {-10, 3}}, iron);
        arm.poly({{-9, -2}, {-3, -8}, {4, -8}, {8, -5}, {-1, -5}, {-3, 0}}, slate);
        arm.chain({{-9, 0}, {-8, -4}, {-3, -8}, {4, -9}, {9, -5}}, silver);
        arm.line(-7, -4, -3, -7, glint);
        arm.line(-9, 2, -3, 4, brass);
        arm.line(-3, 4, 9, 1, gold);
        arm.box(-4, -3, 3, 3, out);
        arm.box(-4, -3, 2, 2, orange);
        const int hand_x = side * 2 + (guard ? -7 : hit ? 4 : -3);
        const int hand_y = guard ? 0 : hit ? 6 : 12;
        auto hand = arm.shift(hand_x, hand_y);
        hand.oval(0, 0, 8, 8, out);
        hand.box(-6, -5, 13, 8, iron);
        hand.box(-5, -6, 12, 4, slate);
        hand.line(-6, -5, 5, -6, silver);
        hand.box(-6, -1, 11, 2, brass);
        hand.box(-5, -1, 7, 1, gold);
        for (int i = 0; i < 3; ++i) {
            hand.box(-5 + 4 * i, 2, 3, 3, slate);
        }
        hand.box(-5, 2, 3, 1, silver);
        hand.dot(0, 2, gold);
    }
    // A single ember burns inside the breastplate and helmet.
    s.oval(-4, -24, 9, 8, out);
    s.oval(-4, -24, 8, 7, brass);
    s.oval(-4, -24, 6, 6, coal);
    s.oval(-4, -24, 4, 4, ruby);
    s.oval(-4, -24, 3, 3, orange);
    star(s, -4, -24, 2, filigree);
    s.chain({{-12, -23}, {-10, -28}, {-6, -31}, {-3, -31}}, gold);
    s.box(-13, -34, 20, 5, 0x751c35);
    s.box(-12, -31, 16, 2, ruby);
    auto head = s.shift(-4 + tilt / 3, -41 + (pose == 4 ? -2 : 0));
    head.oval(0, 0, 14, 11, out);
    head.poly({{-13, -1}, {-9, -9}, {-3, -12}, {7, -10}, {13, -4}, {11, 6}, {5, 10}, {-8, 9}}, iron);
    head.poly({{-13, -1}, {-9, -8}, {-2, -10}, {5, -9}, {7, -5}, {-4, -6}, {-10, -2}}, slate);
    head.chain({{-13, -1}, {-9, -9}, {-4, -11}, {5, -10}, {11, -6}}, silver);
    head.line(-7, -9, -3, -11, glint);
    for (int d : {-1, 1}) {
        auto horn = head.shift(10 * d, -5);
        horn.poly({{-4 * d, 1},
                   {0, -4},
                   {6 * d, -7},
                   {9 * d, -14},
                   {10 * d, -6},
                   {8 * d, 1},
                   {4 * d, 5},
                   {0, 5}},
                  out);
        horn.poly({{-2 * d, 1}, {5 * d, -5}, {8 * d, -11}, {8 * d, -4}, {5 * d, 2}, {0, 4}}, brass);
        horn.chain({{0, 1}, {6 * d, -5}, {8 * d, -10}}, filigree);
        horn.line(3 * d, 1, 7 * d, -5, gold);
    }
    head.poly({{-13, -1}, {-5, 1}, {6, -1}, {4, 4}, {-6, 7}, {-12, 4}}, out);
    head.line(-12, 1, -6, 3, orange);
    head.line(-6, 3, 3, 0, orange);
    head.box(-7, 1, 3, 5, 0xffdc62);
    head.box(-6, 2, 1, 3, pearl);
    head.chain({{-12, -2}, {-5, 0}, {7, -3}}, gold);
    head.box(-7, -10, 3, 9, brass);
    head.box(-6, -10, 1, 7, filigree);
    head.poly({{-6, -13}, {-3, -8}, {-6, -5}, {-9, -8}}, gold);
    head.box(-7, -10, 3, 3, ruby);
    head.dot(-6, -9, filigree);
    head.line(9, -3, 7, 6, silver);
    head.line(8, 5, 3, 9, slate);
    head.line(-9, 6, -5, 8, gold);
    if (guard) {
        const auto shield = p.shift(-24, -22);
        shield.poly({{-7, -13}, {1, -17}, {12, -11}, {11, 5}, {2, 15}, {-6, 10}}, out);
        shield.poly({{-6, -12}, {1, -15}, {10, -10}, {9, 5}, {2, 13}, {-4, 9}}, slate);
        shield.poly({{-4, -11}, {1, -13}, {7, -9}, {6, 4}, {2, 10}, {-2, 7}}, iron);
        shield.chain({{-5, -12}, {1, -15}, {10, -10}, {9, 4}, {2, 13}, {-5, 9}, {-5, -12}}, gold);
        shield.oval(1, -2, 4, 6, brass);
        shield.oval(1, -2, 3, 5, ruby);
        star(shield, 1, -2, 2, filigree);
    }
}

inline void actors() {
    for (int i = 0; i < 5; ++i) {
        const int x = 360 + 80 * i;
        mage({x, 288, 80, 74, x + 38, 352}, i);
        sentinel({x, 362, 80, 74, x + 38, 426}, i);
        for (int y = 0; y < 74; ++y) {
            for (int j = 0; j < 80; ++j) {
                if (image[362 + y][x + j].a) {
                    image[436 + y][x + j] = {255, 255, 255, 255};
                }
            }
        }
    }
}
} // namespace art::starfall
