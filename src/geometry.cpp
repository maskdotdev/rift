#include <rift/geometry.hpp>

#include <algorithm>
#include <array>

namespace rift {
namespace {
bool extent(float n) {
    return n >= 0 && n <= coordinate_limit;
}
} // namespace

Rect Rect::inset(Insets d) const {
    const float width = std::max(0.f, w - d.left - d.right);
    const float height = std::max(0.f, h - d.top - d.bottom);
    return {x + d.left, y + d.top, width, height};
}
Rect intersect(Rect a, Rect b) {
    const float x = std::max(a.x, b.x);
    const float y = std::max(a.y, b.y);
    return {x, y, std::max(0.f, std::min(a.right(), b.right()) - x),
            std::max(0.f, std::min(a.bottom(), b.bottom()) - y)};
}
Rect centered(Point p, float width, float height) {
    return {p.x - width * .5f, p.y - height * .5f, width, height};
}

Viewport Viewport::fit(int width, int height, Insets d, float scale) {
    if (width < 1 || height < 1 || width > 65536 || height > 65536 ||
        !(scale >= .0625f && scale <= 64.f) || !extent(d.left) || !extent(d.top) || !extent(d.right) ||
        !extent(d.bottom)) {
        return {};
    }
    const Rect px{0, 0, float(width), float(height)};
    const Rect safe = px.inset(d);
    if (safe.empty()) {
        return {};
    }
    return {{0, 0, px.w / scale, px.h / scale},
            {safe.x / scale, safe.y / scale, safe.w / scale, safe.h / scale},
            scale};
}
Point Viewport::logical(Point p) const {
    return scale > 0 ? Point{p.x / scale, p.y / scale} : Point{};
}
Point Viewport::pixels(Point p) const {
    return {p.x * scale, p.y * scale};
}

bool split(Rect area, Axis axis, float gap, std::span<const Track> tracks, std::span<Rect> output) {
    if ((axis != Axis::horizontal && axis != Axis::vertical) || !valid(area) || !extent(gap) ||
        tracks.empty() || tracks.size() > track_limit || tracks.size() != output.size()) {
        return false;
    }
    const bool row = axis == Axis::horizontal;
    double space = double(row ? area.w : area.h) - double(gap) * double(tracks.size() - 1);
    double shares = 0;
    for (Track t : tracks) {
        if (!extent(t.basis) || !extent(t.share)) {
            return false;
        }
        space -= t.basis;
        shares += t.share;
    }
    if (space < 0) {
        return false;
    }
    double cursor = row ? area.x : area.y;
    std::array<Rect, track_limit> result;
    for (size_t i = 0; i < tracks.size(); ++i) {
        const Track t = tracks[i];
        const double size = t.basis + (shares > 0 ? space * t.share / shares : 0);
        result[i] = row ? Rect{float(cursor), area.y, float(size), area.h}
                        : Rect{area.x, float(cursor), area.w, float(size)};
        if (!valid(result[i])) {
            return false;
        }
        cursor += size + gap;
    }
    std::copy_n(result.begin(), tracks.size(), output.begin());
    return true;
}

bool Grid::usable() const {
    if (!valid(viewport) || viewport.empty() || columns == 0 || columns > 4096 || count > 1'000'000 ||
        !(cell_height >= 1 && cell_height <= 65536) || !extent(gap) || !std::isfinite(offset)) {
        return false;
    }
    return viewport.w > gap * float(columns - 1);
}
double Grid::max_offset() const {
    if (!usable() || count == 0) {
        return 0;
    }
    const uint32_t rows = (count + columns - 1) / columns;
    return std::max(0., double(rows) * (double(cell_height) + gap) - gap - viewport.h);
}
Range Grid::visible() const {
    if (!usable() || count == 0) {
        return {};
    }
    const double step = double(cell_height) + gap;
    const double top = std::clamp(offset, 0., max_offset());
    const auto first = uint32_t(std::floor((top + gap) / step));
    const auto last = uint32_t(std::ceil((top + viewport.h) / step));
    const auto limit = [this](uint32_t row) {
        return uint32_t(std::min(uint64_t(count), uint64_t(columns) * row));
    };
    return {limit(first), limit(last)};
}
bool Grid::reveal(uint32_t index) {
    if (!usable() || index >= count) {
        return false;
    }
    const double top = double(index / columns) * (double(cell_height) + gap);
    const double bottom = top + cell_height;
    const double limit = max_offset();
    offset = std::clamp(offset, 0., limit);
    if (top < offset || cell_height > viewport.h) {
        offset = top;
    } else if (bottom > offset + viewport.h) {
        offset = bottom - viewport.h;
    }
    offset = std::clamp(offset, 0., limit);
    return true;
}
Rect Grid::cell(uint32_t i) const {
    if (!usable() || i >= count) {
        return {};
    }
    const float width = (viewport.w - float(columns - 1) * gap) / float(columns);
    const double top = std::clamp(offset, 0., max_offset());
    return {viewport.x + float(i % columns) * (width + gap),
            viewport.y + float(double(i / columns) * (double(cell_height) + gap) - top), width,
            cell_height};
}

bool Isometric::usable() const {
    return valid(origin) && width >= .001f && height >= .001f && extent(width) && extent(height);
}
Point Isometric::project(Point tile, float z) const {
    if (!usable()) {
        return {};
    }
    return {origin.x + (tile.x - tile.y) * width * .5f,
            origin.y + (tile.x + tile.y) * height * .5f - z};
}
Point Isometric::ground(Point p) const {
    if (!usable()) {
        return {};
    }
    const float a = (p.x - origin.x) / width;
    const float b = (p.y - origin.y) / height;
    return {b + a, b - a};
}
} // namespace rift
