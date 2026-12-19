#pragma once
#include <rift/fx/motion.hpp>
#include <rift/fx/types.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace rift::fx::detail {

inline int roll(uint32_t seed, int index, int range) {
    return int(noise(seed, uint32_t(index)) % uint32_t(range));
}

inline int round_px(float x) {
    return int(std::round(x));
}
inline float unit(float f) {
    return std::clamp(f, 0.f, 1.f);
}
inline float ease(float f) {
    return 1 - (1 - f) * (1 - f);
}
inline float smooth(float f) {
    return f * f * (3 - 2 * f);
}

struct XY {
    int x, y;
};

enum Ink : uint8_t { clear, rim, shade, mid, bright, pale, core, abyss, deep, smoke, ash };
inline constexpr std::array<uint32_t, 11> inks(Palette p) {
    return {0, p.rim, p.shade, p.mid, p.bright, p.pale, p.core, 0x09071c, 0x1d1235, 0x2b203e, p.rim};
}

// Rasterise hard silhouettes into a small scratch tile, then emit horizontal
// colour runs. Overlap costs no additional Rift quads. Row bounds are also the
// clear list, so a narrow bolt never needs to scan the whole tile.
class Tile final {
  public:
    static constexpr int left = -112, right = 112, top = -144, bottom = 32;
    static constexpr int width = right - left;
    struct Row {
        std::array<uint8_t, width> pixels{};
        int lo = width, hi = 0;
    };
    std::array<Row, bottom - top> rows{};

    void reset() {
        for (auto& row : rows) {
            if (row.hi) {
                std::fill(row.pixels.begin() + row.lo, row.pixels.begin() + row.hi, uint8_t(clear));
                row.lo = width;
                row.hi = 0;
            }
        }
    }
    void dot(int x, int y, Ink ink) {
        if (x >= left && x < right && y >= top && y < bottom) {
            auto& row = rows[size_t(y - top)];
            row.pixels[size_t(x - left)] = ink;
            row.lo = std::min(row.lo, x - left);
            row.hi = std::max(row.hi, x - left + 1);
        }
    }
    void span(int x0, int x1, int y, Ink ink) {
        if (y < top || y >= bottom) {
            return;
        }
        const int a = std::max(left, x0) - left, b = std::min(right, x1 + 1) - left;
        if (a < b) {
            auto& row = rows[size_t(y - top)];
            std::fill(row.pixels.begin() + a, row.pixels.begin() + b, uint8_t(ink));
            row.lo = std::min(row.lo, a);
            row.hi = std::max(row.hi, b);
        }
    }
    void heat(int x0, int x1, int y, Ink ink) {
        if (y < top || y >= bottom) {
            return;
        }
        const int a = std::max(left, x0) - left, b = std::min(right, x1 + 1) - left;
        if (a >= b) {
            return;
        }
        auto& row = rows[size_t(y - top)];
        row.lo = std::min(row.lo, a);
        row.hi = std::max(row.hi, b);
        for (int i = a; i < b; ++i) {
            auto& under = row.pixels[size_t(i)];
            under = under > core ? uint8_t(ink) : std::max(under, uint8_t(ink));
        }
    }
    void disc(int x, int y, int rx, int ry, Ink ink) {
        if (rx <= 0 || ry <= 0) {
            return;
        }
        for (int j = -ry; j <= ry; ++j) {
            const int r = round_px(float(rx) * std::sqrt(1.f - float(j * j) / float(ry * ry)));
            span(x - r, x + r, y + j, ink);
        }
    }
    // Bresenham with a diamond nib. All call sites use recipe-bounded endpoints.
    void line(XY a, XY b, Ink ink, int radius = 0, bool connected = false) {
        // Connected strokes share a knot. Don't stamp a full nib at each
        // repeated endpoint, particularly on sub-pixel sections of a spiral.
        const int dx = std::abs(b.x - a.x), sx = a.x < b.x ? 1 : -1;
        const int dy = -std::abs(b.y - a.y), sy = a.y < b.y ? 1 : -1;
        int error = dx + dy;
        for (;;) {
            if (connected) {
                connected = false;
            } else if (radius) {
                for (int i = -radius; i <= radius; ++i) {
                    const int r = radius - std::abs(i);
                    span(a.x - r, a.x + r, a.y + i, ink);
                }
            } else {
                dot(a.x, a.y, ink);
            }
            if (a.x == b.x && a.y == b.y) {
                return;
            }
            const int e = 2 * error;
            if (e >= dy) {
                error += dy;
                a.x += sx;
            }
            if (e <= dx) {
                error += dx;
                a.y += sy;
            }
        }
    }
    void star(int x, int y, int rx, int ry, Ink color, Ink center) {
        for (int dy = -ry; dy <= ry; ++dy) {
            const int r = dy == 0 ? rx : std::max(0, (rx / (std::abs(dy) + 1)) - 2);
            span(x - r, x + r, y + dy, color);
        }
        span(x - rx / 2, x + rx / 2, y, center);
        line({x, y - ry / 2}, {x, y + ry / 2}, center);
    }
    void arc(int cx, int cy, int rx, int ry, int start, int sweep, Ink ink, int pen = 0) {
        const auto at = [&](int a) {
            return XY{cx + round_px(float(rx) * cosine(a)), cy + round_px(float(ry) * wave(a))};
        };
        auto p = at(start);
        for (int n = 0; n < sweep; n += 12) {
            auto next = at(start + std::min(n + 12, sweep));
            line(p, next, ink, pen, n != 0);
            p = next;
        }
    }
};

struct Writer {
    std::span<Mark> out;
    uint32_t limit;
    size_t size = 0;
    Sample stats{};

    void rect(int x, int y, int w, int h, uint32_t rgb, int alpha = 255, bool light = false) {
        if (alpha <= 0 || w <= 0 || h <= 0) {
            return;
        }
        if (size == out.size()) {
            stats.omitted = true;
            return;
        }
        out[size++] = {int16_t(x), int16_t(y), uint8_t(w), uint8_t(h), uint8_t(std::min(255, alpha)),
                       light,      rgb};
    }
    void glow(int x, int y, int rx, int ry, uint32_t c, int a) {
        rect(x - rx, y - ry, rx * 2, ry * 2, c, a, true);
    }
    void flush(const Tile& tile, Palette palette) {
        const auto rgb = inks(palette);
        // A solid run may extend the identical run immediately above it.
        // Starts are one-based so zero is always "no previous rectangle".
        // Runs in a tile never overlap, including translucent smoke.
        static_assert(Tile::width <= UINT8_MAX && Tile::bottom - Tile::top <= UINT8_MAX);
        std::array<uint32_t, Tile::width> above{};
        int y = Tile::top;
        for (const auto& row : tile.rows) {
            int x = row.lo;
            while (x < row.hi) {
                const int start = x;
                const auto value = row.pixels[size_t(x++)];
                while (x < row.hi && row.pixels[size_t(x)] == value) {
                    ++x;
                }
                if (value != clear) {
                    const int alpha = value == smoke ? 166 : value == ash ? 132 : 255;
                    auto& index = above[size_t(start)];
                    if (index != 0) {
                        auto& last = out[index - 1];
                        if (last.y + last.h == y && last.w == x - start && last.rgb == rgb[value] &&
                            last.alpha == alpha) {
                            ++last.h;
                            continue;
                        }
                    }
                    rect(start + Tile::left, y, x - start, 1, rgb[value], alpha);
                    index = uint32_t(size);
                    if (stats.omitted) {
                        return;
                    }
                }
            }
            ++y;
        }
    }
    // One atomic admission for the entire particle, including its halo/trail.
    bool admit(size_t cost) {
        if (stats.particles >= limit || out.size() - size < cost) {
            // Stop at the first unaffordable particle. A smaller mark budget
            // must produce a prefix, even if a later particle would be cheaper.
            limit = stats.particles;
            ++stats.dropped;
            return false;
        }
        ++stats.particles;
        return true;
    }
};

} // namespace rift::fx::detail
