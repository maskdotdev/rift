#pragma once
#include "atlas.hpp"
#include "project.hpp"
#include <rift/text.hpp>

namespace project::paint {
using namespace rift;
inline constexpr auto ink = rgb(0x080f17), paper = rgb(0xf4f4ef), quiet = rgb(0xa6bac9),
                      line = rgb(0x293846), aqua = rgb(0x63efdb), gold = rgb(0xffc275);
inline constexpr float tau = 6.28318530718f;
constexpr Image tile(int x, int y, int w, int h) {
    return {1, {float(x) / 2048, float(y) / 512, float(w) / 2048, float(h) / 512}};
}
inline constexpr Image white = tile(1440, 480, 1, 1), eclipse = tile(1024, 176, 256, 256),
                       disc = tile(1024, 448, 64, 64), glow = tile(1152, 448, 64, 64),
                       ring = tile(1280, 448, 64, 64);
inline void text(Ui& ui, std::string_view value, Rect box, float size, Color color,
                 Align align = Align::start, float tracking = 0) {
    label(ui, atlas::body, value, box, {size, color, align, tracking});
}
inline void dot(Ui& u, Point p, float d, Color c) {
    u.image(centered(p, d, d), disc, c);
}
inline void light(Ui& u, Point p, float d, Color c) {
    u.image(centered(p, d, d), glow, c);
}
void loom(Ui& ui, const Model& model, Rect field);
void pond(Ui& ui, const Model& model, Rect field);
void city(Ui& ui, const Model& model, Rect field);
void flare(Ui& ui, const Model& model, Rect field);
Grid table(Rect field, const Model& model);
void vault(App& app, const Grid& grid);
} // namespace project::paint
