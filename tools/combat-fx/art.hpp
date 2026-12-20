#pragma once
// Offline, deterministic drawing tools for Red Pass. Coordinates are art pixels.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

namespace art {
using Ink = uint32_t;
constexpr int width = 768, height = 512;
struct Texel {
    uint8_t r, g, b, a;
};
inline Texel image[height][width];
inline uint32_t state = 30912;
inline int pick(int n) {
    state = state * 1664525u + 1013904223u;
    return int((state >> 8) % uint32_t(n));
}
inline int rnd(double x) {
    return int(std::round(x));
}
inline Ink mix(Ink a, Ink b, double k) {
    k = std::clamp(k, 0., 1.);
    auto pair = [&](int n) {
        return uint32_t(rnd(double((a >> n) & 255u) * (1 - k) + double((b >> n) & 255u) * k)) << n;
    };
    return pair(16) | pair(8) | pair(0);
}
struct P {
    int x, y;
};
struct Pad {
    int l, t, w, h, ox, oy;
    Pad shift(int dx, int dy) const { return {l, t, w, h, ox + dx, oy + dy}; }
    bool in(int x, int y) const { return x >= l && y >= t && x < l + w && y < t + h; }
    void dot(int x, int y, Ink c, int alpha = 255) const {
        x += ox;
        y += oy;
        if (!in(x, y)) {
            return;
        }
        if (x < 0 || y < 0 || x >= width || y >= height) {
            std::abort();
        }
        image[y][x] = {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c), uint8_t(alpha)};
    }
    Ink get(int x, int y) const {
        x += ox;
        y += oy;
        if (!in(x, y)) {
            return 0;
        }
        const auto v = image[y][x];
        return (uint32_t(v.r) << 16) | (uint32_t(v.g) << 8) | v.b;
    }
    void over(int x, int y, Ink c, double k) const { dot(x, y, mix(get(x, y), c, k)); }
    void box(int x, int y, int dx, int dy, Ink c) const {
        for (int j = y; j < y + dy; ++j) {
            for (int i = x; i < x + dx; ++i) {
                dot(i, j, c);
            }
        }
    }
    void line(int x, int y, int u, int v, Ink c) const {
        const int d = std::max({1, std::abs(x - u), std::abs(y - v)});
        for (int i = 0; i <= d; i++) {
            dot(x + rnd(double(i) * (u - x) / d), y + rnd(double(i) * (v - y) / d), c);
        }
    }
    void chain(std::initializer_list<P> ps, Ink c) const {
        auto prev = *ps.begin();
        for (auto p : ps) {
            line(prev.x, prev.y, p.x, p.y, c);
            prev = p;
        }
    }
    void oval(int x, int y, int a, int b, Ink c) const {
        for (int j = -b; j <= b; ++j) {
            int k = rnd(a * std::sqrt(1. - double(j * j) / double(b * b + .01)));
            box(x - k, y + j, 2 * k + 1, 1, c);
        }
    }
    void halo(int x, int y, int a, int b, Ink c, double alpha) const {
        for (int j = -b; j <= b; j++) {
            for (int i = -a; i <= a; i++) {
                const double r = double(i * i) / (a * a) + double(j * j) / (b * b);
                if (r < 1) {
                    over(x + i, y + j, c, alpha * (1 - r) * (1 - r));
                }
            }
        }
    }
    void poly(std::initializer_list<P> ps, Ink c) const {
        int top = ps.begin()->y, btm = top;
        for (const auto p : ps) {
            top = std::min(top, p.y);
            btm = std::max(btm, p.y);
        }
        for (int j = top; j < btm; ++j) {
            std::array<int, 32> hits{};
            int n = 0;
            auto prev = *(ps.end() - 1);
            for (auto p : ps) {
                if ((prev.y > j) != (p.y > j)) {
                    if (n == 32) {
                        std::abort();
                    }
                    hits[size_t(n++)] =
                        prev.x + rnd(double(j - prev.y) * (p.x - prev.x) / (p.y - prev.y));
                }
                prev = p;
            }
            std::sort(hits.begin(), hits.begin() + n);
            for (int k = 0; k + 1 < n; k += 2) {
                box(hits[size_t(k)], j, 1 + hits[size_t(k + 1)] - hits[size_t(k)], 1, c);
            }
        }
    }
};
constexpr Pad field{0, 0, 576, 288, 288, 180};
constexpr Ink black = 0x100f20, night = 0x1b1931;
} // namespace art
