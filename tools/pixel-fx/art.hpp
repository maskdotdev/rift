#pragma once
// Offline pixel-art tools for Spellwell. The player loads only one baked PNG.
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace art {
using RGB = uint32_t;
constexpr int width = 640, height = 384, ox = 320, oy = 256;
constexpr int scale = 3, page_w = 2048, page_h = 1280;
inline SDL_Surface* page;
inline uint32_t state = 128912;
inline int roll(int n) {
    state = state * 1664525u + 1013904223u;
    return int((state >> 8) % uint32_t(n));
}
inline int rnd(double n) {
    return int(std::round(n));
}
inline RGB blend(RGB a, RGB b, double t) {
    t = std::clamp(t, 0., 1.);
    const auto channel = [&](int i) {
        return uint32_t(rnd((a >> i & 255u) * (1 - t) + (b >> i & 255u) * t)) << i;
    };
    return channel(16) | channel(8) | channel(0);
}
inline void texel(int x, int y, RGB rgb, int alpha = 255) {
    if (x < 0 || y < 0 || x >= page_w || y >= page_h) {
        std::abort();
    }
    auto* row = static_cast<uint8_t*>(page->pixels) + y * page->pitch;
    reinterpret_cast<SDL_Color*>(row)[x] = {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb),
                                            uint8_t(alpha)};
}
struct Point {
    int x, y;
};
struct Surface {
    int x0, y0, zoom;
    int l, r, t, b;
    void dot(int x, int y, RGB color) const {
        if (x < l || x > r || y < t || y > b) {
            return;
        }
        for (int j = 0; j < zoom; ++j) {
            for (int i = 0; i < zoom; ++i) {
                texel(x0 + x * zoom + i, y0 + y * zoom + j, color);
            }
        }
    }
    void box(int x, int y, int w, int h, RGB color) const {
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) {
                dot(x + i, y + j, color);
            }
        }
    }
    void line(int x, int y, int a, int btm, RGB color) const {
        const int n = std::max({1, std::abs(a - x), std::abs(btm - y)});
        for (int i = 0; i <= n; ++i) {
            dot(x + rnd(double(a - x) * i / n), y + rnd(double(btm - y) * i / n), color);
        }
    }
    void ellipse(int x, int y, int rx, int ry, RGB color) const {
        for (int j = -ry; j <= ry; ++j) {
            const int half = rnd(rx * std::sqrt(1. - double(j * j) / (ry * ry + .01)));
            box(x - half, y + j, 2 * half + 1, 1, color);
        }
    }
    void polygon(std::initializer_list<Point> poly, RGB color) const {
        std::array<int, 64> xs{};
        int y0p = b, y1p = t;
        for (auto p : poly) {
            y0p = std::min(y0p, p.y);
            y1p = std::max(y1p, p.y);
        }
        for (int y = y0p; y <= y1p; ++y) {
            int count = 0;
            auto prev = *(poly.end() - 1);
            for (auto p : poly) {
                if ((p.y > y) != (prev.y > y)) {
                    xs[size_t(count++)] = p.x + rnd(double(prev.x - p.x) * (y - p.y) / (prev.y - p.y));
                }
                prev = p;
            }
            std::sort(xs.begin(), xs.begin() + count);
            for (int i = 0; i + 1 < count; i += 2) {
                line(xs[size_t(i)], y, xs[size_t(i + 1)], y, color);
            }
        }
    }
};
inline constexpr Surface world{ox * scale,     oy * scale, scale,          -ox,
                               width - ox - 1, -oy,        height - oy - 1};
} // namespace art
