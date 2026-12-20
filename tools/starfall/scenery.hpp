#pragma once
// The observatory and islands are generated offline. No scenery or art
// dependencies are pulled into a game which includes the effect packs.
#include "../combat-fx/art.hpp"
namespace art::starfall {
constexpr Ink midnight = 0x0b0f24, plum = 0x17152e, deep = 0x101936, rim = 0x365177, sea = 0x237f96,
              fin = 0x66e7cf, pearl = 0xfffbea, gild = 0xffce87;
inline void star(Pad s, int x, int y, int r, Ink color) {
    s.line(x - r, y, x + r, y, color);
    s.line(x, y - r - 1, x, y + r + 1, color);
    if (r > 3) {
        s.box(x - 1, y - 1, 3, 3, color);
    }
}
inline void orbit(Pad s, int x, int y, int a, int b, double angle, Ink ink, double strength = 1.) {
    for (int i = 0; i < 500; ++i) {
        const double t = i * .01256637;
        const int u = rnd(std::cos(t) * a);
        s.over(x + u, y + rnd(std::sin(t) * b + angle * u), ink, strength);
    }
}
inline void dusk(Pad s) {
    // Gradually shift the sky from deep indigo to mauve and apricot.
    for (int y = -180; y < 108; ++y) {
        const double t = double(y + 141) / 98;
        Ink ink = t < .48   ? mix(0x090d26, 0x2c3572, t / .48)
                  : t < .82 ? mix(0x2c3572, 0x915899, (t - .48) / .34)
                            : mix(0x915899, 0xffa17e, (t - .82) / .22);
        s.box(-288, y, 576, 1, ink);
    }
    s.halo(-51, -63, 123, 66, 0x70c7de, .38);
    s.halo(74, -35, 109, 47, 0xff8878, .68);
    // Wind-swept bands of star dust.
    for (int i = 0; i < 1800; ++i) {
        const int x = pick(576) - 288;
        const int y = -57 - pick(122);
        if (i < 430) {
            const int a = x / 4 - 117 + pick(32) - 16;
            s.over(x, a, i % 2 ? 0xceb8f1 : 0x88baff, (.05 + .28 * pick(12) / 11.));
        }
        if (y < -84 && pick(5) == 0) {
            s.box(x, y, 2, 1, mix(s.get(x, y), 0x715bb0, .3));
        } else {
            s.over(x, y, i % 3 ? 0xabcafd : 0xffdaaa, .1 + .6 * pick(6) / 5.);
        }
    }
    for (int i = 0; i < 59; ++i) {
        const int x = pick(496) - 248, y = -66 - pick(100);
        s.halo(x, y, 5, 5, 0x779bff, .35);
        star(s, x, y, 1 + int(i % 7 == 1), i % 3 ? 0xb9e4f9 : 0xffc99a);
    }
    // A crescent with an inclined equatorial ring.
    constexpr int moon_x = -65, moon_y = -78;
    const auto m = s.shift(moon_x, moon_y);
    m.halo(0, 0, 65, 65, 0x69cbff, .51);
    m.halo(0, 0, 34, 34, 0xabfeff, .69);
    orbit(m, 0, 0, 29, 29, 0, 0xc2fffd, .29);
    for (int y = -22; y <= 22; ++y) {
        for (int x = -22; x <= 22; ++x) {
            if (x * x + y * y > 21 * 21) {
                continue;
            }
            int k = (x - 7) * (x - 7) + (y + 6) * (y + 6);
            if (k < 19 * 19) {
                m.over(x, y, 0x384784, .85);
            } else {
                m.dot(x, y, mix(0xe9ffff, 0x8afff1, .5 + double(y) / 43));
                if (k < 414 || x * x + y * y > 390) {
                    m.dot(x, y, 0xf5ffeb);
                }
            }
        }
    }
    for (int i = 0; i < 367; ++i) {
        const double k = .0062831853 * i;
        const int x = rnd(std::cos(k) * 37), y = rnd(std::sin(k) * 5 - .39 * x);
        if (k < .22 || k > 2.96) {
            continue;
        }
        m.dot(x, y, 0xb8eff8);
    }
    m.halo(8, -7, 13, 13, 0x78e8ff, .7);
    star(m, 8, -7, 4, 0xfffee6);
    star(m, 16, 0, 1, 0x90faff);
    m.oval(30, -15, 2, 2, 0xfbecb0);
    // Clouds use long flat bases and clumped upper edges.
    for (int i = 0; i < 65; ++i) {
        const int x = pick(555) - 278, y = -38 - pick(48);
        if (y < -52 && x < -36 && x + 54 > -93) {
            continue;
        }
        const auto shade = mix(s.get(x, y), 0x312a6b, .46);
        const auto line = mix(s.get(x, y), 0xffaaa3, .38);
        int u = x;
        for (int j = 0; j < 11; ++j) {
            s.oval(u, y, 6 + pick(13), 1 + pick(1 + j / 3), shade);
            u += 2 + pick(3);
        }
        s.box(x - 11, y + 1, 60, 4, shade);
        s.box(x + 6, y + 5, 29, 1, line);
        s.box(x - 15, y + 5, 14, 1, shade);
        s.box(x + 26, y - 3, 29, 1, line);
    }
}
inline void spire(Pad s, int x, int y, int w, int h, Ink body, Ink side, Ink light) {
    auto p = s.shift(x, y);
    p.box(-w, -h, w * 2 + 1, h, body);
    p.box(-w, -h, 2, h, side);
    p.box(w - 1, -h, 2, h, mix(body, midnight, .29));
    const int r = 2 * w + 7;
    p.poly({{-w - 2, -h}, {-w + 2, -h - 5}, {0, -h - r}, {w - 2, -h - 5}, {w + 2, -h}}, body);
    p.line(-w - 1, -h, -1, -h - r, side);
    p.box(-w - 2, -h, w * 2 + 5, 1, side);
    p.box(0, -h - r - 4, 1, 8, body);
    p.dot(0, -h - r - 4, light);
    for (int v = -h + 3; v < -2; v += 8) {
        for (int u = -w + 2; u < w; u += 3) {
            if (pick(4) != 0) {
                p.box(u, v, 1, 3, pick(3) ? light : side);
            }
        }
    }
}
inline void towers(Pad s) {
    for (int plane = 0; plane < 2; ++plane) {
        const Ink base = plane == 0 ? 0x63508c : 0x443d79;
        for (int i = 0; i < 41; ++i) {
            const int x = pick(650) - 325;
            const int y = -23 - pick(plane ? 19 : 32);
            const int span = 20 + pick(61);
            const int k = x + pick(13) - 6;
            s.poly({{x - span, -18},
                    {x - 12, y + 7},
                    {x - 7, y + 6},
                    {k, y - 8},
                    {x + 9, y + 2},
                    {x + 14, y + 3},
                    {x + span, -18}},
                   base);
            s.line(k, y - 8, x + 8, y + 3, mix(base, 0xf6a0ac, .29));
        }
    }
    for (int x = -260; x < 250; x += 38) {
        s.box(x, -39, 38, 4, 0x2b3766);
        s.box(x, -35, 5, 17, 0x2b3766);
        s.poly({{x, -36}, {x + 15, -36}, {x + 10, -34}, {x + 6, -29}, {x + 4, -21}}, 0x2b3766);
        s.poly({{x + 38, -36}, {x + 26, -36}, {x + 32, -32}, {x + 38, -19}}, 0x2b3766);
        s.box(x, -41, 5, 3, 0x27315f);
        s.box(x, -42, 5, 1, 0xfaab90);
        s.box(x, -40, 38, 1, 0x915e89);
        s.box(x + 2, -45, 1, 3, 0x302e61);
    }
    for (int x : {-198, -119, 76, 198}) {
        auto city = s.shift(x, -22);
        city.halo(0, -28, 49, 27, 0xd084ca, .21);
        for (int i = 0; i < 18; ++i) {
            int u = pick(59) - 29;
            spire(city, u, 0, 2 + pick(4), 10 + pick(22) - std::abs(u) / 3, 0x3a3667, 0x875389,
                  0xffb389);
        }
        spire(city, -7, 0, 8, 41, 0x272858, 0x745689, 0xffb986);
        spire(city, 9, 0, 5, 36, 0x282955, 0x70528c, 0xfaa586);
        spire(city, -2, 0, 5, 52, 0x26264d, 0x694b7c, 0xffc397);
        spire(city, -14, 0, 3, 29, 0x272858, 0x735381, 0xe18ca4);
        for (int i = 0; i < 13; ++i) {
            int u = pick(51) - 24;
            spire(city, u, 0, 3 + pick(4), 5 + pick(13), 0x1d2851, 0x3d457c, 0xff977a);
        }
        city.halo(-3, -75, 10, 10, 0xffbba0, .55);
        star(city, -3, -75, 2, pearl);
        city.box(-30, -4, 61, 5, 0x1d2650);
    }
    s.halo(30, -32, 124, 22, 0xf38fbd, .28);
}
inline void pine(Pad s, int x, int y, int h, Ink c) {
    s.line(x, y - h, x, y, c);
    for (int i = 3; i < h; ++i) {
        const int w = (i + 2) / 5;
        const int len = std::max(1, w - (i % 5) / 2 - pick(w / 2 + 1));
        int k = y - h + i;
        s.line(x, k, x - len, k + len / 2, c);
        s.line(x, k, x + len, k + len / 2, c);
    }
}
inline void water(Pad s) {
    for (int x = -284; x < 290; x += 3) {
        const int h = 4 + pick(11) + std::max(0, (std::abs(x) - 75) / 8);
        pine(s, x, -21, h, 0x17274e);
    }
    for (int y = -22; y <= 107; ++y) {
        for (int x = -288; x < 288; ++x) {
            const int offset = pick(8) - 4;
            const auto above = s.get(std::clamp(x + offset, -288, 287), -24 - (y + 21) * 3 / 4);
            Ink lake = mix(above, 0x155773, .51);
            lake = mix(lake, midnight, (y + 19) * .014);
            s.dot(x, y, lake);
        }
    }
    for (int j = 0; j < 2100; ++j) {
        const int x = pick(576) - 288, y = pick(65) - 22;
        const auto ink = mix(s.get(x, y), j % 3 ? 0x5db4b7 : 0x080e28, .06 + pick(26) / 100.);
        s.box(x, y, 2 + pick(16), 1, ink);
    }
    for (int source : {-199, -119, -65, 76, 198}) {
        for (int i = 0; i < 64; ++i) {
            const int y = pick(44) - 22;
            const int x = source + pick(19) - 10;
            s.box(x, y, 2 + pick(10), 1,
                  mix(s.get(x, y), source == -65 ? 0xc5fff4 : 0xffa68b, .15 + .38 * pick(11) / 10));
        }
    }
}
inline void leaves(Pad s, int x, int y, int r, int n, Ink dark, Ink mid, Ink bright) {
    s.oval(x, y, r, r * 2 / 3, dark);
    for (int i = 0; i < n; ++i) {
        const int u = x + pick(2 * r) - r;
        const int v = y + pick(r) - r / 2;
        const int w = 2 + pick(7);
        s.oval(u, v, w, 2 + pick(4), i % 4 ? mid : dark);
        s.line(u - w, v - 1, u + w, v - 2, mid);
        if (i % 2) {
            s.box(u - 2, v - 2, 3, 1, bright);
            s.box(u - 3, v - 1, 2, 1, bright);
        }
        if (i % 3 == 2) {
            s.line(u, v + 1, u - 2, v + 4, mid);
        }
    }
}
inline void lantern(Pad s) {
    const Ink metal = 0x815873;
    s.halo(0, 0, 22, 23, 0xf86651, .47);
    s.halo(0, 0, 12, 14, 0xff9754, .88);
    s.box(-5, -6, 11, 13, plum);
    s.box(-4, -5, 9, 11, 0xed6237);
    s.box(-3, -4, 7, 9, 0xffb841);
    s.box(-1, -4, 3, 8, 0xfff29b);
    for (int i : {-1, 1}) {
        s.line(0, i * 11, i * 6, i * 6, metal);
        s.line(0, i * 11, -i * 6, i * 6, metal);
        s.box(-6, i * 6, 13, 1, gild);
        s.line(-4, i * 3, 4, i * 3, 0xffd06e);
    }
    s.box(-1, 11, 3, 2, gild);
    s.box(0, 13, 1, 4, 0xd75a50);
}
inline void columns(Pad s) {
    for (int side : {-1, 1}) {
        const int base = side * 152;
        for (int i = 0; i < 22; ++i) {
            int x = side * (132 + pick(145));
            pine(s, x, -7, 25 + pick(70), 0x111e3b);
        }
        // Broken arcades recede toward the lake.
        for (int j = 0; j < 3; ++j) {
            const int x = base + side * j * 50;
            const int w = 9 + j * 2;
            const int top = -82 - j * 23 - (side == 1 ? 12 : 0);
            s.box(x - w, top, 2 * w + 1, 10 - top, 0x151a37);
            s.box(x - w + 3, top, 5, 4 - top, 0x2e3158);
            s.box(x + w - 4, top + 1, 2, -top, 0x23284e);
            s.box(x - w, top, 1, -top, 0x684f6f);
            s.box(x + w, top, 1, -top, 0x3f416e);
            for (int y = top + 3; y < 0; y += 14) {
                s.box(x - w, y, w * 2 + 1, 1, 0x0f152c);
                s.box(x - w, y + 1, 5, 1, 0x404470);
            }
            for (int k : {top, -21}) {
                s.box(x - w - 3, k, 2 * w + 7, 5, 0x26284d);
                s.box(x - w - 4, k - 3, 2 * w + 9, 3, 0x0e132d);
                s.box(x - w - 4, k - 3, 2 * w + 9, 1, 0x434573);
                s.box(x - w - 2, k + 5, 2 * w + 5, 2, 0x171629);
                s.box(x - w - 2, k + 4, 2 * w + 5, 1, 0x694668);
            }
            if (j < 2) {
                for (int dx = 0; dx <= 50; ++dx) {
                    const int t = dx - 25;
                    const int rim_y = top - rnd(std::sqrt(double(625 - t * t)) * 1.6);
                    s.box(x + side * dx, rim_y - 9, 1, 10, 0x131731);
                    s.dot(x + side * dx, rim_y, 0x85537b);
                    s.dot(x + side * dx, rim_y - 8, 0x313253);
                }
            }
            if (j == 0) {
                s.box(x - 6, -63, 12, 21, 0x111a35);
                s.poly({{x - 5, -69}, {x + 5, -69}, {x + 5, -36}, {x, -30}, {x - 5, -36}}, 0x823b61);
                s.box(x - 3, -68, 6, 26, 0x551f4f);
                s.chain({{x, -58}, {x + 3, -51}, {x, -43}, {x - 3, -51}, {x, -58}}, 0xdf905a);
                s.dot(x, -51, gild);
            }
        }
        const int lamp = side * 119;
        for (int i = 0; i <= 88; ++i) {
            const int x = 119 + i;
            const int y = -87 + ((i * 3) / 7) - (i * i / 170);
            s.dot(side * x, y, 0x16152c);
            if (i % 12 == 1) {
                s.dot(side * x, y + 1, 0x986d6c);
            }
        }
        s.line(lamp, -86, lamp, -50, 0x231835);
        for (int i = 0; i < 3; ++i) {
            s.box(lamp - 1, -81 + i * 8, 3, 2, 0x8e696b);
        }
        lantern(s.shift(lamp, -40));
        s.line(side * 170, 1, side * 191, -145, midnight);
        for (int i = 0; i < 15; ++i) {
            int x = side * (139 + pick(112));
            leaves(s, x, -103 - pick(44), 11 + pick(23), 13, 0x0b142c, 0x13294a, 0x245372);
        }
        for (int i = 0; i < 12; ++i) {
            const int x = side * (128 + pick(97));
            leaves(s, x, -13 - pick(9), 9 + pick(15), 15, 0x0c1429, 0x132b49, 0x215367);
        }
        for (int j = 0; j < 21; ++j) {
            int x = (99 + pick(74)) * side;
            int h = 8 + pick(36);
            for (int i = 0; i < h; ++i) {
                int y = -113 + i;
                s.dot(x, y, 0x0f2342);
                if (i % 5 == 3) {
                    int dir = pick(2) ? -1 : 1;
                    s.line(x, y, x + dir * 2, y - 2, 0x26707c);
                    s.dot(x + dir * 2, y - 1, 0x1c495b);
                }
            }
        }
    }
}
inline void flower(Pad s, int x, int y, int h, int style) {
    const Ink tip = style == 0 ? 0x55e4ca : style == 1 ? 0xf399bf : 0xffd685;
    s.line(x, y, x - 1, y - h, 0x247b80);
    s.line(x, y - 1, x + 3, y - 4, 0x389995);
    s.box(x - 2, y - h, 3, 1, tip);
    s.dot(x - 1, y - h - 1, 0xffedcf);
}
inline void ground(Pad p, int surface) {
    // All layers share the same footprint, so materials can be compared
    // at a frozen instant without moving the camera or the subjects.
    const bool pond = surface == 0, meadow = surface == 2, snow = surface == 3;
    const Ink dark = snow ? 0x344f79 : meadow ? 0x143948 : pond ? 0x112449 : 0x282442;
    const Ink top = snow ? 0xb8deee : meadow ? 0x3a8671 : pond ? 0x306081 : 0x655574;
    const Ink edge = snow ? 0xf2fcf9 : meadow ? 0x75c689 : pond ? 0x65b3bd : 0xbb8b88;
    const int radius = 166;
    for (int y = -13; y < 26; ++y) {
        const int u = std::abs(y);
        const int width = radius - (u * u) / 6;
        const Ink ink = mix(top, dark, .27 + double(y + 13) / 43.);
        p.box(-width, y, width * 2, 1, ink);
        if (y > 13) {
            p.box(-width, y, width * 2, 1,
                  y == 14   ? edge
                  : y == 16 ? 0x49335a
                  : y == 20 ? 0x2d2743
                            : 0x12152c);
            if (y >= 17 && y <= 20) {
                for (int x = -110; x < 113; x += 12) {
                    p.box(x, y, 2, 1, y == 17 ? 0xf3bd77 : 0x9c6665);
                }
            }
        }
    }
    p.box(-135, -13, 270, 1, edge);
    for (int i = 0; i < 1170; ++i) {
        int x = pick(300) - 150, y = pick(25) - 12;
        const double contrast = snow ? .25 : .43;
        Ink ink = mix(p.get(x, y), pick(3) ? dark : edge, contrast);
        p.box(x, y, 1 + pick(pond ? 12 : 6), 1, ink);
    }
    if (pond) {
        for (int source : {-119, -65, 74, 119}) {
            for (int j = 0; j < 30; ++j) {
                int x = source + pick(17) - 9, y = pick(26) - 12;
                p.box(x, y, 2 + pick(10), 1,
                      mix(p.get(x, y), source == -65 ? 0x91fff2 : 0xffb979, .29));
            }
        }
    } else if (!meadow && !snow) {
        for (int y : {-9, -4, 4, 12}) {
            p.line(-133, y, 133, y, dark);
            p.line(-129, y + 1, 129, y + 1, 0x675374);
            for (int x = -124; x < 130; x += 25) {
                int offset = pick(12);
                p.line(x + offset, y, x + offset + x / 17, y - 5, dark);
            }
        }
    }
    // Inlaid brass observatory ring, worn where the waters cover it.
    auto ring = [&](int a, int h, Ink ink) {
        for (int i = 0; i < 600; ++i) {
            const double k = i * .01047198;
            int x = rnd(a * std::cos(k)), y = rnd(h * std::sin(k));
            Ink base = p.get(x, y);
            p.dot(x, y, mix(base, ink, pond ? .27 : snow ? .28 : .53));
        }
    };
    ring(87, 11, 0xc58369);
    ring(82, 10, 0xf9ce87);
    ring(49, 6, 0xb27674);
    for (int side : {-1, 1}) {
        for (int i = 0; i < 9; ++i) {
            int x = side * (89 + pick(81));
            int y = -9 + pick(10);
            const int h = 8 + pick(8);
            for (int j = 0; j < 7; ++j) {
                int k = x + pick(10) - 5;
                p.line(k, y, k + pick(7) - 3, y - pick(h), j % 2 ? 0x20485b : 0x143046);
                if (j % 3 == 1) {
                    flower(p, k, y, 4 + pick(10), pick(3));
                }
            }
        }
        if (meadow) {
            for (int i = 0; i < 95; ++i) {
                const int x = side * pick(139), y = pick(24) - 12;
                p.line(x, y, x + pick(5) - 2, y - 2 - pick(4), i % 3 ? 0x43996a : 0x82c873);
                if (i % 5 == 2) {
                    flower(p, x, y, 3 + pick(6), pick(3));
                }
            }
        }
        if (snow) {
            for (int i = 0; i < 30; ++i) {
                int x = side * (63 + pick(63));
                int y = pick(2) ? -11 : 11;
                p.oval(x, y, 5 + pick(9), 1 + pick(4), i % 3 ? 0xdaf6ff : 0x99c5df);
            }
        }
    }
}
inline void backdrop() {
    dusk(field);
    towers(field);
    water(field);
    columns(field);
    for (int i = 0; i < 4; ++i) {
        ground({0, 288 + i * 46, 352, 46, 176, 308 + i * 46}, i);
    }
}
} // namespace art::starfall
