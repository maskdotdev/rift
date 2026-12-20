#pragma once
// Private drawing vocabulary for <rift/fx/combat.hpp>.
#include <cstdlib>
#include <rift/fx/combat/types.hpp>
#include <rift/fx/motion.hpp>

namespace rift::fx::combat::detail {
using Ink = uint32_t;
constexpr float sat(float x) {
    return std::clamp(x, 0.f, 1.f);
}
constexpr float ease(float t) {
    return t * (2.f - t);
}
constexpr int px(float x) {
    return int(x + (x < 0 ? -.5f : .5f));
}
struct Point {
    int x, y;
};
struct Brush {
    std::span<Mark> dst;
    Palette p;
    bool small, mirror;
    Sample out{};
    size_t used = 0;
    bool failed = false;
    int opacity = 255;

    void mark(int x, int y, int w, int h, Ink ink, int alpha = 255, bool light = false) {
        alpha = (alpha * opacity + 127) / 255;
        if (alpha <= 0 || w <= 0 || h <= 0) {
            return;
        }
        if (used == dst.size()) [[unlikely]] {
            failed = true;
            return;
        }
        dst[used++] = {int16_t(mirror ? 1 - x - w : x),
                       int16_t(y),
                       uint8_t(w),
                       uint8_t(h),
                       uint8_t(alpha),
                       light,
                       ink};
    }
    void glow(int x, int y, int rx, int ry, Ink ink, int alpha) {
        mark(x - rx, y - ry, rx * 2 + 1, ry * 2 + 1, ink, alpha, true);
    }
    // Slice along the dominant axis. Adjacent intervals share their two end
    // heights, so a fast bend remains connected even at coarse resolution.
    void ribbon(Point a, Point z, int bend, int thickness, Ink rim, Ink face, int alpha, int steps,
                bool hot = false) {
        if (alpha <= 0 || thickness <= 0) {
            return;
        }
        const int dx = z.x - a.x, dy = z.y - a.y;
        const bool vertical = std::abs(dy) > std::abs(dx);
        const int u = vertical ? a.y : a.x, v = vertical ? a.x : a.y;
        const int du = vertical ? dy : dx, dv = vertical ? dx : dy;
        const int n = std::min(std::abs(du), steps);
        if (!n) {
            return;
        }
        const float inv = 1.f / float(n);
        int x = u, y = v;
        for (int i = 1; i <= n; ++i) {
            const float t = float(i) * inv, q = t - .5f * inv;
            const int nx = u + px(float(du) * t),
                      ny = v + px((float(dv) + 4.f * float(bend) * (1.f - t)) * t);
            const int d = std::abs(ny - y), w = std::abs(nx - x);
            const int h = std::max(1, px(float(thickness) * 4.f * q * (1.f - q)));
            const int l = std::min(x, nx) + (du < 0), top = std::min(y, ny) - h / 2;
            const auto strip = [&](int offset, int height, Ink color, int opacity8) {
                if (vertical) {
                    mark(top + offset, l, height, w, color, opacity8);
                } else {
                    mark(l, top + offset, w, height, color, opacity8);
                }
            };
            if (hot && !small) {
                strip(-2, d + h + 4, rim, alpha * 4 / 7);
                strip(0, d + h, face, alpha);
                strip(h / 3, d + std::max(1, h / 2), p.core, alpha);
            } else {
                strip(0, d + h, (q < .18f || q > .86f) ? rim : face, alpha);
            }
            x = nx;
            y = ny;
        }
    }
    void star(int x, int y, int r, Ink face, int alpha = 255) {
        if (r < 1) {
            return;
        }
        const int k = std::max(1, r * 2 / 3);
        mark(x - k, y - 1, 2 * k + 1, 3, face, alpha);
        mark(x - 1, y - r, 3, 2 * r + 1, face, alpha);
        if (!small) {
            mark(x - 2, y - 2, 5, 5, face, alpha);
        }
        mark(x - k, y, 2 * k + 1, 1, p.core, alpha);
        mark(x, y - r, 1, 2 * r + 1, p.core, alpha);
        if (!small) {
            mark(x - 1, y - 1, 3, 3, p.core, alpha);
        }
    }
    // The floor is very shallow. A few horizontal spans replace a perimeter
    // walk and keep a thin, unbroken leading edge as the wave expands.
    void wake(int x, int span, bool heal) {
        const int half = span / 2, h = heal ? 5 : 3;
        mark(x - half, h, 2 * half + 1, 1, p.bright, 168);
        mark(x - half, -h, 2 * half + 1, 1, p.pale, 132);
        if (small) {
            return;
        }
        const int round3[]{0, 61, 91, 100};
        const int round5[]{0, 39, 64, 84, 96, 100};
        const auto* arc = heal ? round5 : round3;
        for (int i = 0; i < h; ++i) {
            const int inner = arc[i] * (span - half) / 100;
            const int outer = arc[i + 1] * (span - half) / 100;
            const int y = h - i;
            const int len = outer - inner + 1;
            mark(x - half - outer, y - 1, len, 1, p.bright, 190);
            mark(x + half + inner, y - 1, len, 1, p.bright, 157);
            if (y > 1) {
                mark(x - half - outer, 1 - y, len, 1, p.pale, 135);
                mark(x + half + inner, 1 - y, len, 1, p.pale, 137);
            }
        }
    }
    void ring(int x, int y, int rx, int ry, int start, int sweep, int count, Ink color, int alpha) {
        if (alpha <= 0 || rx < 1 || ry < 1) {
            return;
        }
        int ax = x + px(float(rx) * cosine(start)), ay = y + px(float(ry) * wave(start));
        for (int i = 1; i <= count; ++i) {
            const int a = start + i * sweep / count;
            const int bx = x + px(float(rx) * cosine(a)), by = y + px(float(ry) * wave(a));
            mark(std::min(ax, bx), std::min(ay, by), std::abs(ax - bx) + 1, std::abs(ay - by) + 1,
                 color, alpha);
            ax = bx;
            ay = by;
        }
    }
};

inline void edge(Brush& b, int x, int y, int radius, int alpha) {
    const auto p = b.p;
    b.glow(x, y, radius + 5, radius + 5, p.bright, alpha / 2);
    b.star(x, y, radius, p.pale, alpha);
}

// Three offset cuts share one moving tip. The back edge thins before the leading edge fades.
inline void slash(Brush& b, float t) {
    const auto p = b.p;
    const float sweep = ease(sat(.66f + 2.4f * t));
    const int out = px(29 * ease(sat(t * 1.6f))), w = px(12 * sat(1.f - t * 1.68f));
    const int x = px(82 * sweep) - 48 + out / 3, y = -8 - px(33 * sweep) - out / 3;
    if (!b.small) {
        b.ribbon({-55 + out, -14}, {x - 5, y - 8}, -13, 4, p.rim, p.mid, 217, 24);
        b.ribbon({-50 + out, -2}, {x + 4, y + 4}, -7, 3, p.mid, p.pale, 172, 21);
        b.ribbon({-44 + out, -6}, {x - 5, y + 1}, -8, 10, p.shade, p.mid, 170, 24);
    }
    b.ribbon({-49 + out, -5}, {x, y}, -10, w, p.shade, b.small ? p.core : p.bright, 255,
             b.small ? 30 : 49, true);
    b.ribbon({-31 + out, -5}, {x - 8, y + 1}, -6, 2, p.mid, p.pale, 226, b.small ? 9 : 22);
    if (t < .38f) {
        edge(b, x - 9, y + 2, px(11 * (1 - t * 2.4f)), 238);
    }
}
inline void burst(Brush& b, float t, bool critical) {
    const auto p = b.p;
    const int spokes = critical ? (b.small ? 0 : 8) : 7;
    const float scale = (.66f + .36f * ease(sat(t * 6.f))) * sat(1.5f - 1.9f * t);
    const int gap = px(18 * ease(sat(t * 1.5f)));
    if (critical) {
        const int x = px(44 * scale), y = px(33 * scale);
        b.ribbon({-x, -22 + y}, {x, -22 - y}, -3, px(10 * scale), p.shade, b.small ? p.core : p.pale,
                 255, b.small ? 23 : 34, true);
        const float follow = ease(sat(t * 5.4f));
        const int reach = px(float(y) * (.64f + .36f * follow));
        b.ribbon({-x * 3 / 5, -22 - reach}, {x * 3 / 5, -22 + reach}, 1, px((4 + 5 * follow) * scale),
                 p.mid, b.small ? p.pale : p.bright, px(148 + 107 * follow), b.small ? 15 : 24, true);
    }
    for (int i = 0; i < spokes; ++i) {
        const int a = (critical ? 34 : 9) + 1024 * i / spokes + (i % 3) * 19;
        const int n = (critical ? 32 : 24) + ((i * 17) % 13);
        const float r = float(n) * scale;
        const auto at = [&](float d) { return Point{px(cosine(a) * d), -22 + px(wave(a) * d * .86f)}; };
        const auto tip = at(r + float(gap));
        b.ribbon(at(float(gap)), tip, 0, px((critical ? 5 : 7) * scale), p.mid,
                 i % 2 ? p.pale : p.bright, 236, b.small ? 5 + i % 2 : (critical ? 6 : 15),
                 !critical && i % 2 == 0);
    }
    if (t < .52f) {
        b.glow(0, -22, 28, 25, p.pale, px(142 * sat(1.f - 2 * t)));
        b.star(0, -22, px((critical ? 21 : 14) * sat(1 - 2 * t)), p.pale);
        if (!b.small) {
            b.star(-11, -32, px(7 * sat(1 - 3 * t)), p.pale);
        }
    }
}
inline void guard(Brush& b, float t) {
    const auto p = b.p;
    const int hw = px(18 * sat(1.4f - 1.5f * t)), x = -10 - px(6 * t), y = -24;
    if (hw <= 0) {
        return;
    }
    const int stride = b.small ? 4 : 1;
    for (int i = -hw; i <= hw; i += stride) {
        const int d = std::abs(i), top = y - hw + d / 3, base = y + hw + 4 - d * 2 / 3;
        const int wid = std::min(stride, hw - i + 1);
        b.mark(x + i, top, wid, base - top + 1, i < 0 ? p.mid : p.shade, i < 0 ? 150 : 126);
        b.mark(x + i, top, wid, 2, p.pale);
        b.mark(x + i, base - 1, wid, 2, p.bright);
        if (!b.small && d < hw - 3 && !(i % 3)) {
            b.mark(x + i - 1, top + 4, 3, 1, p.bright, 192);
            b.mark(x + i - 1, base - 4, 3, 1, p.pale, 202);
        }
    }
    for (int dir : {-1, 1}) {
        b.mark(x + dir * hw - 1, y - hw + hw / 3, 3, 2 * hw + 6 - hw * 2 / 3 - hw / 3, p.bright);
        b.mark(x + dir * hw, y - hw + hw / 3, 1, 2 * hw + 5 - hw * 2 / 3 - hw / 3, p.core);
    }
    b.mark(x, y - hw + 1, 1, 2 * hw + 2, p.pale, 159);
    if (!b.small) {
        b.ring(x, y, 8, 11, 0, 1024, 31, p.bright, 225);
        b.ribbon({x - hw + 1, y + 8}, {x + hw - 2, y - 13}, -1, 3, p.pale, p.core, 118, 20);
        b.ribbon({x - hw - 6, y - 21}, {x - hw - 6, y + 23}, -6, 2, p.mid, p.pale, 176, 29);
    }
    b.star(x, y, 8, p.pale);
    edge(b, x - hw, y + 1, px(14 * sat(1 - 2 * t)), 224);
}
inline void evade(Brush& b, float t, bool dodge) {
    const auto p = b.p;
    const int forward = px((dodge ? 36 : 56) * ease(t));
    const int x = forward - 6, y = -25 - px(6 * t);
    if (dodge) {
        for (int i = 0; i < (b.small ? 3 : 4); ++i) {
            const int reach = 54 - i * 7;
            const int rise = 18 - i * 10;
            const int edge_y = y - rise + (i * 2);
            b.ribbon({x, y + 6 + i * 3}, {x - reach, edge_y}, -10 + i, 8 - i, p.shade,
                     i % 2 ? p.bright : p.pale, 225 - i * 22, b.small ? 9 : 22, i == 0);
            if (!b.small) {
                b.ribbon({x - 4, y + 8 + i * 3}, {x - reach + 5, edge_y + 2}, -8 + i, 2, p.mid, p.core,
                         208, 15);
            }
        }
        b.ribbon({x - 18, y + 17}, {x + 9, y - 20}, 6, 4, p.mid, p.core, 245, b.small ? 11 : 27);
        edge(b, x + 6, y - 15, 7, 217);
    } else {
        // Empty centre. Thin broken airflow shoots past without a hit flash.
        for (int i = 0; i < 3; ++i) {
            const int h = i * 6, tail = i * 9;
            b.ribbon({x - 49 + tail, y + h - 1}, {x + 17 - i * 4, y + h - 11}, 3 + i, 3 - i / 2, p.mid,
                     p.pale, 219 - i * 38, b.small ? 13 : 38);
        }
        b.ring(x + 14, y - 9, 8, 6, -298, 665, b.small ? 9 : 21, p.bright, 204);
    }
}
inline void mend(Brush& b, float t) {
    const auto p = b.p;
    const int y = -19 - px(23 * ease(t));
    const int a = px(t * 1050);
    for (int side : {-1, 1}) {
        for (int i = 0; i < 2; ++i) {
            const int x = side * (14 + i * 7), dy = 11 - i * 9;
            b.ribbon({0, y + 14}, {x, y - dy}, -side * (4 + i * 2), 5 - i, p.shade,
                     i ? p.bright : p.pale, 215, b.small ? 5 : 16, !i);
        }
        if (!b.small) {
            b.ribbon({side * 9, y + 20}, {side * 24, y - 1}, side * 5, 2, p.mid, p.pale, 218, 14);
            b.ribbon({side * 9, y + 9}, {side * 17, y - 17}, side * 4, 3, p.mid, p.pale, 166, 14);
        }
    }
    b.ring(0, y, 15, 15, a, 396, b.small ? 8 : 24, p.bright, 192);
    b.ring(0, y, 15, 15, a + 512, 396, b.small ? 8 : 24, p.pale, 178);
    b.glow(0, y, 19, 23, p.bright, 185);
    b.mark(-3, y - 9, 7, 19, p.mid);
    b.mark(-9, y - 3, 19, 7, p.mid);
    b.mark(-2, y - 8, 5, 17, p.pale);
    b.mark(-8, y - 2, 17, 5, p.pale);
    b.mark(-1, y - 7, 3, 15, p.core);
    b.mark(-7, y - 1, 15, 3, p.core);
}
// Anticipation belongs to the local animation. A confirmed contact bypasses it.
inline void windup(Brush& b, Kind kind, float progress) {
    const auto p = b.p;
    const int gather = px(26 * (1 - progress)) + 5;
    const int steps = b.small ? 8 : 22;
    switch (kind) {
    case Kind::slash:
    case Kind::miss: {
        const bool hit = kind == Kind::slash;
        const int x = -gather - 8, y = hit ? -11 - px(10 * progress) : -28;
        b.ribbon({x - 33, y + (hit ? 7 : 3)}, {x, y}, hit ? 5 : -2, hit ? 5 : 2, p.mid, p.pale,
                 hit ? 231 : 140, b.small ? 18 : 32, hit);
        if (hit) {
            edge(b, x, y, px(2 + 5 * progress), 234);
        }
        break;
    }
    case Kind::critical: {
        // Four points close down to the two crossing cuts.
        for (int x : {-1, 1}) {
            for (int y : {-1, 1}) {
                const int u = x * gather, v = y * (gather * 3 / 4);
                b.ribbon({u + 14 * x, -22 + v + 10 * y}, {u, -22 + v}, -x * y, 3, p.mid, p.bright, 221,
                         steps);
                b.mark(u - 1, -23 + v, 3, 2, p.core);
            }
        }
        b.glow(0, -22, 34, 6, p.bright, 180);
        break;
    }
    case Kind::impact: {
        for (int i = 0; i < 4; ++i) {
            const int a = i * 256 + 78;
            const auto pt = [&](int r) {
                return Point{px(float(r) * cosine(a)), -22 + px(float(r) * wave(a))};
            };
            b.ribbon(pt(gather + 13), pt(gather), 0, 4, p.mid, p.pale, 225, steps);
        }
        b.star(0, -22, px(6 * progress), p.pale);
        break;
    }
    case Kind::block: {
        const int y = -6 - px(36 * progress);
        b.ribbon({-17, -3}, {-21, y}, -4, 5, p.mid, p.bright, 220, steps, true);
        b.ribbon({-17, -3}, {-9, y - 3}, -2, 2, p.bright, p.pale, 197, steps);
        edge(b, -21, y, 6, 231);
        break;
    }
    case Kind::dodge:
        for (int i = 0; i < 3; ++i) {
            const int x = 12 - gather + i * 3;
            b.ribbon({x - 19, -36 + i * 7}, {x + 9, -30 + i * 6}, -4 + i, 3, p.mid, p.pale, 205, steps);
        }
        break;
    case Kind::heal:
        b.ring(0, 0, gather, 6, px(progress * 1024), 884, b.small ? 17 : 53, p.pale, 186);
        for (int i = -2; i <= 2; ++i) {
            const int y = -px(progress * float(10 + std::abs(i) * 5));
            b.mark(i * 7, y, 1, 5, p.pale);
            b.mark(i * 7 - 1, y + 1, 3, 1, p.core);
        }
        break;
    }
}
inline void paint(Brush& b, Kind kind, int ms, float t, float pre) {
    const auto p = b.p;
    const bool heal = kind == Kind::heal, quiet = kind == Kind::miss;
    const float tail = sat((1.f - t) * (heal ? 1.35f : 1.08f));
    b.opacity = px(255 * tail * (ms < 0 ? pre : .99f));
    if (!b.opacity) {
        return;
    }
    const int x = kind == Kind::block ? -20 : kind == Kind::dodge ? 6 : 0;
    const int y = heal ? -18 - px(26 * ease(t)) : -22;
    const int r = px((kind == Kind::critical ? 49 : 38) * (ms < 0 ? .4f + .5f * pre : 1.f - .55f * t));
    if (!quiet) {
        b.glow(x, y, r + 12, r, p.mid, 181);
        b.glow(x, 0, r + 6, 9, p.bright, 124);
        if (ms >= 0) {
            const int span = px((heal ? 16 : 10) + (heal ? 10 : 29) * ease(t));
            b.wake(x, span, heal);
        }
    }
    b.out.ground_end = b.used;
    if (ms < 0) {
        windup(b, kind, pre);
        return;
    }
    b.opacity = px(255 * sat((heal ? 1.f : .88f) - t) * (heal ? 1.f : 1.12f));
    if (b.opacity) {
        switch (kind) {
        case Kind::slash:
            slash(b, t);
            break;
        case Kind::impact:
            burst(b, t, false);
            break;
        case Kind::critical:
            burst(b, t, true);
            break;
        case Kind::block:
            guard(b, t);
            break;
        case Kind::dodge:
            evade(b, t, true);
            break;
        case Kind::heal:
            mend(b, t);
            break;
        case Kind::miss:
            evade(b, t, false);
            break;
        }
    }
    b.opacity = px(255 * tail);
}

// Decoration is a prefix of independent trajectories. A crowded hit loses
// complete particles only. Gravity and launch velocities use normalized age.
inline void sparks(Brush& b, Kind k, uint32_t seed, float t, uint32_t limit) {
    const bool heal = k == Kind::heal, shield = k == Kind::block, miss = k == Kind::miss;
    const auto p = b.p;
    const uint32_t count = miss ? 10u : k == Kind::critical ? 28u : 22u;
    const uint32_t take = std::min({count, limit, b.small ? 8u : count});
    const float travel = ease(t);
    b.out.dropped = count - take;
    const int x0 = shield ? -25 : 0;
    for (uint32_t i = 0; i < take; ++i) {
        const auto n = noise(seed, i);
        const int a = shield ? 320 + int(n % 385) : int((n & 1023));
        const int reach = int((n >> 10) % 31) + 22;
        float dx = cosine(a) * float(reach), dy = wave(a) * float(reach) * .78f;
        if (k == Kind::slash) {
            dx += 15;
            dy -= 11;
        }
        if (k == Kind::impact) {
            dx *= .78f;
            dy *= .78f;
        }
        if (k == Kind::critical) {
            dx *= 1.23f;
            dy *= 1.21f;
        }
        if (k == Kind::dodge || miss) {
            dx = float(reach) * (miss ? 1.f : -1.f);
            dy *= .46f;
        }
        int x = x0 + px(dx * (.24f + travel)), y = -22 + px(dy * (.25f + travel) + t * t * 23);
        if (heal) {
            x = int(n % 45) - 22 + px(5 * wave(int(i) * 136 + px(1024 * t)));
            y = -int(n >> 23) % 19 - px(float(reach) * travel);
        }
        const int alpha = 255 - int(n >> 25) / 2;
        const Ink hue = i % 3 ? p.bright : p.pale;
        const auto checkpoint = b.used;
        if (b.small || miss) {
            b.mark(x, y, miss ? 4 : 2, 1, hue, alpha);
        } else if (i % 5 == 0) {
            b.mark(x - 2, y, 5, 1, hue, alpha);
            b.mark(x, y - 3, 1, 7, p.pale, alpha);
            b.mark(x, y, 1, 1, p.core, alpha);
        } else {
            const int sx = heal ? 0 : px(dx * .105f * (1.f - t)),
                      sy = heal ? -3 : px(dy * .105f * (1.f - t));
            if (i % 8 == 1) {
                b.mark(x - sx, y - sy, 2, 2, p.mid, alpha * 3 / 5);
            }
            b.mark(x - sx / 2, y - sy / 2, 2, 2, hue, alpha);
            b.mark(x, y, 1 + int(i % 4 == 0), 1, p.core, alpha);
        }
        if (b.failed) {
            b.used = checkpoint;
            b.out.dropped += take - i;
            break;
        }
        ++b.out.particles;
    }
}
} // namespace rift::fx::combat::detail
