#pragma once
#include "valley.hpp"

namespace art {
constexpr RGB void_ink = 0x080c1c, stone = 0x262541, bevel = 0x484369, shine = 0x766788;
constexpr RGB bronze = 0x985442, gold = 0xe8a454, candle = 0xffebae;

inline void vine(int x, int y, int length) {
    const int dir = roll(2) ? 1 : -1;
    for (int k = 0; k < length; ++k) {
        x += roll(3) - 1;
        world.box(x, y + k, 1, 2, 0x121a33);
        if (roll(3) == 0) {
            const int side = (k & 2) ? dir : -dir;
            const int len = 1 + roll(3);
            world.line(x, y + k, x + side * len, y + k + len, roll(2) ? 0x2a4656 : 0x225562);
            world.line(x + side, y + k, x + side * (len + 1), y + k + len, 0x142d41);
        }
    }
}
inline void chain(int x, int y, int side, int sag, int length) {
    for (int i = 0; i <= length; ++i) {
        const double u = double(i) / length;
        const int h = rnd(4 * u * (1 - u) * sag + u * 7);
        world.box(x + side * i, y + h, 1, 2 + (i % 4 == 0), void_ink);
        if (i % 4 == 1) {
            world.dot(x + side * i, y + h, bronze);
        }
    }
}
inline void stone_block(int x, int y, int w, int h, int side) {
    world.box(x, y, w, h, void_ink);
    world.box(x + 1, y, w - 2, h - 1, stone);
    world.box(x + 2, y + 1, w - 4, h - 3, 0x22213c);
    world.box(x + 2, y, w - 4, 1, bevel);
    const int edge = side > 0 ? x + 1 : x + w - 2;
    world.box(side > 0 ? edge : edge - 3, y + 1, 4, h - 2, 0x373655);
    world.box(edge, y + 1, 1, h - 2, 0x555076);
    for (int i = 0; i < w / 2; ++i) {
        const int px = x + 2 + roll(w - 5), py = y + 1 + roll(h - 2), span = 1 + roll(2);
        world.box(px, py, span, 1, roll(2) ? 0x13172e : 0x343450);
    }
}
inline void standard(int x, int y, int side, int length) {
    const auto px = [&](int a, int b, RGB c) { world.dot(x + side * a, y + b, c); };
    for (int u = 0; u < 19; ++u) {
        const int bottom = length - roll(6) - std::abs(10 - u) + (u % 4 == 3 ? 5 : 0);
        for (int v = 0; v < bottom; ++v) {
            if (v > length * 2 / 3 && roll(16) == 0) {
                continue;
            }
            const int col = u + rnd(2. * std::sin(v * .095)) + v / 13;
            RGB c = u < 3 || u == 11 ? 0x9c3955 : u < 9 ? 0x772541 : 0x501e3b;
            if (u == 0 || u == 18 || v < 2) {
                c = 0x3a1930;
            } else if (u == 2 || u == 16 || v == 4 || v == bottom - 3) {
                c = 0xc37c4e;
            } else if (std::abs(9 - u) * 2 + std::abs(v - 20) == 10 || (u == 9 && v > 16 && v < 36) ||
                       (v == 20 && u > 6 && u < 12)) {
                c = gold;
            }
            px(col, v, c);
        }
    }
    world.box(x - (side < 0 ? 22 : 4), y - 1, 27, 2, bronze);
    world.box(x - (side < 0 ? 22 : 4), y - 1, 27, 1, gold);
    world.ellipse(x + side * 23, y, 2, 2, bronze);
    px(23, -1, candle);
}
inline void column(int x, int side, int rise, int base_y) {
    const int top = base_y - rise;
    for (int y = top; y < base_y; y += 12) {
        stone_block(x - 12, y, 25, 12, side);
    }
    for (int dx : {-9, -6, 6, 9}) {
        world.box(x + dx, top, 1, rise, side * dx < 0 ? 0x484063 : 0x11152e);
    }
    world.box(x - 4, top + 3, 9, rise - 6, 0x0e142b);
    for (int y = top + 11; y < base_y - 10; y += 20) {
        const RGB c = y < -55 ? 0x4d4970 : 0x876277;
        world.line(x - 3, y, x, y - 5, c);
        world.line(x + 3, y, x, y - 5, c);
        world.line(x - 3, y, x, y + 5, c);
        world.line(x + 3, y, x, y + 5, c);
        world.box(x, y - 1, 1, 3, bronze);
        world.box(x, y + 7, 1, 6, 0x50405c);
    }
    for (const int y : {top, base_y - 13}) {
        stone_block(x - 15, y - 4, 31, 8, side);
        world.box(x - 15, y - 3, 31, 1, 0xa86c5b);
        world.box(x - 14, y + 1, 29, 1, 0x764149);
        for (int i = -11; i <= 11; i += 5) {
            world.dot(x + i, y - 1, gold);
        }
    }
    stone_block(x - 19, top - 12, 39, 8, side);
    stone_block(x - 17, base_y - 9, 35, 9, side);
    stone_block(x - 20, base_y, 41, 6, side);
    standard(x + side * 8, top - 4, side, side < 0 ? 76 : 67);
    for (int i = 0; i < 15; ++i) {
        const int start = x - 21 + roll(36);
        vine(start, top - 13, 4 + roll(24));
    }
}

inline void ruins() {
    for (int side : {-1, 1}) {
        for (int x = 244; x < 340; x += 24) {
            column(x * side, side, 71 + roll(51), 3);
        }
        const int h = side < 0 ? 85 : 74;
        const int x = side * (side < 0 ? 149 : 153);
        for (int j = 0; j < 60; ++j) {
            const int b = rnd(78 * std::sin(j / 47.));
            world.box(x + j * side, -h - b - 27, 1, 25, 0x181d36);
            world.box(x + j * side, -h - b - 21, 1, 2, bevel);
            world.box(x + j * side, -h - b - 6, 1, 1, 0x585173);
            if (j % 6 == 0) {
                world.box(x + j * side, -h - b - 20, 1, 19, void_ink);
            }
            if (roll(8) == 0) {
                vine(x + j * side, -h - b - 6, roll(32) + 9);
            }
        }
        chain(x, -h - 18, side, 21, 91);
        chain(x, -h - 10, side, 24, 63);
        column(x, side, h, 3);
        for (int i = 0; i < 12; ++i) {
            const int trunk = (190 + roll(133)) * side;
            pine(trunk, 20, roll(155) + 42, 0x0b1128, 0x242947);
        }
    }
}

inline void steps() {
    // Flagstones recede in increasingly narrow rows.
    world.box(-320, -5, 640, 133, 0x0b0e21);
    int y = -6;
    for (int row = 0; row < 17; ++row) {
        const int depth = row / 2 + 3;
        for (int x = -340 + roll(14); x < 320;) {
            const int length = roll(10) + row * 3 + 11;
            const auto shade = std::min(1., std::abs(x) / 290. + row / 14.);
            const auto fill = blend(roll(2) ? 0x3b3957 : 0x2e304f, 0x0b1022, shade);
            world.box(x, y, length - 1, depth - 1, fill);
            world.box(x + 1, y, length - 3, 1, blend(0x716484, fill, .25 + shade));
            for (int j = 0; j < length / 6; ++j) {
                const int px = x + 1 + roll(length - 4), py = y + 1 + roll(depth - 2),
                          span = roll(3) + 1;
                world.box(px, py, span, 1, roll(2) ? 0x171932 : 0x1e1d39);
            }
            x += length;
        }
        y += depth;
    }
    for (int i = 0; i < 3; ++i) {
        const int rx = 102 - 13 * i, ry = 20 - i * 3;
        for (int j = 8; j >= 0; --j) {
            const auto c = j > 6 ? void_ink : j == 1 ? 0x796181 : j < 4 ? 0x353250 : 0x231f3a;
            world.ellipse(0, 12 - i * 6 + j, rx, ry, uint32_t(c));
        }
        for (int k = -8; k < 9; ++k) {
            const int x = rnd(std::sin(k * .18) * (rx - 1));
            const int h = rnd(std::cos(k * .18) * ry);
            world.box(x, 14 - i * 6 + h, 1, 6, void_ink);
            world.box(x + 1, 14 - i * 6 + h, 1, 4, 0x554164);
        }
    }
    world.ellipse(0, 0, 76, 14, 0x796481);
    world.ellipse(0, 0, 72, 13, 0x413653);
    world.ellipse(0, 0, 66, 12, 0xaf725d);
    world.ellipse(0, 0, 63, 11, 0x2c2844);
    world.ellipse(0, 0, 49, 9, 0x56435c);
    world.ellipse(0, 0, 46, 8, 0x1c1c36);
    world.ellipse(0, 0, 34, 6, 0xb26a50);
    world.ellipse(0, 0, 31, 5, 0x2a2037);
    for (int i = 0; i < 32; ++i) {
        const double a = i * 6.283185 / 32;
        world.line(rnd(54 * std::cos(a)), rnd(10 * std::sin(a)), rnd(61 * std::cos(a)),
                   rnd(11 * std::sin(a)), 0x997460);
        if (i % 4 == 0) {
            world.ellipse(rnd(56 * std::cos(a)), rnd(10 * std::sin(a)), 2, 1, gold);
        }
    }
    for (int i = -1; i <= 1; ++i) {
        const int x = i * 35;
        world.ellipse(x, 23 - 2 * std::abs(i), 5, 4, void_ink);
        world.ellipse(x, 23 - 2 * std::abs(i), 4, 3, bronze);
        world.ellipse(x, 23 - 2 * std::abs(i), 3, 2, 0x37233d);
        world.box(x, 22 - 2 * std::abs(i), 1, 3, gold);
    }
}
inline void torch(int x, int y) {
    world.ellipse(x, y, 10, 2, void_ink);
    for (int j = 0; j < 2; ++j) {
        stone_block(x - 6 + j, y - j * 7 - 6, 13 - j * 2, 7, x > 0 ? 1 : -1);
    }
    world.box(x - 7, y - 15, 15, 3, bronze);
    world.box(x - 6, y - 15, 13, 1, gold);
    world.polygon({{x - 10, y - 21}, {x + 10, y - 21}, {x + 6, y - 15}, {x - 6, y - 15}}, 0x2d1e32);
    world.box(x - 10, y - 21, 21, 2, bronze);
    world.box(x - 9, y - 21, 19, 1, candle);
    for (int i = -2; i <= 2; ++i) {
        world.line(x + i * 4, y - 20, x + i * 3, y - 16, gold);
    }
}
inline void foreground() {
    for (int side : {-1, 1}) {
        for (int i = 0; i < 650; ++i) {
            const int x = 69 + roll(260);
            const int y = std::max(-29, 64 - (x - 69) / 2) + roll(32);
            const int h = 3 + roll(22), d = roll(12) - 6;
            const auto c = roll(3) ? 0x10172c : 0x19223c;
            world.polygon({{x * side, y + 2}, {(x + d) * side, y - h}, {(x + 5) * side, y + 2}},
                          uint32_t(c));
            if (roll(12) == 0) {
                world.box((x + d) * side, y - h, 2, 2, roll(2) ? 0xc05359 : 0x875270);
            }
        }
        for (int i = 0; i < 15; ++i) {
            const int x = 141 + roll(177);
            const int y = 51 - std::min(71, (x - 141) / 2) + roll(24), radius = 21 + roll(27);
            world.ellipse(x * side, y, radius, 8 + roll(19), 0x0a0e20);
        }
        torch(side * 108, 6);
    }
}
} // namespace art
