#pragma once
#include <rift/fx/library/surface.hpp>
namespace rift::fx::library::detail {
// Light falls behind the solid pixels. Every motif has an opaque silhouette
// even for renderers which skip all radial marks.
inline void glint(Brush& b, int x, int y, int size, const Palette& p, int a = 255) {
    b.glow(x, y, 5 * size, 5 * size, p.bright, a * 2 / 3);
    b.star(x, y, size, p.core, a);
}
inline void gem(Brush& b, int x, int y, int w, int h, const Palette& p, int a = 255) {
    b.taper(x, y - h, x, y, 0, w, p.bright, a);
    b.taper(x, y + 1, x, y + h, w, 0, p.shade, a);
    if (!b.small) {
        b.taper(x - w / 3, y - h / 2, x - w / 2, y, 0, w / 2, p.pale, a);
        b.line(x - w, y, x, y + h, 1, p.mid, a);
        b.line(x, y - h, x + w, y, 1, p.core, a);
    }
}
// A faceted spear of ice, stone or light with an off-centre ridge.
inline void spire(Brush& b, int x, int y, int u, int v, int r, const Palette& p, int alpha = 255) {
    const int h = std::max(1, y - v);
    const int step = b.small ? 1 + h / 9 : 2;
    for (int i = 0; i < h; i += step) {
        const int depth = h - i;
        const int w = std::min(1 + r * i * 4 / h, 1 + r * (h + depth) / 2 / h);
        const int mid = u + (x - u) * i / h;
        const int left = mid - w, edge = mid + w / 3;
        const int count = std::min(step, depth);
        if (b.small) {
            b.rect(left, v + i, w * 2, count, i * 2 < h ? p.bright : p.mid, alpha);
            b.rect(mid, v + i, w, count, i * 3 < h ? p.pale : p.shade, alpha);
        } else {
            b.rect(left, v + i, edge - left, count,
                   i * 4 < h       ? p.pale
                   : i * 3 < 2 * h ? p.bright
                                   : p.mid,
                   alpha);
            b.rect(edge, v + i, w + mid - edge, count, i * 2 < h ? p.mid : p.shade, alpha);
            b.rect(left, v + i, 1, count, i * 2 < h ? p.core : p.bright, alpha);
            if (i < h * 3 / 5) {
                b.rect(edge - 1, v + i, 1, count, p.core, alpha);
            }
        }
    }
}
inline void flame(Brush& b, int x, int y, int h, int r, int bend, int tick, const Palette& p,
                  int alpha = 255) {
    if (h < 2) {
        return;
    }
    const int stride = b.small ? 1 + h / 8 : (h > 22 ? 2 : 1);
    for (int j = 0; j < h; j += stride) {
        const float t = float(j) / float(h);
        const int edge = y - h + j;
        const int w = 1 + scale(r, sat(1.55f * t + (wave(j * 27 - tick) * .09f)) *
                                       (1.f - .35f * smooth((t - .65f) * 3.f)));
        const int mid =
            x + scale(bend, (1.f - t) * (1.f - t)) + scale(r, wave(tick + j * 14) * (1.f - t) * .55f);
        const int n = std::min(stride, h - j);
        b.rect(mid - w, edge, w * 2 + 1, n, t < .28f ? p.mid : p.bright, alpha);
        if (t > .31f) {
            const int inner = std::max(1, scale(w, t * .78f));
            b.rect(mid - inner, edge, inner * 2, n, t > .75f ? p.core : p.pale, alpha);
        }
        if (!b.small && t > .15f && h > 14) {
            b.rect(mid - w - 1, edge, 1, n, p.mid, alpha);
            if (t < .57f) {
                b.rect(mid + w, edge, 2, n, p.shade, alpha * 2 / 3);
            }
        }
    }
}
// One ordered bolt, indexed bends keep it stable between flicker beats.
inline void bolt(Brush& b, int x, int y, int u, int v, int width, int bends, int jitter, uint32_t seed,
                 const Palette& p, int a) {
    const bool vertical = std::abs(v - y) > std::abs(u - x);
    const int pieces = b.small ? std::min(5, bends) : bends;
    int prevx = x, prevy = y;
    for (int i = 1; i <= pieces; ++i) {
        const int offset = i == pieces ? 0 : pick(noise(seed, uint32_t(i)), 2 * jitter + 1) - jitter;
        const int nx = x + (u - x) * i / pieces + (vertical ? offset : 0);
        const int ny = y + (v - y) * i / pieces + (vertical ? 0 : offset);
        if (!b.small) {
            b.line(prevx, prevy, nx, ny, width + 5, p.mid, a / 2, 2);
        }
        b.line(prevx, prevy, nx, ny, width + 2, p.bright, a, b.n(1, 6));
        b.line(prevx, prevy, nx, ny, width, p.core, a, b.n(1, 6));
        if (!b.small) {
            b.glow(nx, ny, 32, 32, p.bright, a / 2);
        }
        prevx = nx;
        prevy = ny;
    }
}
inline void scatter(Brush& b, const Frame& f, int x, int y, int full, int compact, int reach, int lift,
                    float age) {
    if (age >= 1.f) {
        return;
    }
    const auto& p = f.p;
    const int count = b.particles(full, compact);
    for (int i = 0; i < count; ++i) {
        const auto n = f.hash(i + 272);
        const float t = sat(age * (1.f + float((n >> 12) & 63u) * .012f));
        const int a = scale(245, 1.f - smooth(t));
        const int angle = pick(n, 1024);
        const int radius = scale(reach / 2 + pick(n >> 8, reach / 2), out(t));
        const int px = x + dx(angle, radius);
        const int py = y + dy(angle, radius * 2 / 3) - scale(lift, pulse(t)) + scale(28, t * t);
        if (!b.small && i % 5 == 1) {
            b.glow(px, py, 12, 12, p.bright, a * 2 / 3);
        }
        if (!b.small && i % 7 == 0) {
            b.star(px, py, 2, p.pale, a);
        } else {
            b.dot(px, py, i % 3 ? p.bright : p.pale, a, i % 3 == 1 ? 2 : 1);
        }
    }
}
inline void rune(Brush& b, const Frame& f, int x, int y, int r) {
    const int a = scale(220, smooth(f.pre));
    const auto& p = f.p;
    b.glow(x, y, 3 * r, r, p.mid, a);
    b.ring(x, y, r, r / 4, p.bright, a);
    const int n = b.n(8, 4);
    for (int i = 0; i < n; ++i) {
        const int k = f.turn * 2 + i * 1024 / n;
        const int u = x + dx(k, r), v = y + dy(k, r / 4);
        b.rect(u - 1, v - 2, 2, 3, p.pale, a);
        if (!b.small) {
            b.arc(x, y, r - 4, r / 4 - 2, k, 73, 1, p.pale, a);
            b.dot(u, v - 4, p.bright, a);
        }
    }
}
inline void charge(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int r = mix(34, 16, f.pre);
    rune(b, f, 0, 0, r);
    b.ground();
    const int a = mix(60, 255, f.pre);
    b.glow(0, -21, 55, 69, p.bright, a / 2);
    if (!b.small) {
        b.arc(0, -22, r, r, f.turn * 5, 652, 1, p.mid, a);
    }
    glint(b, 0, -20, mix(2, 8, f.pre), p, a);
    b.body();
    for (int i = 0, n = b.particles(16, 5); i < n; ++i) {
        const int angle = i * 391 + f.turn;
        const int radius = mix(53 + pick(f.hash(i), 18), 3, f.pre);
        b.dot(dx(angle, radius), -21 + dy(angle, radius * 2 / 3), p.pale, a, 1 + i % 2);
    }
}
} // namespace rift::fx::library::detail
