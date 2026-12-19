#pragma once
#include <rift/fx/motion.hpp>
#include <rift/fx/types.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace rift::fx::detail {

inline int roll(uint32_t seed, int index, int range) {
    return int(noise(seed, uint32_t(index)) % uint32_t(range));
}

// Exact match to int(std::round(x)) for all IEEE-754 floats in [-2^23, 2^23],
// avoiding libm roundf@plt calls on targets without SSE4.1 roundss.
inline int round_px(float x) {
    const double d = double(x);
    return int(d + std::copysign(0.5, d));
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

inline void fill_bytes(uint8_t* dst, size_t n, uint8_t value) {
#if defined(__SSE2__)
    if (n >= 16) {
        const __m128i v = _mm_set1_epi8(static_cast<char>(value));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + n - 16), v);
        size_t i = 0;
        do {
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i), v);
            i += 16;
        } while (i + 16 < n);
        return;
    }
#endif
    if (n >= 8) {
        const uint64_t v8 = uint64_t(value) * 0x0101010101010101ull;
        std::memcpy(dst + n - 8, &v8, 8);
        size_t i = 0;
        do {
            std::memcpy(dst + i, &v8, 8);
            i += 8;
        } while (i + 8 < n);
        return;
    }
    if (n >= 4) {
        const uint32_t v4 = uint32_t(value) * 0x01010101u;
        std::memcpy(dst, &v4, 4);
        std::memcpy(dst + n - 4, &v4, 4);
        return;
    }
    if (n > 0) {
        dst[0] = value;
        dst[n >> 1] = value;
        dst[n - 1] = value;
    }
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
    static constexpr int height = bottom - top;
    // 16 trailing clear sentinel bytes make Row 256 bytes (power-of-2 stride)
    // and let flush() read 16-byte SIMD/8-byte SWAR chunks without tail checks.
    struct alignas(16) Row {
        std::array<uint8_t, width + 16> pixels{};
        int lo = width, hi = 0;
    };
    static_assert(sizeof(Row) == 256);
    std::array<Row, height> rows{};
    int dirty_lo = height, dirty_hi = 0;

    void reset() {
        for (int r = dirty_lo; r < dirty_hi; ++r) {
            auto& row = rows[size_t(r)];
            if (row.hi) {
                fill_bytes(row.pixels.data() + row.lo, size_t(row.hi - row.lo), uint8_t(clear));
                row.lo = width;
                row.hi = 0;
            }
        }
        dirty_lo = height;
        dirty_hi = 0;
    }
    void dot(int x, int y, Ink ink) {
        const int col = x - left, r = y - top;
        if (unsigned(col) < unsigned(width) && unsigned(r) < unsigned(height)) {
            auto& row = rows[size_t(r)];
            row.pixels[size_t(col)] = ink;
            if (col < row.lo) {
                row.lo = col;
            }
            if (col + 1 > row.hi) {
                row.hi = col + 1;
            }
            if (r < dirty_lo) {
                dirty_lo = r;
            }
            if (r + 1 > dirty_hi) {
                dirty_hi = r + 1;
            }
        }
    }
    void span(int x0, int x1, int y, Ink ink) {
        const int r = y - top;
        if (unsigned(r) >= unsigned(height)) {
            return;
        }
        const int a = x0 > left ? x0 - left : 0;
        const int b = (x1 + 1 < right ? x1 + 1 : right) - left;
        if (a < b) {
            auto& row = rows[size_t(r)];
            fill_bytes(row.pixels.data() + a, size_t(b - a), uint8_t(ink));
            if (a < row.lo) {
                row.lo = a;
            }
            if (b > row.hi) {
                row.hi = b;
            }
            if (r < dirty_lo) {
                dirty_lo = r;
            }
            if (r + 1 > dirty_hi) {
                dirty_hi = r + 1;
            }
        }
    }
    static void heat_span(uint8_t* px, int a, int b, uint8_t v) {
        int i = a;
#if defined(__SSE2__)
        if (b - i >= 16) {
            const __m128i vv = _mm_set1_epi8(static_cast<char>(v));
            const __m128i vcore = _mm_set1_epi8(static_cast<char>(core));
            for (; i + 16 <= b; i += 16) {
                const __m128i u = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + i));
                const __m128i gt_core = _mm_cmpgt_epi8(u, vcore);
                const __m128i eff = _mm_andnot_si128(gt_core, u);
                const __m128i res = _mm_max_epu8(eff, vv);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(px + i), res);
            }
        }
#endif
        for (; i < b; ++i) {
            const uint8_t u = px[i];
            const uint8_t eff = u > core ? uint8_t(0) : u;
            px[i] = eff < v ? v : eff;
        }
    }
    void heat_row_pixels(Row& row, int x0, int x1, Ink ink) {
        const int a = x0 > left ? x0 - left : 0;
        const int b = (x1 + 1 < right ? x1 + 1 : right) - left;
        if (a < b) {
            heat_span(row.pixels.data(), a, b, uint8_t(ink));
        }
    }
    void heat_row(Row& row, int x0, int x1, Ink ink) {
        const int a = x0 > left ? x0 - left : 0;
        const int b = (x1 + 1 < right ? x1 + 1 : right) - left;
        if (a >= b) {
            return;
        }
        if (a < row.lo) {
            row.lo = a;
        }
        if (b > row.hi) {
            row.hi = b;
        }
        heat_span(row.pixels.data(), a, b, uint8_t(ink));
    }
    void heat(int x0, int x1, int y, Ink ink) {
        const int r = y - top;
        if (unsigned(r) >= unsigned(height)) {
            return;
        }
        const int a = x0 > left ? x0 - left : 0;
        const int b = (x1 + 1 < right ? x1 + 1 : right) - left;
        if (a >= b) {
            return;
        }
        auto& row = rows[size_t(r)];
        if (a < row.lo) {
            row.lo = a;
        }
        if (b > row.hi) {
            row.hi = b;
        }
        if (r < dirty_lo) {
            dirty_lo = r;
        }
        if (r + 1 > dirty_hi) {
            dirty_hi = r + 1;
        }
        heat_span(row.pixels.data(), a, b, uint8_t(ink));
    }
    void span_row(int row_i, int x0, int x1, Ink ink) {
        const int a = x0 > left ? x0 - left : 0;
        const int b = (x1 + 1 < right ? x1 + 1 : right) - left;
        if (a < b) {
            auto& row = rows[size_t(row_i)];
            fill_bytes(row.pixels.data() + a, size_t(b - a), uint8_t(ink));
            if (a < row.lo) {
                row.lo = a;
            }
            if (b > row.hi) {
                row.hi = b;
            }
        }
    }
    void disc(int x, int y, int rx, int ry, Ink ink) {
        if (rx <= 0 || ry <= 0) {
            return;
        }
        const int r0 = std::max(0, y - ry - top);
        const int r1 = std::min(height, y + ry - top + 1);
        if (r0 >= r1) {
            return;
        }
        if (r0 < dirty_lo) {
            dirty_lo = r0;
        }
        if (r1 > dirty_hi) {
            dirty_hi = r1;
        }
        const int cy = y - top;
        if (unsigned(cy) < unsigned(height)) {
            span_row(cy, x - rx, x + rx, ink);
        }
        const int col = x - left;
        if (unsigned(col) < unsigned(width)) {
            const int rt = cy - ry;
            if (unsigned(rt) < unsigned(height)) {
                auto& row = rows[size_t(rt)];
                row.pixels[size_t(col)] = ink;
                if (col < row.lo) {
                    row.lo = col;
                }
                if (col + 1 > row.hi) {
                    row.hi = col + 1;
                }
            }
            const int rb = cy + ry;
            if (unsigned(rb) < unsigned(height)) {
                auto& row = rows[size_t(rb)];
                row.pixels[size_t(col)] = ink;
                if (col < row.lo) {
                    row.lo = col;
                }
                if (col + 1 > row.hi) {
                    row.hi = col + 1;
                }
            }
        }
        const float frx = float(rx);
        const float fry2 = float(ry * ry);
        for (int j = 1; j < ry; ++j) {
            const float k = 1.f - float(j * j) / fry2;
            const int r = round_px(frx * (k > 0.f ? std::sqrt(k) : 0.f));
            const int x0 = x - r, x1 = x + r;
            const int rt = cy - j;
            if (unsigned(rt) < unsigned(height)) {
                span_row(rt, x0, x1, ink);
            }
            const int rb = cy + j;
            if (unsigned(rb) < unsigned(height)) {
                span_row(rb, x0, x1, ink);
            }
        }
    }
    void line_step_radius(XY a, XY b, Ink ink, int radius, int dx, int sx, int dy, int sy,
                          int error) {
        const int min_x = (a.x < b.x ? a.x : b.x) - radius;
        const int max_x = (a.x > b.x ? a.x : b.x) + radius;
        const int min_y = (a.y < b.y ? a.y : b.y) - radius;
        const int max_y = (a.y > b.y ? a.y : b.y) + radius;
        const bool inside = min_x >= left && max_x < right && min_y >= top && max_y < bottom;
        if (inside) {
            const int r0 = min_y - top;
            const int r1 = max_y - top + 1;
            if (r0 < dirty_lo) {
                dirty_lo = r0;
            }
            if (r1 > dirty_hi) {
                dirty_hi = r1;
            }
            auto put = [&](int col, int row_i) {
                auto& row = rows[size_t(row_i)];
                row.pixels[size_t(col)] = ink;
                if (col < row.lo) {
                    row.lo = col;
                }
                if (col + 1 > row.hi) {
                    row.hi = col + 1;
                }
            };
            int col = a.x - left, row_i = a.y - top;
            const int end_col = b.x - left, end_row = b.y - top;
            if (radius == 1) {
                for (;;) {
                    const int e = 2 * error;
                    const bool step_x = e >= dy;
                    const bool step_y = e <= dx;
                    if (step_x) {
                        error += dy;
                        col += sx;
                    }
                    if (step_y) {
                        error += dx;
                        row_i += sy;
                    }
                    if (step_x && step_y) {
                        auto& row = rows[size_t(row_i)];
                        const int c0 = sx > 0 ? col : col - 1;
                        row.pixels[size_t(c0)] = ink;
                        row.pixels[size_t(c0 + 1)] = ink;
                        if (c0 < row.lo) {
                            row.lo = c0;
                        }
                        if (c0 + 2 > row.hi) {
                            row.hi = c0 + 2;
                        }
                        put(col, row_i + sy);
                    } else if (step_x) {
                        put(col, row_i - 1);
                        put(col + sx, row_i);
                        put(col, row_i + 1);
                    } else {
                        auto& row = rows[size_t(row_i)];
                        const int cl = col - 1, cr = col + 1;
                        row.pixels[size_t(cl)] = ink;
                        row.pixels[size_t(cr)] = ink;
                        if (cl < row.lo) {
                            row.lo = cl;
                        }
                        if (cr + 1 > row.hi) {
                            row.hi = cr + 1;
                        }
                        put(col, row_i + sy);
                    }
                    if (col == end_col && row_i == end_row) {
                        return;
                    }
                }
            }
            for (;;) {
                const int e = 2 * error;
                const bool step_x = e >= dy;
                const bool step_y = e <= dx;
                if (step_x) {
                    error += dy;
                    col += sx;
                }
                if (step_y) {
                    error += dx;
                    row_i += sy;
                }
                if (step_x && step_y) {
                    for (int k = 0; k < radius; ++k) {
                        const int r = radius - k;
                        const int ri = row_i + sy * k;
                        auto& row = rows[size_t(ri)];
                        const int c0 = sx > 0 ? col + r - 1 : col - r;
                        row.pixels[size_t(c0)] = ink;
                        row.pixels[size_t(c0 + 1)] = ink;
                        if (c0 < row.lo) {
                            row.lo = c0;
                        }
                        if (c0 + 2 > row.hi) {
                            row.hi = c0 + 2;
                        }
                    }
                    put(col, row_i + sy * radius);
                } else if (step_x) {
                    for (int i = -radius; i <= radius; ++i) {
                        const int r = radius - std::abs(i);
                        put(col + sx * r, row_i + i);
                    }
                } else {
                    for (int k = 0; k < radius; ++k) {
                        const int r = radius - k;
                        const int ri = row_i + sy * k;
                        auto& row = rows[size_t(ri)];
                        const int cl = col - r, cr = col + r;
                        row.pixels[size_t(cl)] = ink;
                        row.pixels[size_t(cr)] = ink;
                        if (cl < row.lo) {
                            row.lo = cl;
                        }
                        if (cr + 1 > row.hi) {
                            row.hi = cr + 1;
                        }
                    }
                    put(col, row_i + sy * radius);
                }
                if (col == end_col && row_i == end_row) {
                    return;
                }
            }
        }
        for (;;) {
            const int e = 2 * error;
            const bool step_x = e >= dy;
            const bool step_y = e <= dx;
            if (step_x) {
                error += dy;
                a.x += sx;
            }
            if (step_y) {
                error += dx;
                a.y += sy;
            }
            if (step_x && step_y) {
                for (int k = 0; k < radius; ++k) {
                    const int r = radius - k;
                    const int y = a.y + sy * k;
                    dot(a.x + sx * r, y, ink);
                    dot(a.x + sx * (r - 1), y, ink);
                }
                dot(a.x, a.y + sy * radius, ink);
            } else if (step_x) {
                for (int i = -radius; i <= radius; ++i) {
                    const int r = radius - std::abs(i);
                    dot(a.x + sx * r, a.y + i, ink);
                }
            } else {
                for (int k = 0; k < radius; ++k) {
                    const int r = radius - k;
                    const int y = a.y + sy * k;
                    dot(a.x - r, y, ink);
                    dot(a.x + r, y, ink);
                }
                dot(a.x, a.y + sy * radius, ink);
            }
            if (a.x == b.x && a.y == b.y) {
                return;
            }
        }
    }
    // Continuation of a connected polyline where diamond(a, >=radius) is already
    // painted with `ink`, so even the first Bresenham step only writes its leading edge.
    void line_continue(XY a, XY b, Ink ink, int radius = 0) {
        if (a.x == b.x && a.y == b.y) {
            return;
        }
        if (radius == 0) {
            line(a, b, ink, 0, true);
            return;
        }
        const int dx = std::abs(b.x - a.x), sx = a.x < b.x ? 1 : -1;
        const int dy = -std::abs(b.y - a.y), sy = a.y < b.y ? 1 : -1;
        line_step_radius(a, b, ink, radius, dx, sx, dy, sy, dx + dy);
    }
    // Bresenham with a diamond nib. All call sites use recipe-bounded endpoints.
    void line(XY a, XY b, Ink ink, int radius = 0, bool connected = false) {
        // Connected strokes share a knot. Don't stamp a full nib at each
        // repeated endpoint, particularly on sub-pixel sections of a spiral.
        if (connected && a.x == b.x && a.y == b.y) {
            return;
        }
        const int dx = std::abs(b.x - a.x), sx = a.x < b.x ? 1 : -1;
        const int dy = -std::abs(b.y - a.y), sy = a.y < b.y ? 1 : -1;
        int error = dx + dy;
        if (connected) {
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
        if (radius == 0) {
            const bool inside = unsigned(a.x - left) < unsigned(width) &&
                                unsigned(b.x - left) < unsigned(width) &&
                                unsigned(a.y - top) < unsigned(height) &&
                                unsigned(b.y - top) < unsigned(height);
            if (inside) {
                const int r0 = (a.y < b.y ? a.y : b.y) - top;
                const int r1 = (a.y > b.y ? a.y : b.y) - top + 1;
                if (r0 < dirty_lo) {
                    dirty_lo = r0;
                }
                if (r1 > dirty_hi) {
                    dirty_hi = r1;
                }
                int col = a.x - left, row_i = a.y - top;
                const int end_col = b.x - left, end_row = b.y - top;
                for (;;) {
                    auto& row = rows[size_t(row_i)];
                    row.pixels[size_t(col)] = ink;
                    if (col < row.lo) {
                        row.lo = col;
                    }
                    if (col + 1 > row.hi) {
                        row.hi = col + 1;
                    }
                    if (col == end_col && row_i == end_row) {
                        return;
                    }
                    const int e = 2 * error;
                    if (e >= dy) {
                        error += dy;
                        col += sx;
                    }
                    if (e <= dx) {
                        error += dx;
                        row_i += sy;
                    }
                }
            }
            for (;;) {
                dot(a.x, a.y, ink);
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
        // Stamp the first full diamond, then only newly uncovered boundary
        // pixels on each subsequent Bresenham step (mathematically identical).
        for (int i = -radius; i <= radius; ++i) {
            const int r = radius - std::abs(i);
            span(a.x - r, a.x + r, a.y + i, ink);
        }
        if (a.x == b.x && a.y == b.y) {
            return;
        }
        line_step_radius(a, b, ink, radius, dx, sx, dy, sy, error);
    }
    void star(int x, int y, int rx, int ry, Ink color, Ink center) {
        if (ry >= 0) {
            span(x - rx, x + rx, y, color);
        }
        for (int dy = 1; dy <= ry; ++dy) {
            const int r = std::max(0, (rx / (dy + 1)) - 2);
            span(x - r, x + r, y - dy, color);
            span(x - r, x + r, y + dy, color);
        }
        span(x - rx / 2, x + rx / 2, y, center);
        line({x, y - ry / 2}, {x, y + ry / 2}, center);
    }
    void arc(int cx, int cy, int rx, int ry, int start, int sweep, Ink ink, int pen = 0) {
        const float frx = float(rx), fry = float(ry);
        const auto at = [&](int a) {
            return XY{cx + round_px(frx * cosine(a)), cy + round_px(fry * wave(a))};
        };
        auto p = at(start);
        for (int n = 0; n < sweep; n += 12) {
            const int next_n = n + 12 < sweep ? n + 12 : sweep;
            auto next = at(start + next_n);
            if (n == 0) {
                line(p, next, ink, pen, false);
            } else {
                line_continue(p, next, ink, pen);
            }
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
        constexpr uint8_t alphas[11]{0, 255, 255, 255, 255, 255, 255, 255, 255, 166, 132};
        // A solid run may extend the identical run immediately above it.
        // Runs in a tile never overlap, including translucent smoke.
        static_assert(Tile::width <= UINT8_MAX && Tile::height < UINT8_MAX);
        struct Above {
            uint32_t key; // (next_r + 1) | (w << 8) | (ink << 16); 0 means empty
            uint32_t idx;
        };
        std::array<Above, Tile::width> above{};
        Mark* const dst = out.data();
        const size_t cap = out.size();
        static constexpr uint64_t spread_table[11]{
            0x0000000000000000ull, 0x0101010101010101ull, 0x0202020202020202ull,
            0x0303030303030303ull, 0x0404040404040404ull, 0x0505050505050505ull,
            0x0606060606060606ull, 0x0707070707070707ull, 0x0808080808080808ull,
            0x0909090909090909ull, 0x0a0a0a0a0a0a0a0aull,
        };
        const int r_end = tile.dirty_hi;
        for (int r = tile.dirty_lo; r < r_end; ++r) {
            const auto& row = tile.rows[size_t(r)];
            const int hi = row.hi;
            int x = row.lo;
            if (x >= hi) {
                continue;
            }
            const int y = Tile::top + r;
            const uint32_t r1 = uint32_t(r + 1);
            const uint8_t* const px = row.pixels.data();
            while (x < hi) {
                const int start = x;
                const uint8_t value = px[x++];
                if (value == clear) {
                    if constexpr (std::endian::native == std::endian::little) {
                        while (x < hi) {
                            uint64_t word = 0;
                            std::memcpy(&word, px + x, 8);
                            if (word != 0) {
                                x += int(std::countr_zero(word) >> 3);
                                break;
                            }
                            x += 8;
                        }
                    } else {
                        while (x < hi && px[x] == clear) {
                            ++x;
                        }
                    }
                    continue;
                }
                // Trailing clear sentinel bytes guarantee termination at or before hi.
                if constexpr (std::endian::native == std::endian::little) {
                    const uint64_t spread = spread_table[value];
                    for (;;) {
                        uint64_t word = 0;
                        std::memcpy(&word, px + x, 8);
                        const uint64_t diff = word ^ spread;
                        if (diff != 0) [[likely]] {
                            x += int(std::countr_zero(diff) >> 3);
                            break;
                        }
                        x += 8;
                    }
                } else {
                    while (x < hi && px[x] == value) {
                        ++x;
                    }
                }
                const int run_w = x - start;
                const uint32_t wanted = r1 | (uint32_t(run_w) << 8) | (uint32_t(value) << 16);
                Above& ab = above[size_t(start)];
                if (ab.key == wanted) {
                    ++dst[ab.idx].h;
                    ++ab.key;
                    continue;
                }
                const uint8_t alpha = alphas[value];
                const uint32_t color = rgb[value];
                if (uint16_t(ab.key) == uint16_t(wanted)) [[unlikely]] {
                    Mark& last = dst[ab.idx];
                    if (last.rgb == color && last.alpha == alpha) {
                        ++last.h;
                        ab.key = wanted + 1u;
                        continue;
                    }
                }
                if (size == cap) [[unlikely]] {
                    stats.omitted = true;
                    return;
                }
                ab.key = wanted + 1u;
                ab.idx = uint32_t(size);
                dst[size++] = {int16_t(start + Tile::left), int16_t(y), uint8_t(run_w), 1, alpha,
                               false, color};
            }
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
