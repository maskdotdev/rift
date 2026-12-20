#pragma once
#include "project.hpp"
#include <rift/fx/draw.hpp>
namespace project::paint {
using namespace rift;
constexpr Image tile(int x, int y, int w, int h) {
    return {1, {float(x) / 768, float(y) / 512, float(w) / 768, float(h) / 512}};
}
inline constexpr Image white = tile(710, 27, 2, 2), glow = tile(654, 20, 48, 48);
inline constexpr Image plate = tile(0, 0, 576, 288);
constexpr Image actor(int index, int row) {
    return tile(360 + 80 * index, 288 + 74 * row, 80, 74);
}
constexpr Image emblem(int i) {
    return tile(578 + 27 * (i % 7), 72 + 27 * (i / 7), 26, 26);
}
struct Layout {
    Rect arena;
    bool tall, small;
    float margin;
};
inline Layout layout(Viewport v) {
    const auto a = v.safe;
    const bool tall = a.w < a.h * 1.13f;
    const bool small = !tall && (a.h < 627 || a.w < 1070);
    const float margin = tall ? 12 : small ? 15 : 29;
    const float roof = tall ? 99 : small ? 54 : 78;
    const float floor = tall ? 344 : small ? 147 : 227;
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
