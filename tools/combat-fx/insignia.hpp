#pragma once
#include "art.hpp"
#include <rift/fx/combat.hpp>

namespace art {
inline void type() {
    static constexpr int rows[][7]{
        {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, // AB
        {15, 16, 16, 16, 16, 16, 15}, {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31},
        {31, 16, 16, 30, 16, 16, 16}, {15, 16, 16, 19, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
        {14, 4, 4, 4, 4, 4, 14},      {7, 2, 2, 2, 2, 18, 12},      {17, 18, 20, 24, 20, 18, 17},
        {16, 16, 16, 16, 16, 16, 31}, {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17},
        {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13},
        {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},
        {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 10, 10, 4},  {17, 17, 17, 21, 21, 27, 17},
        {17, 17, 10, 4, 10, 17, 17},  {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31}, // YZ
        {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},                                // 01
        {30, 1, 1, 14, 16, 16, 31},   {30, 1, 1, 14, 1, 1, 30},     {2, 6, 10, 18, 31, 2, 2},
        {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
        {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},   {0, 0, 0, 0, 0, 0, 4},
        {0, 0, 0, 31, 0, 0, 0},                                     // .-
        {1, 1, 2, 4, 8, 16, 16},      {0, 4, 4, 31, 4, 4, 0},       // /+
        {0, 4, 0, 0, 0, 4, 0},        {10, 10, 31, 10, 31, 10, 10}, // :#
    };
    const Pad s{576, 0, 192, 288, 578, 2};
    for (int i = 0; i < int(std::size(rows)); ++i) {
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 5; ++x) {
                if (rows[i][y] & (16 >> x)) {
                    s.dot(i % 21 * 9 + x, i / 21 * 10 + y, 0xffffff);
                }
            }
        }
    }
    // Seven engraved capitals. The low contrast middle line is the gold leaf seam.
    constexpr int caps[][11]{
        {124, 50, 51, 51, 50, 60, 54, 51, 51, 51, 115}, // R
        {127, 51, 49, 48, 52, 60, 52, 48, 49, 51, 127}, // E
        {124, 54, 51, 51, 51, 51, 51, 51, 51, 54, 124}, // D
        {126, 51, 51, 51, 51, 62, 48, 48, 48, 48, 120}, // P
        {8, 12, 12, 20, 22, 22, 34, 63, 35, 35, 119},   // A
        {62, 99, 97, 112, 60, 30, 7, 3, 67, 99, 62},    // S
    };
    int pen = 0;
    for (int id : {0, 1, 2, 3, 4, 5, 5}) {
        if (id == 3) {
            pen += 4;
        }
        for (int y = 0; y < 11; ++y) {
            for (int x = 0; x < 7; ++x) {
                if (caps[id][y] & (64 >> x)) {
                    s.dot(pen + x, y + 21, mix(0xfff5d3, 0xffba66, .088 * y));
                }
            }
        }
        pen += 9;
    }
    for (int y = -24; y < 24; ++y) {
        for (int x = -24; x < 24; ++x) {
            const double r = ((x + .5) * (x + .5) + (y + .5) * (y + .5)) / (24 * 24);
            const double u = std::max(0., 1. - r);
            s.dot(100 + x, 48 + y, 0xffffff, rnd(255 * u * u * u / (1. + r * 2)));
        }
    }
    s.box(130, 23, 6, 6, 0xffffff);
    // The same maple is used on the seal and scattered on the bridge.
    const auto m = s.shift(20, 52);
    m.poly({{0, -16},  {3, -7},  {6, -10},  {5, -3},  {13, -9},  {10, 0}, {16, -2}, {13, 3},
            {16, 5},   {6, 7},   {8, 11},   {0, 8},   {-8, 11},  {-6, 7}, {-16, 5}, {-13, 3},
            {-16, -2}, {-10, 0}, {-13, -9}, {-5, -3}, {-6, -10}, {-3, -7}},
           0xce2233);
    m.poly({{0, -16},
            {2, -7},
            {5, -10},
            {3, -1},
            {10, -6},
            {2, 5},
            {1, 8},
            {-1, 4},
            {-10, -5},
            {-4, -2},
            {-5, -8},
            {-3, -7}},
           0xff592e);
    m.line(0, -10, 0, 12, 0xffbc53);
    m.line(0, 12, -3, 15, 0xe2542a);
    for (int dir : {-1, 1}) {
        m.line(0, 5, 10 * dir, -5, 0xff8e36);
        m.line(0, 7, 12 * dir, 3, 0xff6233);
    }
    for (int i = 0; i < 4; ++i) {
        const auto p = s.shift(47 + i * 7, 48);
        p.chain({{-2, i % 2}, {0, 0}, {2, -i % 3}}, 0xffffff);
        p.line(-1, -1, 1, 1, 0xffffff);
        p.dot(0, -2, 0xffffff);
    }
}
inline void medal(Pad s, int index) {
    namespace c = rift::fx::combat;
    const auto p = c::natural(c::Kind(index));
    for (int y = -18; y <= 18; ++y) {
        int hw = 18 - std::max(0, std::abs(y) - 15);
        s.box(-hw, y, 2 * hw + 1, 1, mix(0x0d0c1e, p.rim, .38 + .32 * y / 18));
        s.dot(-hw, y, p.shade);
        s.dot(hw, y, p.shade);
    }
    s.halo(0, 1, 17, 17, p.mid, .5);
    for (int i = 0; i < 19; ++i) {
        int x = pick(29) - 14, y = pick(29) - 14;
        s.over(x, y, i % 5 == 0 ? p.pale : p.bright, .16 + pick(6) * .07);
    }
    s.box(-14, -18, 29, 1, p.mid);
    s.box(-14, 18, 29, 1, p.shade);
    for (int d : {-1, 1}) {
        s.line(d * 16, -17, d * 17, -16, p.bright);
        s.line(d * 17, 16, d * 16, 17, p.mid);
    }
    auto flare = [&](int x, int y, int r) {
        s.line(x - r + 1, y, x + r - 1, y, p.bright);
        s.line(x, y - r, x, y + r, p.bright);
        s.oval(x, y, 1, 1, p.pale);
        s.dot(x, y, p.core);
    };
    auto sword = [&](int d) {
        s.poly({{-8 * d, 6}, {11 * d, -13}, {10 * d, -7}, {-5 * d, 8}}, p.mid);
        s.line(-7 * d, 6, 11 * d, -13, p.core);
        s.line(-6 * d, 6, 10 * d, -11, p.pale);
        s.line(-5 * d, 6, 9 * d, -9, p.bright);
        s.line(-7 * d, 6, -12 * d, 11, p.pale);
        s.line(-6 * d, 7, -11 * d, 12, p.mid);
        s.line(-11 * d, 3, -3 * d, 11, p.bright);
        s.line(-10 * d, 3, -3 * d, 10, p.core);
        s.oval(-7 * d, 7, 1, 1, p.core);
        s.oval(-12 * d, 12, 1, 1, p.bright);
        s.dot(-13 * d, 12, p.core);
    };
    switch (c::Kind(index)) {
    case c::Kind::slash:
        s.poly({{-14, 7}, {-9, -1}, {-2, -6}, {10, -10}, {5, -8}, {-5, -2}}, p.mid);
        s.poly({{-4, 10}, {1, 4}, {8, 0}, {14, -7}, {11, -1}, {6, 4}}, p.bright);
        sword(1);
        flare(0, -10, 3);
        flare(9, 7, 2);
        break;
    case c::Kind::impact:
        s.poly({{-4, -5},
                {-2, -15},
                {2, -5},
                {11, -10},
                {6, -1},
                {15, 3},
                {5, 4},
                {5, 13},
                {-1, 6},
                {-10, 13},
                {-6, 5},
                {-15, 1},
                {-6, -2},
                {-12, -11}},
               p.mid);
        s.poly({{-2, -3},
                {-2, -11},
                {1, -3},
                {8, -7},
                {4, 0},
                {10, 2},
                {3, 2},
                {4, 9},
                {-1, 4},
                {-8, 10},
                {-4, 3},
                {-11, 1},
                {-3, -1},
                {-9, -8}},
               p.pale);
        s.oval(0, 0, 3, 3, p.core);
        flare(-11, -5, 2);
        flare(10, 8, 3);
        break;
    case c::Kind::critical:
        sword(-1);
        sword(1);
        flare(0, -1, 5);
        s.poly({{-3, -10}, {0, -14}, {3, -10}, {0, -6}}, p.bright);
        s.line(0, -12, 0, -8, p.core);
        break;
    case c::Kind::block:
        s.poly({{-11, -8}, {0, -13}, {11, -8}, {10, 4}, {5, 10}, {0, 14}, {-5, 10}, {-10, 4}}, p.pale);
        s.poly({{-9, -6}, {0, -10}, {9, -6}, {8, 3}, {0, 11}, {-8, 3}}, p.shade);
        s.poly({{0, -10}, {-9, -6}, {-8, 3}, {0, 11}}, p.mid);
        s.line(0, -10, 0, 10, p.bright);
        flare(0, -1, 5);
        flare(10, -9, 3);
        break;
    case c::Kind::dodge:
        for (int i = 0; i < 4; ++i) {
            int k = i * 5;
            s.poly({{-13 + k, -7 + k},
                    {-4 + k / 2, -5 + k},
                    {13, -13 + k},
                    {8, -5 + k},
                    {2 + k / 2, -2 + k}},
                   i == 0   ? p.pale
                   : i == 1 ? p.bright
                            : p.mid);
        }
        s.chain({{-13, 10}, {-1, 4}, {14, -14}}, p.core);
        flare(9, -8, 4);
        flare(-10, 4, 2);
        break;
    case c::Kind::heal:
        for (int d : {-1, 1}) {
            s.poly({{d * 3, 12}, {d * 6, 6}, {d * 13, 2}, {d * 10, 9}}, p.bright);
            s.line(0, 13, d * 10, 7, p.mid);
        }
        s.box(-3, -12, 7, 19, p.bright);
        s.box(-9, -6, 19, 7, p.bright);
        s.box(-2, -11, 5, 17, p.pale);
        s.box(-8, -5, 17, 5, p.pale);
        s.box(-1, -10, 3, 15, p.core);
        s.box(-7, -4, 15, 3, p.core);
        flare(10, -10, 3);
        flare(-11, 0, 2);
        break;
    case c::Kind::miss:
        for (int i = 0; i < 3; ++i) {
            int k = i * 6;
            s.box(-13 + i * 2, -6 + k, 19 - i, 2, i == 1 ? p.core : p.bright);
            s.box(-5, -6 + k, 11, 1, p.pale);
        }
        s.chain({{6, -6}, {9, -7}, {9, -10}, {5, -11}, {4, -9}}, p.bright);
        s.chain({{6, 1}, {12, 0}, {14, -3}, {13, -5}, {11, -5}}, p.core);
        s.chain({{6, 6}, {10, 8}, {9, 11}, {6, 12}, {5, 10}}, p.bright);
        break;
    }
}
inline void insignia() {
    type();
    for (int i = 0; i < 7; ++i) {
        const int x = 580 + i % 4 * 46, y = 82 + i / 4 * 43;
        medal({x, y, 37, 37, x + 18, y + 18}, i);
    }
    // White silhouette for the short contact rim. Kept on the same page.
    for (int i = 0; i < 2; ++i) {
        const Pad s{580 + 86 * i, 180, 80, 72, 580 + 86 * i, 180};
        for (int y = 0; y < 72; ++y) {
            for (int x = 0; x < 80; ++x) {
                if (image[432 + y][(i == 0 ? 2 : 4) * 80 + x].a != 0) {
                    s.dot(x, y, 0xffffff);
                }
            }
        }
    }
}
} // namespace art
