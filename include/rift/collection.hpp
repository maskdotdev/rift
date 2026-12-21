#pragma once
#include <algorithm>
#include <optional>
#include <rift/ui.hpp>

namespace rift {

// Arrows never wrap. Next/previous use reading order. A screen decides how
// to leave its grid, fetch a stable key and reveal it in the next layout.
[[nodiscard]] inline std::optional<uint32_t> grid_neighbor(const Grid& grid, uint32_t at,
                                                           EventKind direction) {
    if (at >= grid.count || !grid.usable()) {
        return {};
    }
    const auto step = grid.columns;
    switch (direction) {
    case EventKind::above:
        if (at >= step) {
            return at - step;
        }
        break;
    case EventKind::below:
        if (at + step < grid.count) {
            return at + step;
        }
        break;
    case EventKind::left:
    case EventKind::previous:
        if (at && (direction == EventKind::previous || at % step)) {
            return at - 1;
        }
        break;
    case EventKind::right:
    case EventKind::next:
        if (at + 1 < grid.count && (direction == EventKind::next || (at + 1) % step)) {
            return at + 1;
        }
        break;
    default:
        break;
    }
    return {};
}

// An absolute index, its row counted from the first visible row, and its box.
struct GridCell {
    uint32_t index, visible_row; // Absolute item, row relative to the visible range.
    Rect box;
};

// Clips to the viewport and paints each visible cell until a frame error.
// An unusable grid rejects the frame with Error::layout.
template <class Paint> void visible_cells(Ui& ui, const Grid& grid, Paint&& paint) {
    if (!grid.usable()) {
        return ui.reject(Error::layout);
    }
    Clip clip(ui, grid.viewport);
    const auto area = ui.clip();
    if (area.empty() || ui.error() != Error::ok) {
        return;
    }
    auto range = grid.visible();
    const auto origin = range.first;
    // Keep the row relative to the grid even if a parent crops its first rows.
    if (area.h < grid.viewport.h) {
        auto cropped = grid;
        cropped.viewport.h = area.h;
        cropped.offset =
            std::clamp(grid.offset, 0., grid.max_offset()) + (double(area.y) - grid.viewport.y);
        range = cropped.visible();
    }
    for (auto i = range.first; i < range.end && ui.error() == Error::ok; ++i) {
        const auto box = grid.cell(i);
        if (!intersect(box, area).empty()) {
            paint(GridCell{i, (i - origin) / grid.columns, box});
        }
    }
}

// Geometry only. The caller owns contrast, decoration and whether a track is shown.
[[nodiscard]] inline Rect scroll_thumb(const Grid& grid, Rect track, float minimum = 0) {
    if (!grid.usable() || !valid(track) || track.empty() || minimum < 0 || !std::isfinite(minimum)) {
        return {};
    }
    const double limit = grid.max_offset();
    if (limit == 0) {
        return track;
    }
    const float h = track.h * grid.viewport.h / (float(limit) + grid.viewport.h);
    const float size = std::min(track.h, std::max(minimum, h));
    const float t = float(std::clamp(grid.offset / limit, 0., 1.));
    return {track.x, track.y + (track.h - size) * t, track.w, size};
}
} // namespace rift
