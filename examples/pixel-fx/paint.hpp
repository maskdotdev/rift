#pragma once
#include "project.hpp"
#include <rift/fx/draw.hpp>

namespace project::paint {
using namespace rift;

constexpr Image sprite(int x, int y, int width, int height) {
    return {1, {float(x) / 2048, float(y) / 1280, float(width) / 2048, float(height) / 1280}};
}
inline constexpr Image white = sprite(1886, 1166, 2, 2);
inline constexpr Image glow = sprite(1928, 1160, 112, 112);
inline constexpr Image landscape = sprite(0, 0, 1920, 1152);

struct Stage {
    fx::Grid grid;
    float cell;
    Rect box(int x, int y, int w, int h) const {
        return {grid.anchor.x + float(x) * cell, grid.anchor.y + float(y) * cell, float(w) * cell,
                float(h) * cell};
    }
};
void hud(Ui& ui, const Model& model, Counts& counts, Viewport v, Stage stage);
} // namespace project::paint
