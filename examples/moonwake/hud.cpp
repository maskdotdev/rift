#include "atlas.hpp"
#include "project.hpp"
#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;
namespace {
constexpr Color cream = rgb(0xfff5db), gold = rgb(0xf5c878), white_ink = rgb(0xf5f8ff);

void diamond(Ui& ui, Point p, float r, Color color) {
    ui.polygon({{{p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}}}, color, color);
}
void bevel(Ui& ui, Rect r, float corner, Color c, float border = 0) {
    const auto x = r.x, y = r.y, w = r.w, h = r.h;
    // A positive border means the next layer covers the center. Preserve the
    // corners and overlap that layer by a point to avoid seams at fractional scales.
    if (border > 0) {
        ui.fill({x + corner, y, w - 2 * corner, border + 1}, c);
        ui.fill({x + corner, y + h - border - 1, w - 2 * corner, border + 1}, c);
    } else {
        ui.fill({x + corner, y, w - 2 * corner, h}, c);
    }
    ui.polygon({{{x, y + corner}, {x + corner, y}, {x + corner, y + h}, {x, y + h - corner}}}, c, c);
    ui.polygon(
        {{{x + w - corner, y}, {x + w, y + corner}, {x + w, y + h - corner}, {x + w - corner, y + h}}},
        c, c);
}

void words(Ui& ui, const Font& font, const char* text, Rect r, Type type) {
    Type shadow = type;
    shadow.color = rgb(0x020816, 204);
    label(ui, font, text, r.shifted(1, 2), shadow);
    label(ui, font, text, r, type);
}

void arc(Ui& ui, Point p, float r, float from, float to, float thickness, Color c) {
    Point a{p.x + std::cos(from) * r, p.y + std::sin(from) * r};
    for (int i = 1; i <= 24; ++i) {
        const float t = std::lerp(from, to, float(i) / 24);
        const Point b{p.x + std::cos(t) * r, p.y + std::sin(t) * r};
        ui.line(a, b, thickness, c);
        a = b;
    }
}

void crest(Ui& ui, Point p, float scale) {
    const auto off = [&](float x, float y) { return Point{p.x + x * scale, p.y + y * scale}; };
    // Two fine orbits, a four-point beacon and the reflection below it.
    arc(ui, off(0, -3), 22 * scale, .33f, 2.82f, 1.5f * scale, gold);
    arc(ui, off(0, -3), 22 * scale, 3.54f, 5.9f, 1.5f * scale, gold);
    const auto ray = [&](float w, float h, Color ink) {
        ui.polygon({{off(-w, -3), off(0, -3 - h), off(w, -3), off(0, -3 + h)}}, ink, ink);
    };
    ray(28, 5, gold);
    ray(7, 29, gold);
    ray(4.5f, 18, rgb(0x105587));
    ray(3, 11, rgb(0x95fff7));
    for (int i = 0; i < 3; ++i) {
        const float half = 13.f - float(i) * 4;
        ui.fill({p.x - half * scale, p.y + (26 + float(i) * 4) * scale, 2 * half * scale, 1.4f * scale},
                gold);
    }
}

void brand(Ui& ui, Rect safe, bool compact) {
    const float x = safe.x + (compact ? 14.f : 32.f), y = safe.y + (compact ? 12.f : 24.f);
    const bool narrow = safe.w < 430;
    const float u = narrow ? .60f : compact ? .68f : 1.f;
    crest(ui, {x + 28 * u, y + 35 * u}, u);
    const float left = x + 69 * u;
    words(ui, atlas::body, compact ? "FRACTARA" : "FRACTARA   /   SHADER LAB",
          {left + 1, y, 275, 17 * u}, {compact ? 11.f : 14.f, gold, Align::start, 1.9f * u});
    words(ui, atlas::title, "Moonwake", {left, y + 13 * u, 294, 54 * u},
          {narrow    ? 26.f
           : compact ? 32.f
                     : 50.f,
           cream, Align::start, .4f});
}

enum class Tool { compare, pause, reset, hud };
void icon(Ui& ui, Tool tool, Point p, bool active, Color ink) {
    const auto pt = [&](float x, float y) { return Point{p.x + x, p.y + y}; };
    const auto line = [&](float x, float y, float ex, float ey) {
        ui.line(pt(x, y), pt(ex, ey), 2, ink);
    };
    switch (tool) {
    case Tool::compare:
        ui.stroke(centered(p, 21, 15), 1.6f, ink);
        ui.fill({p.x - 8, p.y - 5.5f, 7, 11}, ink);
        line(0, -11, 0, 11);
        break;
    case Tool::pause:
        if (active) {
            ui.polygon({{pt(-6, -9), pt(9, 0), pt(9, 0), pt(-6, 9)}}, ink, ink);
        } else {
            ui.fill({p.x - 7, p.y - 8, 5, 16}, ink);
            ui.fill({p.x + 2, p.y - 8, 5, 16}, ink);
        }
        break;
    case Tool::reset:
        arc(ui, p, 8, -2.8f, 2.38f, 2, ink);
        line(-8, -9, -8, -2);
        line(-9, -2, -2, -2);
        break;
    case Tool::hud:
        for (const float a : {-1.f, 1.f}) {
            for (const float b : {-1.f, 1.f}) {
                line(10 * a, 3 * b, 10 * a, 8 * b);
                line(10 * a, 7 * b, 5 * a, 7 * b);
            }
        }
        if (active) {
            diamond(ui, p, 4, ink);
        }
        break;
    }
}

void tools(Ui& ui, Rect safe, const Model& m, bool compact) {
    const float h = compact ? 40.f : 44.f;
    float edge = safe.right() - (compact ? 8.f : 28.f);
    const auto button = [&](const char* id, const char* description, Tool tool, bool active,
                            const char* text, float width) {
        const Rect r{edge - width, safe.y + (compact ? 11.f : 27.f), width, h};
        edge -= width + (compact ? 4.f : 9.f);
        const auto state = ui.control(id, description, r,
                                      tool == Tool::reset ? Role::button : Role::toggle, true, active);
        if (m.hidden && !state.hot && !state.focused) {
            icon(ui, tool, r.center(), active, rgb(0xfff4c0, 96));
            return;
        }
        const auto rim = state.focused || state.hot || active ? gold : rgb(0x778ca5, 201);
        bevel(ui, r, 6, rim);
        bevel(ui, r.inset(1.3f), 5, rgb(state.pressed ? 0x0d182a : active ? 0x303245 : 0x09162f, 247));
        icon(ui, tool, {r.x + h * .5f, r.center().y}, active, active ? gold : cream);
        if (text) {
            label(ui, atlas::body, text, {r.x + h - 2, r.y, r.w - h + 2, h},
                  {18, active ? gold : white_ink});
        }
    };
    button("hud", m.hidden ? "Show controls" : "Hide controls", Tool::hud, m.hidden, nullptr, h);
    if (m.hidden) {
        return;
    }
    button("reset", "Reset the scene", Tool::reset, false, nullptr, h);
    button("pause", m.paused ? "Resume animation" : "Pause animation", Tool::pause, m.paused,
           compact    ? nullptr
           : m.paused ? "Play"
                      : "Pause",
           compact ? h : 103);
    button("compare", m.compare ? "Restore shaders" : "Show original art", Tool::compare, m.compare,
           compact     ? nullptr
           : m.compare ? "Shaders"
                       : "Original",
           compact ? h : 119);
}

struct Setting {
    const char* id;
    const char* caption;
    const char* value;
    const char* description;
    uint16_t page;
    uint32_t hue;
    bool active;
};
Rect setting(Ui& ui, Rect r, const Setting& s, size_t index, bool cramped) {
    const bool toggle = index < 2;
    const auto state =
        ui.control(s.id, s.description, r, toggle ? Role::toggle : Role::button, true, s.active);
    const bool over = state.hot || state.focused;
    const auto c = r.center();
    if (over || state.pressed) {
        bevel(ui, r.inset(2), 6, rgb(state.pressed ? 0x22394b : 0x21334d, 232));
        if (state.focused) {
            ui.stroke(r.inset(3), 2, gold);
        }
    }
    const auto edge = cramped ? 9.f : 14.f;
    const float size = cramped ? 42.f : 54.f;
    const auto x = r.x + edge;
    const Point icon_at{x + size * .5f, c.y + float(state.pressed)};
    const Color ink = s.active ? rgb(s.hue) : rgb(0x8496b2);
    ui.image(centered(icon_at, size * 1.6f, size * 1.6f), halo, rgb(s.hue, s.active ? 53 : 12));
    const float left = x + size + (cramped ? 7.f : 12.f);
    const float width = r.right() - left - (cramped ? 19.f : 25.f);
    const float value_size = cramped && width < 110 ? 16.f : cramped ? 18.f : 23.f;
    label(ui, atlas::body, s.caption, {left, c.y - 24, width + 4, 19},
          {cramped ? 12.f : 13.f, over ? gold : rgb(0xaac2dc), Align::start, cramped ? 1.f : 1.6f});
    label(ui, atlas::body, s.value, {left, c.y - 6, width + 3, 29},
          {value_size, s.active ? white_ink : rgb(0xb7c5d8)});
    const float arrow = r.right() - (cramped ? 13 : 19);
    if (toggle) {
        const Point spot{arrow - 1, c.y + 1};
        ui.image(centered(spot, 18, 18), halo, rgb(s.hue, s.active ? 114 : 0));
        ui.image(centered(spot, 8, 8), s.active ? disc : ring, ink);
    } else {
        ui.line({arrow - 3, c.y - 5}, {arrow + 2, c.y}, 1.8f, gold);
        ui.line({arrow + 2, c.y}, {arrow - 3, c.y + 5}, 1.8f, gold);
    }
    return centered(icon_at, size, size);
}

void controls(Ui& ui, Rect safe, const Model& m) {
    const bool wrap = safe.w < 810;
    const bool cramped = wrap || safe.w < 1000;
    const Rect dock = control_dock(safe);
    const float row = (dock.h - 8) / (wrap ? 2.f : 1.f);
    const float width = dock.w;
    const float top = dock.y;
    const auto hint = m.compare              ? "Original artwork  •  Shaders off"
                      : m.paused             ? "Paused  •  Press play to resume"
                      : !m.light && !m.water ? "Tap to wake the lake"
                      : !m.water             ? "Drag to move the light"
                      : !m.light             ? "Tap to send a ripple"
                      : wrap                 ? "Tap or drag to cast a light"
                                             : "Tap to send a ripple   •   Drag to move the light";
    const float text_size = wrap ? 16.f : 18.f;
    const float hint_width = measure(atlas::body, hint, {text_size, cream}).width;
    const auto y = top - (wrap ? 22 : 26);
    words(ui, atlas::body, hint, {safe.x, y - 15, safe.w, 30}, {text_size, cream, Align::center});
    for (float side : {-1.f, 1.f}) {
        const float x = safe.center().x + side * (hint_width * .5f + 19);
        diamond(ui, {x, y}, 3.5f, gold);
        ui.line({x + side * 7, y}, {x + side * (wrap ? 23 : 46), y}, 1, rgb(0xf5c878, 148));
    }
    bevel(ui, dock.shifted(0, 4), 12, rgb(0x030817, 202), 4);
    bevel(ui, dock, 12, rgb(0xb58d50), 1.5f);
    bevel(ui, dock.inset(1.5f), 11, rgb(0x091327, 255), 2.5f);
    bevel(ui, dock.inset(4), 8, rgb(0x35415a), 1);
    bevel(ui, dock.inset(5), 7, rgb(0x0c1a30));
    constexpr const char* names[]{"Moonfrost", "Veilfox", "Elder dragon"};
    constexpr const char* auras[]{"Frost", "Ember", "Phase", "Off"};
    constexpr uint16_t icons[]{14, 15, 16, 14};
    constexpr uint32_t colors[]{0x5bddff, 0xff8532, 0xb767ff, 0x64809b};
    const bool lit = m.light && !m.compare, wet = m.water && !m.compare;
    const Setting settings[]{
        {"lighting", "LIGHTING", lit ? "Dynamic" : "Off", "Toggle dynamic lighting", 12, 0xffbe44, lit},
        {"water", "WATER", wet ? "Ripples" : "Still", "Toggle water and reflections", 13, 0x56cdff,
         wet},
        {"aura", "SPRITE FX", m.compare ? "Off" : auras[m.aura], "Cycle sprite effect", icons[m.aura],
         colors[m.aura], m.aura != 3 && !m.compare},
        {"companion", "COMPANION", names[m.companion], "Change companion", uint16_t(9 + m.companion),
         0xac99ff, true},
    };
    const size_t columns = wrap ? 2u : 4u;
    const float step = (width - 12) / float(columns);
    if (wrap) {
        ui.fill({dock.x + 14, dock.center().y, width - 28, 1}, rgb(0x37455a));
    }
    std::array<Rect, std::size(settings)> images{};
    for (size_t i = 0; i < std::size(settings); ++i) {
        const Rect r{dock.x + 6 + step * float(i % columns), dock.y + 4 + row * float(i / columns),
                     step, row};
        if (i % columns) {
            ui.fill({r.x, r.y + 11, 1, r.h - 22}, rgb(0x38485e));
            diamond(ui, {r.x + .5f, r.center().y}, 2.5f, rgb(0xa49169));
        }
        images[i] = setting(ui, r, settings[i], i, cramped);
    }
    // Each icon has its own space and page. Finish the shared atlas first.
    for (size_t i = 0; i < std::size(settings); ++i) {
        const auto& s = settings[i];
        ui.image(images[i], {s.page}, s.active ? Color{} : rgb(0x7790ad, 155));
    }
}
} // namespace

Rect control_dock(Rect safe) {
    const bool wrap = safe.w < 810;
    const float row = wrap ? 65.f : safe.h > 580 ? 84.f : 68.f;
    const float width = std::min(1016.f, safe.w - (wrap ? 22.f : 56.f));
    const float bottom = safe.bottom() - (wrap || safe.h < 580 ? 14.f : 28.f);
    const float h = row * (wrap ? 2.f : 1.f) + 8;
    return {safe.center().x - width * .5f, bottom - h, width, h};
}

void hud(Ui& ui, Viewport v, const Model& m) {
    const bool compact = v.safe.w < 820 || v.safe.h < 540;
    if (!m.hidden) {
        const float top = compact ? 85.f : 130.f;
        ui.gradient({v.screen.x, v.screen.y, v.screen.w, top}, rgb(0x02071a, 155), rgb(0x02071a, 0));
        const float band = v.safe.w < 810 ? 248.f : 201.f;
        ui.gradient({0, v.screen.h - band, v.screen.w, band}, rgb(0x040a1c, 0), rgb(0x04091a, 242));
        brand(ui, v.safe, compact);
    }
    tools(ui, v.safe, m, compact);
    if (!m.hidden) {
        controls(ui, v.safe, m);
    }
}
} // namespace project
