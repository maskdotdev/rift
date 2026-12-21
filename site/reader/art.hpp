#pragma once
#include "atlas.hpp"
#include <rift/fx/library/catalog.hpp>

// Starfall's original art stays in the example. The site loads it as a separate
// nearest-filtered texture. Text and ordinary fills still use the reader atlas.
namespace reader::art {
namespace lib = rift::fx::library;
using namespace rift;
constexpr Image tile(int x, int y, int w, int h) {
    return {3, {float(x) / 768, float(y) / 512, float(w) / 768, float(h) / 512}};
}
inline constexpr Image glow = tile(654, 20, 48, 48);
constexpr Image actor(int pose, int row) {
    return tile(360 + 80 * pose, 288 + 74 * row, 80, 74);
}
constexpr Image icon(lib::Kind kind) {
    const int i = int(kind);
    return tile(578 + 27 * (i % 7), 72 + 27 * (i / 7), 26, 26);
}
inline constexpr Color mint = rgb(0x68efcf), gold = rgb(0xffd48b), paper = rgb(0xf5f6f8);
inline constexpr Color ink = rgb(0x090f1b), dim = rgb(0xa8b6cb), border = rgb(0x2b384e);
inline void focus(Ui& ui, State state, Rect rect) {
    if (state.focused) {
        ui.stroke(rect, 3, paper);
        ui.stroke(rect.inset(3), 1, ink);
    }
}
inline void diamond(Ui& ui, Point p, float r, Color c) {
    ui.polygon({{{p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}}}, c, c);
}
inline void star(Ui& ui, Point p, float r, Color c) {
    const float d = r * .24f;
    ui.polygon({{{p.x, p.y - r}, {p.x + d, p.y}, {p.x, p.y + r}, {p.x - d, p.y}}}, c, c);
    ui.polygon({{{p.x - r, p.y}, {p.x, p.y - d}, {p.x + r, p.y}, {p.x, p.y + d}}}, c, c);
}
} // namespace reader::art
