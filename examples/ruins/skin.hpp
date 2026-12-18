#pragma once
#include "app.hpp"
#include "atlas.hpp"

#include <algorithm>
#include <cstdio>

namespace ruins::skin {
using namespace rift;
inline constexpr auto ivory = rgb(0xfff2d2);
inline constexpr auto gold = rgb(0xf6ca78);
inline constexpr auto edge = rgb(0xbc9255);
inline constexpr auto quiet = rgb(0xc7c9ba);
inline constexpr auto blue = rgb(0x8bdcd8);
inline constexpr auto ink = rgb(0x0d1a20);
inline constexpr auto shadow = rgb(0x050e16, 175);

constexpr Image sprite(float x, float y, float width, float height) {
    return {1, {x / 2048, y / 512, width / 2048, height / 512}};
}
constexpr Image actor(int i) {
    return sprite(4 + 256.f * float(i), 4, 248, 248);
}
constexpr Image icon(int i) {
    return sprite(4 + 128.f * float(i % 8), 260 + 128.f * float(i / 8), 120, 120);
}
constexpr Image disc = sprite(1024, 448, 64, 64);
constexpr Image glow = sprite(1152, 448, 64, 64);
constexpr Image ring = sprite(1280, 448, 64, 64);
constexpr Image cut = sprite(1536, 448, 64, 64);
inline Rect square(Point center, float size) {
    return centered(center, size, size);
}

inline void panel(Ui& u, Rect r, Color color, float corner = 9) {
    const float s = std::min({corner, r.w * .45f, r.h * .45f});
    constexpr float px = 12.f / 2048, py = 12.f / 512;
    u.nine_slice(r, cut, {s, s, s, s}, {px, py, px, py}, color);
}
inline void framed(Ui& u, Rect r, Color color, Color rim, float thickness = 1.6f) {
    panel(u, r.shifted(0, 3), shadow);
    panel(u, r, rim);
    panel(u, r.inset(thickness), color, 8);
}
inline void diamond(Ui& u, Point p, float radius, Color c) {
    u.polygon({{{p.x, p.y - radius}, {p.x + radius, p.y}, {p.x, p.y + radius}, {p.x - radius, p.y}}}, c,
              c);
}
inline void body(Ui& u, std::string_view value, Rect r, float size = 18, Color c = ivory,
                 Align align = Align::start, float tracking = 0) {
    label(u, atlas::body, value, r, {size, c, align, tracking});
}
inline void title(Ui& u, std::string_view value, Rect r, float size, Color c = ivory,
                  Align align = Align::start) {
    label(u, atlas::title, value, r.shifted(0, 2), {size, rgb(0x00080c, 180), align});
    label(u, atlas::title, value, r, {size, c, align});
}
inline void text_shadow(Ui& u, std::string_view value, Rect r, float size, Color c = ivory,
                        Align align = Align::center, float spacing = 0) {
    body(u, value, r.shifted(0, 1.5f), size, rgb(0x030a10, 220), align, spacing);
    body(u, value, r, size, c, align, spacing);
}
inline void ornament(Ui& u, Point p, float length) {
    u.fill({p.x - length / 2, p.y, length / 2 - 8, 1}, edge);
    u.fill({p.x + 8, p.y, length / 2 - 8, 1}, edge);
    diamond(u, p, 4, gold);
}

inline void button(Ui& u, Rect r, State state, const char* value, bool enabled = true) {
    const auto face = !enabled                     ? rgb(0x273234)
                      : state.pressed              ? rgb(0x186156)
                      : state.hot || state.focused ? rgb(0x247871)
                                                   : rgb(0x18504e);
    framed(u, r, face,
           !enabled        ? rgb(0x536261)
           : state.focused ? ivory
                           : edge,
           state.focused ? 2.8f : 1.6f);
    body(u, value, r.shifted(0, state.pressed ? 1.f : 0.f), 19, enabled ? ivory : rgb(0x98a09a),
         Align::center, .5f);
}

inline void focus_mark(Ui& u, Rect r, State state) {
    if (!state.focused) {
        return;
    }
    const Point p{r.center().x, r.y - 8};
    diamond(u, p, 7, ink);
    diamond(u, p, 5, gold);
}
inline constexpr uint32_t impact_time(Skill skill) {
    return skill == Skill::strike ? 95 : 250;
}
void skill_effect(Ui& ui, const Model& model, Rect hero, Rect foe, float scale);
void pack(App& app, Rect safe);
void result(App& app, Rect safe);
} // namespace ruins::skin
