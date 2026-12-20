#pragma once
#include "art.hpp"

namespace art {
inline void sunset(Pad s) {
    // Banded clouds catch a low sun above the pass.
    for (int y = -180; y <= -4; ++y) {
        const auto hue = y < -91   ? mix(0x121532, 0xaa405d, double(y + 148) / 57)
                         : y < -62 ? mix(0xaa405d, 0xff9752, double(y + 91) / 29)
                                   : mix(0xff9752, 0xfcd880, double(y + 62) / 50);
        for (int x = -288; x <= 287; ++x) {
            const int d = std::abs(x + 20);
            const double k = .35 * std::min(1., d / 172.) + (pick(24) == 0 ? .025 : 0.);
            s.dot(x, y, mix(hue, 0x402546, k));
        }
    }
    s.halo(-24, -64, 93, 69, 0xff933b, .78);
    s.halo(-24, -63, 53, 53, 0xffda72, .77);
    for (int i = 0; i < 140; ++i) {
        const int x = pick(574) - 287, y = -82 - pick(95);
        s.dot(x, y, mix(s.get(x, y), 0xffdfa5, .15 + .07 * pick(8)));
    }
    for (int j = 0; j < 58; ++j) {
        int x = pick(542) - 280, y = -47 - pick(66), w = 12 + pick(80), h = 2 + pick(7);
        const auto mid = s.get(x, y);
        const auto shade = mix(mid, 0x5f2757, .13 + pick(16) * .02);
        for (int i = 0; i < 11; i++) {
            const int X = x + pick(w) - w / 2, Y = y + pick(h) - h / 2;
            s.box(X, Y, 3 + pick(21), 1 + pick(3), shade);
            if (i % 4 == 1) {
                s.box(X - 3, Y + 3, 8 + pick(22), 1, mix(mid, 0xffc161, .51));
            }
        }
    }
    s.oval(-24, -63, 23, 23, 0xffef9b);
    s.oval(-24, -63, 22, 22, 0xfff9bf);
    for (int i = 0; i < 11; i++) {
        const int y = -76 + pick(34), x = -83 + pick(52), u = x + 17 + pick(43);
        for (int j = x; j < u; ++j) {
            s.over(j, y, 0xff9253, (y + 86) * .012);
        }
    }
    for (int j = 0; j < 3; j++) {
        const int x = 7 + j * 7, y = -68 - pick(8);
        s.chain({{x - 2, y - 1}, {x, y}, {x + 1, y - 2}, {x + 3, y - 2}}, 0x954056);
    }
}
inline void pine(Pad s, int x, int y, int h, Ink ink) {
    s.box(x, y - h, 1, h, ink);
    for (int i = 2; i < h; i += 2) {
        const int r = 1 + i / 6;
        s.line(x, y - h + i, x - r + pick(2), y - h + i + 2, ink);
        s.line(x, y - h + i, x + r - pick(2), y - h + i + 2, ink);
        s.box(x - r + 1, y - h + i + 1, 2 * r - 1, 1, ink);
    }
}
inline void ridges(Pad s) {
    constexpr Ink base[]{0xdf6154, 0xb14655, 0x733250, 0x47203c, 0x261d39};
    for (int j = 0; j < 5; ++j) {
        const auto hue = base[j];
        int n = 0;
        for (int x = -288; x < 288; ++x) {
            const double k = double(x + 31 * j);
            n = std::clamp(n + pick(3) - 1, -3, 3);
            const int y = -51 + j * 9 - std::min(32, std::abs(x + 8) / 5) +
                          rnd(6 * std::sin(k * .056) + 6 * std::sin(k * .081) + 3 * std::sin(k * .14)) +
                          n;
            const int foot = -10 + j;
            for (int yy = y; yy < foot; ++yy) {
                const double band = double((yy - y) / 3) * 3. / double(foot - y);
                s.dot(x, yy, mix(hue, j == 4 ? 0x36223b : 0xff9763, .34 * band * band));
            }
            if (pick(8) == 0) {
                const int side = x < 0 ? -1 : 1;
                s.line(x, y + 1, x - side * 3, y + 4, mix(hue, 0xffb269, .28));
            }
            if (j > 0 && pick(3) == 0) {
                pine(s, x, y + 1, 2 + pick(j * 3 + 1), hue);
            }
        }
    }
}
inline void pagoda(Pad s, int floors, int half, Ink dark, Ink warm, bool close) {
    int y = 0;
    for (int k = 0; k < floors; ++k) {
        const int w = half - 2 * k, h = close ? 9 : 6;
        const int g = w * 2 / 3;
        s.box(-g, y - h, g * 2 + 1, h, dark);
        s.box(-g, y - h, 2, h, warm);
        for (int i = -g + 3; i < g - 1; i += 3) {
            s.box(i, y - h + 1, 2, close ? 4 : 2, pick(5) ? warm : 0xffb459);
            if (close) {
                s.dot(i, y - h + 1, 0xffdb79);
            }
        }
        y -= h;
        s.box(-g - 2, y - 1, 2 * g + 5, 2, dark);
        s.poly({{-w - 2, y - 4},
                {-w + 3, y - 3},
                {-g + 3, y - 5},
                {0, y - 9},
                {g - 3, y - 5},
                {w - 3, y - 3},
                {w + 2, y - 4},
                {w - 1, y},
                {-w + 1, y + 1}},
               dark);
        s.chain({{-w - 2, y - 5}, {-w + 2, y - 4}, {-g + 2, y - 6}, {0, y - 10}}, warm);
        s.box(-w + 1, y - 2, 2 * w - 1, 1, mix(dark, warm, .34));
        if (close) {
            s.dot(-w - 1, y - 6, warm);
            s.dot(w + 1, y - 5, warm);
            for (int i = -w + 2; i < w - 1; i += 3) {
                s.dot(i, y - 1, warm);
            }
        }
        y -= 6;
    }
    s.line(0, y - 12, 0, y + 2, dark);
    s.box(-1, y - 9, 3, 1, dark);
    s.dot(0, y - 12, 0xff9c56);
}
inline void temple(Pad s) {
    s.poly({{33, -19}, {44, -41}, {63, -47}, {76, -46}, {100, -30}, {114, -13}}, 0x342039);
    pagoda(s.shift(66, -44), 3, 17, 0x311e39, 0xb54845, true);
    pagoda(s.shift(43, -36), 2, 10, 0x552743, 0xcd5847, false);
    pagoda(s.shift(87, -32), 2, 11, 0x40203c, 0xaa4444, false);
    for (int x = 19; x < 147; x += 3) {
        const int y = -20 - std::max(0, (48 - std::abs(x - 72))) / 2;
        pine(s, x, y, 5 + pick(12), 0x281e36);
        if (pick(3) == 0) {
            s.box(x, y + 3, 3, 1, 0xed7542);
        }
    }
    for (int i = 0; i < 26; ++i) {
        const int x = 36 + pick(81), y = -18 - pick(16);
        s.box(x, y, 1 + pick(4), 1, 0x6b3041);
    }
    for (int i = 0; i < 5; ++i) {
        auto a = s.shift(-92 + i * 5, -26 + i * 3);
        const int w = 14 - i;
        a.box(-w, -18, 3, 22, 0x3d1830);
        a.box(w - 2, -18, 3, 22, 0x3d1830);
        a.box(-w - 4, -21, w * 2 + 9, 3, 0x301831);
        a.box(-w - 1, -15, w * 2 + 3, 2, 0x591c30);
        a.box(-w, -18, 1, 17, 0xc84b2e);
        a.box(-w - 5, -22, 5, 1, 0x47203b);
        a.box(w + 2, -22, 4, 1, 0x47203b);
    }
}
inline void lake(Pad s) {
    // Broken horizontal reflections. The pier above them is on a separate visual plane.
    for (int y = -13; y < 108; ++y) {
        const auto c = mix(0xd7674d, 0x201d32, double(y + 14) / 30.);
        for (int x = -288; x < 288; x++) {
            auto a = mix(c, 0x17172b, .89 * std::min(1., std::abs(x + 22) / 77.));
            if (pick(12) == 0) {
                a = mix(a, 0x913444, .14);
            }
            s.dot(x, y, a);
        }
        for (int i = 0; i < 19; ++i) {
            const int x = pick(259) - 145;
            s.box(x, y, 1 + pick(7), 1, mix(s.get(x, y), 0xff8c55, pick(7) * .042));
        }
        s.box(-24 + pick(23) - 12, y, 2 + pick(10), 1, mix(c, 0xffc872, pick(8) * .084));
    }
}
inline void bridge(Pad s) {
    for (int x = -285; x < 288; x += 24) {
        s.box(x, -18, 4, 24, 0x32172a);
        s.box(x, -18, 1, 13, 0xb14328);
        s.box(x - 1, -19, 6, 3, 0x25162a);
        s.box(x, -19, 4, 1, 0xd46631);
        s.box(x + 1, -21, 2, 2, 0x522133);
    }
    for (int y : {-16, -9}) {
        s.box(-288, y, 576, 3, 0x2a162a);
        s.box(-288, y, 576, 1, y == -16 ? 0x97402a : 0x71302a);
        for (int i = 0; i < 49; ++i) {
            s.box(pick(570) - 288, y, pick(6) + 1, 1, 0xdc6330);
        }
    }
    for (int y = -6; y < 14; ++y) {
        const auto c = mix(0x69323b, 0x392132, double(y + 6) / 21.);
        s.box(-288, y, 576, 1, c);
        for (int j = 0; j < 50; ++j) {
            const int x = pick(572) - 286, r = std::abs(x + 18);
            s.box(x, y, 1 + pick(9), 1,
                  mix(c, 0xf68749, (1. - std::min(.85, double(r) * .012)) * (.08 + pick(8) * .057)));
        }
    }
    for (int x = -298; x < 300; x += 15) {
        const int plank_end = x + x / 5;
        s.line(x, -5, plank_end, 13, 0x21132a);
        s.line(x + 1, -5, plank_end + 1, 13, 0x8e433c);
        for (int i = 0; i < 7; ++i) {
            const int y = pick(11) - 4, dy = pick(5);
            const int top = rnd(x * (1. + (y + 5) * .011)) + 2 + pick(13);
            s.line(top, y, top + rnd(dy * x * .011), y + dy, 0x432537);
        }
        s.box(x + 6, -4, 2, 1, 0x27142b);
        s.box(plank_end + 8, 10, 2, 1, 0x22152b);
        s.box(plank_end + 8, 11, 2, 1, 0x98513b);
    }
    s.box(-288, 13, 576, 3, 0x231329);
    s.box(-288, 13, 576, 1, 0x994837);
    s.box(-288, 16, 576, 6, 0x36192c);
    s.box(-288, 16, 576, 1, 0x632638);
    s.box(-288, 22, 576, 3, 0x1e1327);
    for (int x = -288; x < 293; x += 32) {
        s.box(x, 16, 3, 7, 0x1f1425);
        s.dot(x + 1, 18, 0x9b523f);
        s.line(x, 24, x + 15, 39, 0x171126);
        s.line(x, 25, x + 15, 40, 0x171126);
        s.line(x + 31, 24, x + 15, 39, 0x161127);
        s.line(x + 31, 25, x + 15, 40, 0x161127);
        s.box(x + 12, 24, 8, 84, 0x151226);
        s.box(x + 12, 24, 1, 70, 0x331b2d);
        s.box(x + 10, 25, 12, 2, 0x120e20);
    }
    for (int i = 0; i < 103; ++i) {
        const int x = pick(459) - 236, y = pick(18) - 5;
        s.box(x, y, 2 + pick(2), 1, 0x4d1f2b);
        s.dot(x + 1, y - 1, pick(3) ? 0xbd4526 : 0xeb762f);
    }
}
inline void foliage(Pad s, int x, int y, int r, int level) {
    constexpr Ink leaves[]{0x221329, 0x3d162c, 0x75192c, 0xa92626, 0xd63c1f, 0xfc702c, 0xffb146};
    for (int i = 0; i < r * 5; ++i) {
        const int dx = pick(2 * r) - r, dy = pick(r) - r / 2;
        if (dx * dx + dy * dy * 3 > r * r) {
            continue;
        }
        const int shade = std::clamp(level + pick(2) - dy * 4 / r, 0, 5);
        const int n = 1 + pick(4);
        s.box(x + dx, y + dy, n, 1 + pick(3), leaves[shade]);
        s.box(x + dx - 1, y + dy + 1, 2, 1, leaves[shade]);
        if (pick(4) == 0) {
            s.dot(x + dx + 1, y + dy - 1, leaves[shade + 1]);
        }
    }
}
inline void maple(Pad s, int sign) {
    const auto X = [&](int x) { return x * sign; };
    for (int i = 0; i < 54; ++i) {
        const int x = 86 + pick(113), y = -120 + pick(46) + std::max(0, x - 116) / 2;
        foliage(s, X(x), y, 12 + pick(17), 1 + pick(3));
    }
    const int low = sign == 1 ? 0 : 9;
    s.poly({{X(182), 10},
            {X(135), 10},
            {X(144), -19},
            {X(146), -32},
            {X(130), -67},
            {X(116), -82},
            {X(153), -114},
            {X(186), -93}},
           0x170f21);
    for (int k = 0; k < 7; k++) {
        const int y = -48 - k * 9 - low, x = 142 - pick(22), end = 67 - pick(43);
        s.poly({{X(155), y + 13},
                {X(x), y},
                {X(x - 28), y - 8},
                {X(end), y - 8 - pick(22)},
                {X(x - 24), y - 15},
                {X(162), y - 9}},
               0x1c1126);
        s.chain({{X(151), y + 10}, {X(x), y}, {X(x - 28), y - 8}, {X(end), y - 17}}, 0x452032);
        for (int j = 0; j < 9; ++j) {
            const int xx = end + pick(x - end);
            const int yy = y - 16 + pick(16);
            if (xx < 67 && yy > -86) {
                continue;
            }
            foliage(s, X(xx), yy, 7 + pick(12), xx < 100 ? 2 + pick(3) : pick(3));
            s.line(X(xx + 8), yy + 1, X(xx), yy - 2, 0x34172a);
        }
    }
    for (int i = 0; i < 90; i++) {
        const int x = 76 + pick(98), y = -128 + pick(34);
        foliage(s, X(x), y, 8 + pick(17), pick(3));
    }
    for (int j = 0; j < 6; ++j) {
        const int base = 107 + j * 9;
        s.chain({{X(base), -84}, {X(base - 3), -76}, {X(base - 3), -67 + pick(25)}}, 0x281227);
    }
    for (int i = 0; i < 23; ++i) {
        foliage(s, X(131 + pick(54)), pick(20) + 11, 8 + pick(10), pick(3));
    }
}
inline void stoneLamp(Pad s) {
    s.box(-6, -3, 13, 5, 0x181326);
    s.box(-5, -4, 11, 1, 0x73403e);
    s.box(-3, -12, 7, 9, 0x21162c);
    s.box(-2, -12, 2, 8, 0x7b3a39);
    s.box(-5, -14, 11, 3, 0x24142a);
    s.box(-5, -14, 11, 1, 0xc65624);
    s.box(-4, -22, 9, 8, 0x241629);
    s.box(-3, -21, 7, 7, 0xff741f);
    s.box(-2, -21, 4, 6, 0xffe17b);
    s.box(1, -22, 1, 8, 0xb23c1d);
    s.poly({{-8, -21}, {-7, -23}, {-1, -26}, {0, -29}, {2, -26}, {7, -23}, {8, -21}}, 0x1a162a);
    s.chain({{-7, -23}, {-1, -26}, {0, -28}}, 0x9a4938);
    s.box(-8, -22, 17, 1, 0x742339);
    s.halo(0, -18, 16, 16, 0xff6324, .28);
}
inline void pass() {
    const auto s = field;
    sunset(s);
    ridges(s);
    temple(s);
    lake(s);
    bridge(s);
    maple(s, -1);
    maple(s, 1);
    for (int dir : {-1, 1}) {
        for (int x : {98, 178}) {
            stoneLamp(s.shift(x * dir, -5));
        }
        for (int i = 0; i < 47; ++i) {
            const int x = dir * (103 + pick(107)), y = pick(17) + 5;
            s.line(x, y, x + pick(9) - 5, y - pick(10), 0x170f22);
        }
    }
    for (int y = 25; y < 108; y++) {
        for (int x = -288; x < 288; x++) {
            s.over(x, y, 0x0e0d1a, double(y - 25) / 49.);
        }
    }
}
} // namespace art
