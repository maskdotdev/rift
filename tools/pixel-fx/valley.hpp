#pragma once
#include "art.hpp"

namespace art {
inline RGB sky(int x, int y) {
    const double t = std::clamp((y + 171.) / 134., 0., 1.);
    const double depth = std::min(1., std::abs(double(x)) / 230);
    RGB c = t < .55 ? blend(0x0a1027, 0x303264, t / .55)
                    : blend(0x303264, 0xb57583, std::pow((t - .55) / .45, 1.5));
    c = blend(c, 0x182340, depth * depth * .65);
    return c;
}
inline void heavens() {
    constexpr int bayer[]{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int y = -oy; y < 20; ++y) {
        for (int x = -ox; x < ox; ++x) {
            const int d = bayer[(y & 3) * 4 + (x & 3)];
            const int quant = (y & ~3) + ((y & 3) * 4 > d ? 4 : 0);
            world.dot(x, y, sky(x, quant));
        }
    }
    for (int i = 0; i < 1040; ++i) {
        const int x = roll(width) - ox, y = roll(185) - 249;
        if (roll(4) == 0 || y < -220) {
            continue;
        }
        const auto c = blend(sky(x, y), 0xb0c4e2, (roll(80) + 16) / 100.);
        if (roll(24) == 0) {
            world.box(x - 1, y, 3, 1, blend(sky(x, y), c, .67));
            world.box(x, y - 1, 1, 3, blend(sky(x, y), c, .67));
        }
        world.dot(x, y, c);
    }
    for (int i = 0; i < 80; ++i) {
        const int x = roll(width) - ox, y = -roll(71) - 50, r = roll(60) + 11;
        const RGB base = sky(x, y);
        const RGB tone = roll(3) ? 0x492f66 : 0xe5a6ac;
        const RGB c = blend(base, tone, .12 + roll(20) / 100.);
        for (int j = 0; j < 23; ++j) {
            const int dx = roll(r) - r / 2, h = roll(5);
            const int span = roll(r / 2) + 1;
            world.box(x + dx, y + (dx - r) / 12 + h, span, 1 + roll(2), c);
        }
    }
    for (int i = 0; i < 100; ++i) {
        int x = roll(width) - ox, y = -roll(29) - 45;
        world.box(x, y, 8 + roll(22), 1, blend(sky(x, y), 0xe89d92, .28));
    }
}
inline void mountains(int z, RGB rock, RGB lit, RGB snow, RGB mist) {
    std::array<int, width> ridge{};
    int last = -46;
    for (int x = 0; x < width;) {
        const int run = 10 + roll(34);
        const int next = -28 - roll(39) + z * 9 - std::min(16, std::abs(x - ox) / 6);
        double bump = 0;
        for (int j = 0; j < run && x + j < width; ++j) {
            bump = bump * .69 + roll(5) - 2;
            ridge[size_t(x + j)] = last + rnd(double(j) * (next - last) / run + bump);
        }
        x += run;
        last = next;
    }
    for (int y = -100; y <= 10; ++y) {
        for (int x = 0; x < width; ++x) {
            const int top = ridge[size_t(x)];
            if (y < top) {
                continue;
            }
            const int column = std::clamp(x - (y - top) / 3, 3, width - 4);
            const int slope = ridge[size_t(column - 3)] - ridge[size_t(column + 3)];
            RGB c = slope < 0 ? rock : lit;
            if (top < -53 + z * 8 && y - top <= roll(4) + std::max(0, slope) * 2) {
                c = slope >= 0 ? snow : blend(lit, snow, .35);
            }
            const auto fog = std::clamp((y + 62 - z * 9) / 40., 0., 1.);
            world.dot(x - ox, y, blend(c, mist, fog * .87));
        }
    }
}

inline void spire(int x, int y, int r, int height_px, int roof, RGB color, RGB light) {
    world.box(x - r, y - height_px, r * 2 + 1, height_px, color);
    world.box(x - r, y - height_px, std::max(1, r / 2), height_px, light);
    const int top = y - height_px - roof;
    world.polygon({{x - r - 2, y - height_px}, {x, top}, {x + r + 2, y - height_px}}, color);
    world.line(x - r - 1, y - height_px, x, top, light);
    world.box(x, top - 6, 1, 9, color);
    world.box(x - 1, top - 3, 3, 1, color);
    world.box(x - r - 1, y - height_px + 1, 2 * r + 3, 1, light);
    world.box(x - r - 1, y - height_px + 3, 2 * r + 3, 1, color);
    for (int row = y - height_px + 5; row < y - 2; row += 6) {
        for (int j = -r + 2; j < r; j += 3) {
            world.box(x + j, row, 1, 2, roll(4) ? 0x292344 : 0xe3a573);
        }
    }
}
inline void citadel() {
    constexpr RGB dark = 0x272345, side = 0x49416c;
    world.polygon({{65, -19}, {90, -48}, {112, -64}, {143, -45}, {166, -23}}, 0x39345a);
    for (int i = 0; i < 14; ++i) {
        const int x = 78 + roll(69);
        const int r = 2 + roll(3), h = 10 + roll(21);
        spire(x, -38, r, h, 7 + roll(11), 0x413860, 0x62517c);
    }
    spire(107, -46, 6, 35, 23, dark, side);
    spire(93, -44, 4, 21, 16, dark, side);
    spire(119, -43, 4, 27, 14, dark, side);
    world.box(107, -119, 1, 19, dark);
    world.polygon({{108, -118}, {120, -116}, {114, -114}, {116, -113}, {108, -114}}, 0x9c5972);
    for (int i = 0; i < 19; ++i) {
        const int x = 71 + roll(73);
        const int r = 2 + roll(3), h = 11 + roll(17);
        spire(x, -26, r, h, 7 + roll(12), dark, 0x42355e);
    }
    for (int i = 0; i < 8; ++i) {
        const int x = 36 + i * 16;
        world.box(x, -42, 3, 25, dark);
        world.box(x - 2, -44, 18, 3, dark);
        for (int u = 0; u < 6; ++u) {
            world.box(x + 3, -41 + u, (7 - u) / 2, 1, dark);
            world.box(x + 16 - (7 - u) / 2, -41 + u, (7 - u) / 2, 1, dark);
        }
    }
}

inline void pine(int x, int y, int h, RGB front, RGB glint) {
    world.box(x, y - h, 1, h, front);
    for (int k = 3; k < h - 1; k += 2 + roll(4)) {
        const int w = k / 4 + 1;
        for (int dir : {-1, 1}) {
            const int reach = w * (5 + roll(5)) / 9;
            for (int i = 0; i <= reach; ++i) {
                const int dy = (i * 2) / 3 + roll(2);
                const int size = 1 + (reach - i) / 2 + (i < 2 ? 2 : 0);
                world.box(x + dir * i, y - h + k + dy, 1, size, front);
                if (dir * x < 0 && roll(4) == 0) {
                    world.dot(x + dir * i, y - h + k + dy - 1, glint);
                }
            }
        }
    }
}
inline void valley() {
    heavens();
    mountains(0, 0x544270, 0x795980, 0xc78792, 0xce8796);
    mountains(1, 0x34335c, 0x504269, 0x916681, 0x926489);
    citadel();
    for (int layer = 0; layer < 3; ++layer) {
        const RGB tones[]{0x342b55, 0x222345, 0x121933};
        const RGB lights[]{0x71517a, 0x463561, 0x313157};
        for (int x = -ox; x < ox; x += 1 + roll(4)) {
            const int side = std::max(0, std::abs(x) - 53);
            const int y =
                -13 - std::min(49, side / 4) + layer * 8 + rnd(6 * std::sin(x / 24.)) + roll(8);
            const int h = roll(17) + 4 + layer * 2 + std::min(42, side / 5);
            world.box(x - 3, y - 2, 7, 115, tones[layer]);
            pine(x, y, h, tones[layer], lights[layer]);
        }
        if (layer == 0) {
            for (int i = 0; i < 76; ++i) {
                const int left = roll(280) - 140, top = -19 - roll(9);
                world.box(left, top, roll(11) + 1, 1, 0x493863);
            }
        }
    }
}
} // namespace art
