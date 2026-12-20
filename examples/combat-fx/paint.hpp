#pragma once
#include "project.hpp"
#include <rift/fx/draw.hpp>

namespace project::paint {
using namespace rift;
// The scene and atlas share the original art grid.
constexpr Image tile(int x, int y, int w, int h) {
    return {1, {float(x) / 768, float(y) / 512, float(w) / 768, float(h) / 512}};
}
inline constexpr Image white = tile(710, 27, 2, 2);
inline constexpr Image glow = tile(654, 26, 48, 48);
inline constexpr Image background = tile(0, 0, 576, 288);
inline constexpr Image crowd_guard = tile(8, 436, 64, 64);
struct Layout {
    Rect arena;
    bool tall, small;
    float margin;
};
inline Layout layout(Viewport v) {
    const auto a = v.safe;
    const bool tall = a.w < a.h * 1.13f, small = a.h < 570 || a.w < 1030;
    const float margin = tall ? 14 : small ? 16 : 32;
    const float roof = tall ? 85 : small ? 58 : 88;
    const float floor = tall ? 221 : small ? 125 : 194;
    return {{a.x + margin, a.y + roof, a.w - 2 * margin, a.h - roof - floor}, tall, small, margin};
}
struct Stage {
    fx::Grid grid;
    float cell;
    Rect box(int x, int y, int w, int h) const {
        return {grid.anchor.x + float(x) * cell, grid.anchor.y + float(y) * cell, float(w) * cell,
                float(h) * cell};
    }
    Stage shift(int x, int y) const {
        return {{{grid.anchor.x + float(x) * cell, grid.anchor.y + float(y) * cell},
                 grid.pixel_size,
                 grid.viewport_scale},
                cell};
    }
};
void hud(Ui&, const Model&, Counts, uint32_t fps, Viewport, Layout);
} // namespace project::paint
