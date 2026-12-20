#pragma once
#include "art.hpp"

namespace art {
// The feet are the registration point. The blade, wrist, hips, stance and
// flutter of the silk have separate keys to keep the poses readable when held.
constexpr Ink edge = 0x0e0c21, cold = 0x20203c, deep = 0x292944, blue = 0x3e4463, ice = 0xa2e8db,
              silk = 0xffedbf, gold = 0xffbc58, bronze = 0xc16336, clay = 0x743246, blood = 0x9c163b,
              scarlet = 0xe72b37, flame = 0xff6d37, teal = 0x137179, dusk = 0x164054, sea = 0x22999a,
              foam = 0x62d9bc, iron = 0x60597a;
inline void outline(Pad a) {
    for (int y = a.t + 1; y < a.t + a.h - 1; ++y) {
        for (int x = a.l + 1; x < a.l + a.w - 1; ++x) {
            if (image[y][x].a != 255) {
                continue;
            }
            for (P d : {P{0, -1}, P{1, 0}, P{0, 1}, P{-1, 0}}) {
                auto& n = image[y + d.y][x + d.x];
                if (!n.a) {
                    n = {0x0f, 0x0a, 0x20, 254};
                }
            }
        }
    }
    for (int y = a.t; y < a.t + a.h; ++y) {
        for (int x = a.l; x < a.l + a.w; ++x) {
            if (image[y][x].a == 254) {
                image[y][x].a = 255;
            }
        }
    }
}
inline void thick(Pad s, P a, P b, int r, Ink c) {
    const int length = std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), 1});
    for (int i = 0; i <= length; ++i) {
        s.oval(a.x + (b.x - a.x) * i / length, a.y + (b.y - a.y) * i / length, r, r, c);
    }
}
inline void limb(Pad s, P a, P b, int r, Ink c, Ink light) {
    thick(s, a, b, r, edge);
    thick(s, a, b, r - 1, c);
    s.line(a.x, a.y - r + 1, b.x, b.y - r + 1, light);
}
inline void boot(Pad s, P hip, P knee, int toe, int dir, bool heavy) {
    const int r = heavy ? 5 : 4;
    const P ankle{toe - 4 * dir, -4};
    limb(s, hip, knee, r + 1, cold, blue);
    limb(s, knee, ankle, r - 1, heavy ? deep : edge, heavy ? clay : blue);
    for (int i = 0; i < 3; ++i) {
        const int x = ankle.x + (knee.x - ankle.x) * (i + 1) / 4,
                  y = ankle.y + (knee.y - ankle.y) * (i + 1) / 4;
        s.line(x - r + 2, y - 1, x + r - 3, y, heavy ? iron : blue);
        s.dot(x + dir * (r - 2), y, heavy ? bronze : ice);
    }
    s.oval(knee.x, knee.y, r - 1, r - 2, deep);
    s.line(knee.x - r + 2, knee.y - 2, knee.x + r - 2, knee.y - 2, heavy ? bronze : blue);
    s.poly({{ankle.x - 3 * dir, -4},
            {ankle.x + 2 * dir, -4},
            {toe + 2 * dir, -2},
            {toe + 2 * dir, 0},
            {ankle.x - 3 * dir, 0}},
           edge);
    s.line(ankle.x - 2 * dir, -1, toe + 2 * dir, -1, heavy ? clay : blue);
    s.line(ankle.x + 2 * dir, -3, toe + dir, -2, heavy ? gold : ice);
}
inline void blade(Pad s, P h, P tip) {
    const int d = std::max(1, std::max(std::abs(tip.x - h.x), std::abs(tip.y - h.y)));
    auto point = [&](int along, int up) {
        return P{h.x + ((tip.x - h.x) * along + (tip.y - h.y) * up) / d,
                 h.y + ((tip.y - h.y) * along - (tip.x - h.x) * up) / d};
    };
    const P tail = point(-9, 0), mid = point(2 * d / 3, -1), root = point(4, 0);
    thick(s, tail, root, 1, edge);
    s.line(tail.x, tail.y, root.x, root.y, bronze);
    s.oval(tail.x, tail.y, 1, 1, gold);
    auto pair = [&](int k, Ink c) {
        const P t = point(4, k), m = point(2 * d / 3, k - 1);
        s.chain({t, m, tip}, c);
    };
    pair(-2, blue);
    pair(-1, 0x65b8d2);
    pair(0, ice);
    pair(1, 0xfffee8);
    const P a = point(4, 4), b = point(4, -4);
    thick(s, a, b, 1, edge);
    s.line(a.x, a.y, b.x, b.y, gold);
    s.oval(root.x, root.y, 1, 1, bronze);
    s.dot(root.x, root.y - 1, silk);
    s.dot(mid.x, mid.y, 0xffffff);
}
struct RoninKey {
    int hip, low, lean, spread, wave;
    P hand, tip;
};
constexpr RoninKey forms[]{
    {0, 0, 1, 0, -2, {10, -21}, {39, -37}},                                           // waiting
    {0, 1, 1, 0, 2, {10, -20}, {39, -35}},   {-3, 4, 2, 1, 5, {6, -15}, {33, -40}},   // gather
    {-6, 6, 1, 3, 3, {-2, -16}, {-32, -29}}, {-2, 6, 6, 4, -1, {0, -19}, {-31, -18}}, // release
    {1, 5, 7, 6, -6, {13, -15}, {40, -6}},   {3, 5, 6, 7, -5, {18, -19}, {47, -26}},  // contact
    {4, 4, 5, 7, -4, {17, -23}, {43, -43}},  {1, 3, 4, 4, 2, {15, -27}, {36, -54}},   // follow-through
    {-1, 2, 2, 2, 4, {10, -26}, {15, -58}},  {-2, 1, 0, 0, 1, {6, -25}, {2, -56}},    // salute
    {0, 0, 0, 0, -4, {9, -24}, {25, -51}},
};
inline void ronin(Pad s, RoninKey k) {
    const P hip{k.hip, -17 + k.low}, neck{k.hip + k.lean, -32 + k.low};
    const int stride = k.spread;
    const auto a = s.shift(neck.x, neck.y);
    // The long rear knot has a split, double-sided tail.
    const int w = k.wave;
    a.poly({{-5, 0},
            {-15, -2},
            {-29, 2 + w},
            {-41, w},
            {-53, 5 + w},
            {-45, -2 + w},
            {-53, -5 + w},
            {-36, -5 + w},
            {-27, -2 + w},
            {-13, -7},
            {-3, -4}},
           blood);
    a.poly({{-7, -2},
            {-20, -2},
            {-29, 1 + w},
            {-38, -2 + w},
            {-50, 2 + w},
            {-42, -3 + w},
            {-48, -5 + w},
            {-30, -3 + w},
            {-13, -7}},
           scarlet);
    a.chain({{-47, -5 + w}, {-32, -4 + w}, {-26, -3 + w}, {-14, -7}, {-8, -6}}, flame);
    a.poly({{-4, -2}, {-12, 5}, {-25, 9 - w}, {-39, 7 - w}, {-26, 5 - w}, {-21, 1}, {-8, -3}}, blood);
    a.chain({{-35, 6 - w}, {-25, 7 - w}, {-12, 1}, {-7, -2}}, scarlet);
    // Scabbard and legs.
    const P scab{hip.x - 34, hip.y + 8};
    thick(s, {hip.x + 7, hip.y - 2}, scab, 2, edge);
    s.line(hip.x, hip.y - 2, scab.x, scab.y - 1, clay);
    s.box(scab.x - 2, scab.y - 1, 3, 3, gold);
    boot(s, hip, {hip.x - 8 - stride, -10 + k.low / 2}, -14 - stride, -1, false);
    boot(s, hip, {hip.x + 10 + stride, -11 + k.low / 2}, 14 + stride, 1, false);
    auto f = s.shift(hip.x, hip.y);
    f.poly({{-7, -6}, {4, -4}, {12, 6}, {3, 9}, {-2, 5}, {-9, 11}, {-17, 9}, {-26, 3}, {-13, 2}}, dusk);
    f.poly({{-6, -5}, {0, -2}, {-10, 9}, {-18, 7}, {-24, 3}, {-16, 3}}, teal);
    f.chain({{-27, 2}, {-15, 3}, {-7, -5}}, foam);
    f.chain({{-20, 6}, {-11, 6}, {-6, 1}}, sea);
    f.poly({{0, -3}, {5, -2}, {12, 5}, {6, 7}}, teal);
    f.chain({{6, 0}, {12, 5}, {9, 6}}, ice);
    f.line(-6, 7, -3, 4, gold);
    f.line(-3, 6, -2, 5, bronze);
    // Torso, sash, sword and sleeve.
    s.poly({{hip.x - 9, hip.y},
            {neck.x - 11, neck.y + 2},
            {neck.x + 4, neck.y - 3},
            {neck.x + 7, neck.y + 4},
            {hip.x + 5, hip.y + 1}},
           dusk);
    a.poly({{-14, 2}, {-6, -2}, {2, 0}, {-7, 15}, {-14, 9}, {-21, 10}}, teal);
    a.poly({{-21, 9}, {-12, 1}, {-7, 0}, {-12, 7}}, sea);
    a.chain({{-18, 6}, {-12, 1}, {-7, -1}, {-5, 0}}, ice);
    a.line(4, 1, -1, 10, silk);
    a.line(5, 1, 1, 8, gold);
    f.box(-8, -4, 14, 5, edge);
    f.box(-7, -3, 13, 2, blood);
    f.box(-6, -3, 8, 1, scarlet);
    f.box(2, -4, 4, 4, bronze);
    f.box(2, -4, 3, 2, gold);
    f.dot(3, -3, edge);
    blade(s, k.hand, k.tip);
    const P elbow{(neck.x + k.hand.x) / 2 - 4, k.hand.y + 2};
    limb(s, {neck.x - 5, neck.y + 3}, elbow, 5, teal, foam);
    s.line(neck.x - 9, neck.y + 2, elbow.x - 3, elbow.y, sea);
    s.line(elbow.x - 3, elbow.y + 3, elbow.x + 1, elbow.y + 3, dusk);
    limb(s, elbow, k.hand, 3, cold, ice);
    s.box(elbow.x - 1, elbow.y - 2, 3, 5, teal);
    s.box(elbow.x, elbow.y - 2, 1, 4, gold);
    s.oval(k.hand.x, k.hand.y, 2, 2, clay);
    s.box(k.hand.x - 1, k.hand.y - 2, 3, 2, silk);
    // Face and silk collar, below a sloping woven brim.
    a.oval(0, -5, 7, 7, edge);
    a.poly({{-7, -8}, {5, -8}, {7, -4}, {5, 0}, {0, -1}, {-4, -4}}, cold);
    a.box(2, -6, 5, 2, 0x4ba7b2);
    a.box(4, -6, 3, 1, 0xfcffd3);
    a.line(1, -5, 4, -6, foam);
    a.line(-4, -6, -7, -1, blue);
    a.dot(5, -3, ice);
    a.poly({{-10, -3}, {-1, -1}, {6, -2}, {5, 1}, {0, 4}, {-8, 2}}, blood);
    a.chain({{-10, -3}, {0, -1}, {6, -2}}, flame);
    a.chain({{-6, 0}, {1, 2}, {5, 0}}, scarlet);
    a.box(-10, -4, 4, 5, scarlet);
    a.box(-10, -4, 3, 1, flame);
    a.poly({{-18, -7}, {-3, -17}, {1, -17}, {18, -9}, {16, -7}, {5, -7}, {-3, -6}, {-16, -5}}, clay);
    a.poly({{-17, -7}, {-2, -17}, {2, -16}, {17, -9}, {0, -8}}, bronze);
    a.poly({{-9, -9}, {-1, -17}, {2, -16}, {17, -9}, {5, -9}}, gold);
    for (int i = -13; i < 17; i += 4) {
        a.line(-1, -16, i, -9 + (i < 0), i < 0 ? clay : bronze);
    }
    a.chain({{-17, -7}, {-1, -17}, {2, -16}, {16, -10}}, silk);
    a.chain({{-17, -7}, {-3, -8}, {16, -9}, {18, -9}}, 0xffd77e);
    a.line(-15, -6, 13, -8, edge);
    a.line(3, -8, 14, -9, silk);
    a.box(-4, -17, 5, 2, clay);
    a.box(-3, -18, 4, 2, gold);
    outline(s);
}
inline void heroes() {
    for (int i = 0; i < 12; ++i) {
        int x = i % 6 * 120, y = 288 + i / 6 * 72;
        ronin({x, y, 120, 72, x + 68, y + 66}, forms[i]);
    }
}
} // namespace art

namespace art {
struct WardenKey {
    int hip, low, lean, spread, mane;
    P left, right;
};
constexpr WardenKey responses[]{
    {0, 0, -3, 0, 0, {-19, -18}, {15, -16}},                                             // guard stance
    {0, 1, -3, 0, -1, {-20, -17}, {14, -15}}, {1, 3, 6, 1, -5, {-10, -19}, {21, -24}},   // struck
    {0, 4, 2, 1, -1, {-14, -15}, {19, -16}},  {-2, 5, -5, 1, 3, {-24, -32}, {-15, -25}}, // braced
    {-2, 8, -6, 2, 4, {-24, -12}, {10, -11}},                                            // crouch
    {4, 4, 4, 2, 0, {-16, -24}, {18, -17}},                                              // evade
    {2, 9, 7, 2, -4, {-18, -14}, {14, -17}},                                             // duck
    {0, 0, 1, 0, 4, {-22, -30}, {20, -26}},                                              // channel
};
constexpr Ink plum = 0x39213b, red = 0x76223b, metal = 0xa25559, pearl = 0xf6dfb4;
inline void plate(Pad s, int dir) {
    s.poly({{-6, -5}, {4, -5}, {9, -1}, {11, 6}, {9, 8}, {0, 6}, {-6, 4}}, edge);
    for (int i = 2; i >= 0; --i) {
        const int x = i * dir, y = 3 * i - 4;
        s.poly({{x - 6, y},
                {x + 3, y - 1},
                {x + 7, y + 1},
                {x + 7, y + 3},
                {x + 2, y + 2},
                {x - 5, y + 3}},
               i == 0 ? red : plum);
        s.chain({{x - 5, y}, {x + 2, y - 1}, {x + 7, y + 1}}, i == 0 ? gold : metal);
        s.line(x - 5, y + 2, x + 5, y + 2, i == 0 ? scarlet : red);
        s.dot(x - 3, y + 1, gold);
        s.dot(x + 3, y + 1, bronze);
    }
    s.chain({{-5, -3}, {-3, -6}, {3, -7}, {7, -4}}, bronze);
    s.line(-2, -6, 3, -7, silk);
}
inline void fist(Pad s, P shoulder, P elbow, P knuckle) {
    limb(s, shoulder, elbow, 5, plum, clay);
    limb(s, elbow, knuckle, 5, deep, metal);
    for (int i = 1; i < 4; ++i) {
        const int x = elbow.x + (knuckle.x - elbow.x) * i / 4,
                  y = elbow.y + (knuckle.y - elbow.y) * i / 4;
        s.line(x - 2, y - 3, x + 1, y + 2, iron);
        s.dot(x - 3, y - 2, bronze);
    }
    const auto f = s.shift(knuckle.x, knuckle.y);
    f.oval(0, 0, 5, 4, edge);
    f.oval(-1, -1, 3, 3, plum);
    f.line(-4, 1, -3, -2, clay);
    for (int i = -3; i <= 1; i += 2) {
        f.box(i, -3, 1, 3, metal);
        f.dot(i, -3, pearl);
    }
    f.box(2, -2, 2, 5, blood);
    f.line(2, -3, 4, -1, gold);
}
inline void mask(Pad h) {
    // A ridged iron cap and a brass crescent with two hooked horns.
    h.oval(0, -2, 10, 9, edge);
    h.oval(0, -3, 9, 8, plum);
    h.poly({{-9, -5}, {-5, -11}, {3, -12}, {8, -6}, {3, -7}, {-3, -4}}, red);
    h.chain({{-9, -6}, {-6, -10}, {0, -12}, {4, -11}, {8, -8}}, metal);
    h.line(-3, -10, -5, -6, bronze);
    h.line(5, -9, 7, -5, clay);
    for (int d : {-1, 1}) {
        const int base = -2;
        auto p = h.shift(base, -3);
        p.poly({{0, 0},
                {d * 9, -3},
                {d * 14, -8},
                {d * 17, -16},
                {d * 17, -7},
                {d * 14, -1},
                {d * 9, 2},
                {d * 4, 3}},
               bronze);
        p.poly({{d * 2, 0},
                {d * 9, -3},
                {d * 14, -9},
                {d * 17, -16},
                {d * 16, -7},
                {d * 11, 0},
                {d * 6, 1}},
               gold);
        p.chain({{d * 3, 0}, {d * 9, -3}, {d * 14, -8}, {d * 17, -16}}, silk);
        p.line(d * 14, -3, d * 10, 0, flame);
    }
    h.oval(-2, -4, 4, 4, edge);
    h.poly({{-6, -4}, {-2, -10}, {2, -4}, {-2, 0}}, gold);
    h.poly({{-5, -4}, {-2, -8}, {0, -4}, {-2, -1}}, blood);
    h.line(-2, -7, -3, -4, flame);
    h.dot(-2, -6, silk);
    h.poly({{-10, -2}, {-4, -1}, {8, -3}, {10, 3}, {7, 7}, {4, 11}, {-6, 10}, {-10, 4}}, edge);
    h.poly({{-10, -2}, {-4, 0}, {-7, 2}, {-10, 1}}, scarlet);
    h.poly({{-2, 0}, {6, -2}, {3, 2}, {-3, 3}}, scarlet);
    h.line(-9, 0, -7, 1, 0xffdb60);
    h.line(-2, 2, 4, -1, gold);
    h.line(-2, 1, 2, 0, silk);
    h.poly({{5, 2}, {10, 0}, {9, 6}, {3, 11}, {-6, 11}, {-9, 7}, {-8, 4}, {-4, 2}, {-1, 4}}, red);
    h.poly({{-8, 5}, {-5, 3}, {0, 5}, {6, 3}, {3, 9}, {0, 10}, {-5, 9}}, blood);
    h.line(-7, 5, -5, 4, flame);
    h.line(-4, 4, -2, 5, scarlet);
    h.line(-5, 7, 1, 7, edge);
    h.dot(-1, 8, edge);
    h.poly({{-10, 4}, {-6, 6}, {-5, 10}}, gold);
    h.poly({{4, 6}, {7, 3}, {4, 9}, {2, 10}}, gold);
    h.line(6, 4, 4, 7, silk);
    h.line(-9, 5, -7, 7, silk);
    h.line(-6, 10, 0, 10, scarlet);
    h.poly({{7, 1}, {11, -1}, {14, 7}, {9, 6}, {6, 8}}, plum);
    h.line(9, 1, 11, 5, bronze);
    h.box(9, 7, 3, 2, gold);
    h.line(10, 9, 9, 13, scarlet);
}
inline void warden(Pad s, WardenKey k) {
    const P hip{k.hip, -20 + k.low}, head{k.hip + k.lean, -41 + k.low};
    const auto h = s.shift(head.x, head.y);
    const int w = k.mane;
    // Pale mane, torn cloth and the long rear sleeve of the coat.
    h.poly({{1, -9},
            {12, -11},
            {21, -8 + w},
            {16, -7},
            {26, 3 + w},
            {20, 3 + w},
            {27, 10 + w},
            {18, 7 + w},
            {19, 15},
            {8, 10}},
           blue);
    h.poly({{2, -9},
            {10, -12},
            {21, -9 + w},
            {15, -7 + w},
            {24, 1 + w},
            {16, -1 + w},
            {22, 6 + w},
            {13, 2},
            {11, 6}},
           0xb68986);
    h.chain({{5, -11}, {11, -12}, {20, -9 + w}, {15, -9 + w}}, pearl);
    h.chain({{14, -6}, {18, -4 + w}, {22, 0 + w}}, silk);
    h.line(12, -3, 16, 3, metal);
    const auto f = s.shift(hip.x, hip.y);
    f.poly({{-8, -9}, {11, -20}, {20, -5}, {31, 11 + w}, {20, 7}, {24, 14}, {11, 9}, {-8, 12}}, red);
    f.poly({{11, -15}, {18, -2}, {28, 8 + w}, {21, 5}, {13, 2}}, blood);
    f.chain({{15, -7}, {22, 0}, {30, 10 + w}}, scarlet);
    boot(s, hip, {hip.x - 11 - k.spread, -11 + k.low / 2}, -16 - k.spread, -1, true);
    boot(s, hip, {hip.x + 10 + k.spread, -12 + k.low / 2}, 15 + k.spread, 1, true);
    fist(s, {head.x - 8, head.y + 10}, {head.x - 14, head.y + 18}, k.left);
    plate(h.shift(-11, 12), -1);
    // Overlapping cuirass scales and lacquered hip guards.
    s.poly({{head.x - 10, head.y + 8},
            {head.x + 12, head.y + 8},
            {hip.x + 9, hip.y + 5},
            {hip.x - 11, hip.y + 3}},
           edge);
    for (int i = 0; i < 4; ++i) {
        int x = hip.x + k.lean * i / 4, y = hip.y - 3 * i - 2;
        s.poly({{x - 10, y - 4}, {x + 8, y - 5}, {x + 7, y - 1}, {x - 4, y + 1}, {x - 10, y - 1}},
               i == 3 ? red : plum);
        s.chain({{x - 9, y - 3}, {x - 4, y - 1}, {x + 5, y - 3}}, i == 3 ? gold : metal);
        s.line(x - 4, y - 1, x - 1, y - 1, bronze);
    }
    for (int d : {-1, 1}) {
        const auto p = f.shift(d * 8, 3);
        for (int i = 2; i >= 0; --i) {
            const int x = d * i * 2, y = i * 3;
            p.poly({{x - 6, y}, {x + 5, y}, {x + 6, y + 3}, {x - 5, y + 4}}, deep);
            p.line(x - 5, y + 1, x + 5, y, clay);
            p.line(x - 5, y + 3, x + 5, y + 2, i == 2 ? bronze : red);
            p.dot(x - 3, y + 2, gold);
            p.dot(x + 3, y + 1, metal);
        }
    }
    f.box(-10, -2, 20, 5, edge);
    f.box(-10, -1, 20, 2, scarlet);
    f.oval(-3, 0, 4, 3, bronze);
    f.oval(-3, 0, 3, 2, gold);
    f.oval(-3, 0, 2, 1, red);
    f.line(-3, 2, -6, 8, blood);
    f.line(-2, 3, -3, 9, scarlet);
    fist(s, {head.x + 9, head.y + 9}, {head.x + 15, head.y + 18}, k.right);
    plate(h.shift(11, 12), 1);
    mask(h);
    outline(s);
}
inline void sentinels() {
    for (int i = 0; i < 9; ++i) {
        int x = i * 80;
        warden({x, 432, 80, 72, x + 40, 498}, responses[i]);
    }
}
} // namespace art
