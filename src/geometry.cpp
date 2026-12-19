#include <rift/geometry.hpp>

#include <algorithm>
#include <array>

namespace rift {
namespace {
constexpr bool extent(float n) {
    return n >= 0 && n <= coordinate_limit;
}
} // namespace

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

Range Grid::visible() const {
    if (!usable() || count == 0) {
        return {};
    }
    const double step = double(cell_height) + gap;
    const uint32_t rows = (count + columns - 1) / columns;
    const double raw_max = double(rows) * step - gap - viewport.h;
    const double limit_offset = raw_max > 0. ? raw_max : 0.;
    const double top = std::clamp(offset, 0., limit_offset);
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
    const double step = double(cell_height) + gap;
    const double top = double(index / columns) * step;
    const double bottom = top + cell_height;
    const uint32_t rows = (count + columns - 1) / columns;
    const double raw_max = double(rows) * step - gap - viewport.h;
    const double limit = raw_max > 0. ? raw_max : 0.;
    offset = std::clamp(offset, 0., limit);
    if (top < offset || cell_height > viewport.h) {
        offset = top;
    } else if (bottom > offset + viewport.h) {
        offset = bottom - viewport.h;
    }
    offset = std::clamp(offset, 0., limit);
    return true;
}
} // namespace rift
