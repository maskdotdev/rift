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

// Logical units. Half open: contains its left and top edges, not its right
// and bottom edges. inset() stops width and height at zero.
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
    constexpr Rect inset(Insets edges) const {
        const float width = w - edges.left - edges.right;
        const float height = h - edges.top - edges.bottom;
        return {x + edges.left, y + edges.top, width > 0.f ? width : 0.f, height > 0.f ? height : 0.f};
    }
    constexpr Rect inset(float each) const { return inset({each, each, each, each}); }
    constexpr Rect shifted(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
};

// Finite and within coordinate_limit. Sizes must also be nonnegative. NaN fails.
inline bool valid(Point p) {
    return (int(std::abs(p.x) <= coordinate_limit) & int(std::abs(p.y) <= coordinate_limit)) != 0;
}
inline bool valid(Rect r) {
    return (int(std::abs(r.x) <= coordinate_limit) & int(std::abs(r.y) <= coordinate_limit) &
            int(r.w >= 0.f) & int(r.w <= coordinate_limit) & int(r.h >= 0.f) &
            int(r.h <= coordinate_limit)) != 0;
}
// The overlap of two rectangles, or a zero size when they are disjoint.
inline constexpr Rect intersect(Rect a, Rect b) {
    const float x = a.x > b.x ? a.x : b.x;
    const float y = a.y > b.y ? a.y : b.y;
    const float ar = a.x + a.w, br = b.x + b.w;
    const float ab = a.y + a.h, bb = b.y + b.h;
    const float rw = (ar < br ? ar : br) - x;
    const float rh = (ab < bb ? ab : bb) - y;
    return {x, y, rw > 0.f ? rw : 0.f, rh > 0.f ? rh : 0.f};
}
inline constexpr Rect centered(Point center, float width, float height) {
    return {center.x - width * .5f, center.y - height * .5f, width, height};
}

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

// Cell indices from first up to end.
struct Range {
    uint32_t first, end; // Exclusive end.
};
// A virtual list or table of count cells scrolled vertically by offset. Only
// usable() grids lay out cells. See docs/api.md#grid.
struct Grid {
    Rect viewport{};
    uint32_t count = 0, columns = 0;
    float cell_height = 0, gap = 0;
    double offset = 0; // Preserve subpixel precision at the last row.

    bool usable() const {
        return valid(viewport) && !viewport.empty() && columns != 0 && columns <= 4096 &&
               count <= 1'000'000 && (cell_height >= 1 && cell_height <= 65536) &&
               (gap >= 0 && gap <= coordinate_limit) && std::isfinite(offset) &&
               viewport.w > gap * float(columns - 1);
    }
    double max_offset() const {
        if (!usable() || count == 0) {
            return 0;
        }
        const uint32_t rows = (count + columns - 1) / columns;
        const double raw = double(rows) * (double(cell_height) + gap) - gap - viewport.h;
        return raw > 0. ? raw : 0.;
    }
    Range visible() const;
    Rect cell(uint32_t index) const {
        if (!usable() || index >= count) {
            return {};
        }
        const float width = (viewport.w - float(columns - 1) * gap) / float(columns);
        const uint32_t rows = (count + columns - 1) / columns;
        const double stride = double(cell_height) + gap;
        const double raw_max = double(rows) * stride - gap - viewport.h;
        const double limit = raw_max > 0. ? raw_max : 0.;
        const double top = offset < 0. ? 0. : (offset > limit ? limit : offset);
        return {viewport.x + float(index % columns) * (width + gap),
                viewport.y + float(double(index / columns) * stride - top), width, cell_height};
    }
    // Move as little as possible to show this cell. Invalid indices leave offset unchanged.
    [[nodiscard]] bool reveal(uint32_t index);
};

// Tile dimensions are the full diagonals of a diamond in logical units.
struct Isometric {
    Point origin{};
    float width = 0, height = 0;
    bool usable() const {
        return valid(origin) && width >= .001f && width <= coordinate_limit && height >= .001f &&
               height <= coordinate_limit;
    }
    Point project(Point tile, float elevation = 0) const {
        if (!usable()) {
            return {};
        }
        return {origin.x + (tile.x - tile.y) * width * .5f,
                origin.y + (tile.x + tile.y) * height * .5f - elevation};
    }
    Point ground(Point screen) const {
        if (!usable()) {
            return {};
        }
        const float a = (screen.x - origin.x) / width;
        const float b = (screen.y - origin.y) / height;
        return {b + a, b - a};
    }
};
} // namespace rift
