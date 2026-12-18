#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace rift {

// A guard band for off-screen geometry. Operations on valid rectangles stay
// far away from infinities and from overflowing device integer coordinates.
inline constexpr float coordinate_limit = 1'048'576;
struct Point {
    float x = 0, y = 0;
    constexpr bool operator==(const Point&) const = default;
};

struct Insets {
    float left = 0, top = 0, right = 0, bottom = 0;
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    constexpr float right() const { return x + w; }
    constexpr float bottom() const { return y + h; }
    constexpr Point center() const { return {x + w * .5f, y + h * .5f}; }
    constexpr bool empty() const { return w <= 0 || h <= 0; }
    constexpr bool contains(Point p) const {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }
    constexpr bool operator==(const Rect&) const = default;
    Rect inset(Insets edges) const;
    Rect inset(float each) const { return inset({each, each, each, each}); }
    Rect shifted(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
};

inline bool valid(Point p) {
    return std::abs(p.x) <= coordinate_limit && std::abs(p.y) <= coordinate_limit;
}
inline bool valid(Rect r) {
    return valid(Point{r.x, r.y}) && r.w >= 0 && r.h >= 0 && r.w <= coordinate_limit &&
           r.h <= coordinate_limit;
}
Rect intersect(Rect a, Rect b);
Rect centered(Point center, float width, float height);

struct Viewport {
    Rect screen{}, safe{};
    float scale = 0;
    // Pixels in, logical coordinates out. An invalid viewport has scale zero.
    static Viewport fit(int width_px, int height_px, Insets safe_px, float desired_scale);
    Point logical(Point pixels) const;
    Point pixels(Point logical) const;
};

// Fixed basis plus a share of the free space. Layout is all-or-nothing.
enum class Axis { horizontal, vertical };
struct Track {
    float basis, share;
    static constexpr Track fixed(float basis) { return {basis, 0}; }
    static constexpr Track grow(float share = 1) { return {0, share}; }
};
inline constexpr size_t track_limit = 64;
[[nodiscard]] bool split(Rect area, Axis axis, float gap, std::span<const Track> tracks,
                         std::span<Rect> output);

struct Range {
    uint32_t first, end; // Exclusive end.
};
struct Grid {
    Rect viewport{};
    uint32_t count = 0, columns = 0;
    float cell_height = 0, gap = 0;
    double offset = 0; // Preserve subpixel precision at the last row.

    bool usable() const;
    double max_offset() const;
    Range visible() const;
    Rect cell(uint32_t index) const;
    // Move as little as possible to show this cell. Invalid indices leave offset unchanged.
    [[nodiscard]] bool reveal(uint32_t index);
};

// Tile dimensions are the full diagonals of a diamond in logical units.
struct Isometric {
    Point origin{};
    float width = 0, height = 0;
    bool usable() const;
    Point project(Point tile, float elevation = 0) const;
    Point ground(Point screen) const;
};
} // namespace rift
