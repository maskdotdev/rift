#pragma once
#include <rift/fx/types.hpp>
#include <rift/ui.hpp>

namespace rift::fx {

// Anchor in UI coordinates. One art pixel covers an integer number of physical
// pixels, including when the UI itself uses a fractional design scale.
struct Grid {
    Point anchor;
    int pixel_size;
    float viewport_scale;
};

// Each mark costs at most one quad. An optional white radial mask on the
// same atlas as Ui's white pixel keeps solids and soft light in one batch.
inline void draw(Ui& ui, std::span<const Mark> marks, Grid grid, Image glow = {}) {
    if (!valid(grid.anchor) || grid.pixel_size < 1 || grid.pixel_size > 256 ||
        !(grid.viewport_scale >= .0625f && grid.viewport_scale <= 64.f)) {
        return ui.reject(Error::geometry);
    }
    const float inv = 1 / grid.viewport_scale;
    const float x = std::round(grid.anchor.x * grid.viewport_scale);
    const float y = std::round(grid.anchor.y * grid.viewport_scale);
    for (const auto& p : marks) {
        const Rect box{(x + float(p.x * grid.pixel_size)) * inv,
                       (y + float(p.y * grid.pixel_size)) * inv, float(p.w * grid.pixel_size) * inv,
                       float(p.h * grid.pixel_size) * inv};
        if (p.light) {
            if (glow.page) {
                ui.image(box, glow, rgb(p.rgb, p.alpha));
            }
        } else {
            ui.fill(box, rgb(p.rgb, p.alpha));
        }
    }
}

} // namespace rift::fx
