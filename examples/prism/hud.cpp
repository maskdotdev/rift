#include "atlas.hpp"
#include "project.hpp"
#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;
using namespace ruins::atlas;
namespace {
constexpr Color ivory = rgb(0xfff1d1), gold = rgb(0xffcf79), ice = rgb(0x81f4ff), ink = rgb(0xedf4ff),
                muted = rgb(0xacc2df), focus = rgb(0xffed92);
constexpr Image cut = tile(1536, 448, 64);

void panel(Ui& ui, Rect r, Color c) {
    constexpr float w = 12.f / 2048, h = 12.f / 512;
    ui.nine_slice(r, cut, {9, 9, 9, 9}, {w, h, w, h}, c);
}
void frame(Ui& ui, Rect r, Color line, Color fill) {
    panel(ui, r, line);
    panel(ui, r.inset(1.5f), fill);
}
void gem(Ui& ui, Point at, float w, float h, Color c) {
    ui.polygon({{{at.x - w, at.y}, {at.x, at.y - h}, {at.x + w, at.y}, {at.x, at.y + h}}}, c, c);
}
void words(Ui& ui, const Font& font, std::string_view text, Rect r, Type type) {
    label(ui, font, text, r.shifted(0, 2), {type.size, rgb(0x020714, 200), type.align, type.tracking});
    label(ui, font, text, r, type);
}
void logo(Ui& ui, const Layout& l) {
    const bool mini = l.narrow || l.short_view;
    const auto x = l.field.x + (mini ? 14.f : 30.f), y = l.field.y + (mini ? 12.f : 22.f);
    const float u = mini ? .68f : 1;
    const Point p{x + 22 * u, y + 29 * u};
    gem(ui, p, 22 * u, 29 * u, gold);
    gem(ui, p, 19 * u, 25 * u, rgb(0x0d233f));
    gem(ui, p, 12 * u, 20 * u, ice);
    ui.polygon({{{p.x, p.y - 20 * u}, {p.x + 12 * u, p.y}, {p.x, p.y + 20 * u}, {p.x + 4 * u, p.y}}},
               rgb(0xf4ffff), rgb(0x4261b6));
    gem(ui, {p.x - 4 * u, p.y - 5 * u}, 3 * u, 7 * u, ivory);
    const auto left = x + 58 * u;
    words(ui, body, l.narrow ? "RIFT" : "RIFT    /    SHADER LIBRARY", {left + 1, y, 224, 16 * u},
          {mini ? 11.f : 13.f, gold, Align::start, 1.75f * u});
    words(ui, title, "Prism", {left, y + 13 * u, 170, 51 * u}, {mini ? 31.f : 47.f, ivory});
}

enum class Tool { light, wave, compare, pause };
void symbol(Ui& ui, Tool tool, Point p, Color color, bool selected) {
    const auto at = [&](float x, float y) { return Point{p.x + x, p.y + y}; };
    switch (tool) {
    case Tool::light:
        ui.image(centered(p, 11, 11), disc, color);
        for (int i = 0; i < 8; ++i) {
            const float a = .78539816f * float(i);
            const float x = std::cos(a), y = std::sin(a);
            ui.line(at(7 * x, 7 * y), at(11 * x, 11 * y), 1.7f, color);
        }
        break;
    case Tool::wave:
        for (int k = -1; k <= 1; ++k) {
            const float y = 5.5f * float(k);
            for (int i = 0; i < 4; ++i) {
                const auto x = 5.f * float(i) - 10;
                const float h = i % 2 ? 1.6f : -1.6f;
                ui.line(at(x, y + h), at(x + 5, y - h), 1.8f, color);
            }
        }
        break;
    case Tool::compare:
        ui.stroke(centered(p, 20, 14), 1.6f, color);
        ui.fill({p.x - 9, p.y - 6, 7, 12}, color);
        ui.line(at(0, -10), at(0, 10), 1.6f, color);
        break;
    case Tool::pause:
        if (selected) {
            ui.polygon({{at(-6, -9), at(8, 0), at(8, 0), at(-6, 9)}}, color, color);
        } else {
            ui.fill({p.x - 7, p.y - 8, 5, 16}, color);
            ui.fill({p.x + 2, p.y - 8, 5, 16}, color);
        }
        break;
    }
}

void tools(Ui& ui, const Layout& l, const Model& m) {
    const bool mini = l.narrow || l.short_view;
    const bool icons = l.field.w < 1040;
    float right = l.field.right() - (mini ? 10.f : 29.f);
    const float gap = icons ? 5.f : 9.f;
    const auto draw = [&](Tool tool, const char* id, const char* purpose, const char* name,
                          bool selected, float width) {
        const float w = icons ? 44 : width;
        right -= w;
        const Rect r{right, l.field.y + (mini ? 11.f : 28.f), w, 44};
        const auto s = ui.control(id, purpose, r, Role::toggle, true, selected);
        const auto color = selected ? (tool == Tool::compare || tool == Tool::pause ? gold : ice) : ink;
        frame(ui, r,
              s.focused  ? focus
              : s.hot    ? gold
              : selected ? rgb(0x508eab)
                         : rgb(0x506077),
              s.pressed  ? rgb(0x283d56)
              : selected ? rgb(0x122c42)
                         : rgb(0x091529));
        auto p = r.center();
        p.y += float(s.pressed);
        if (!icons) {
            p.x = r.x + 23;
            label(ui, body, name, {r.x + 40, r.y, w - 48, r.h}, {18, color});
        }
        symbol(ui, tool, p, color, selected);
        right -= gap;
    };
    draw(Tool::pause, "pause", m.paused ? "Resume animation" : "Pause animation",
         m.paused ? "Play" : "Pause", m.paused, 102);
    draw(Tool::compare, "compare", m.original ? "Show shader effects" : "Show original artwork",
         m.original ? "Effects" : "Original", m.original, 116);
    draw(Tool::wave, "water", "Toggle water and reflections", "Water", m.water && !m.original, 104);
    draw(Tool::light, "lights", "Toggle dynamic lights", "Lights", m.lights && !m.original, 104);
}

void subjects_bar(Ui& ui, const Layout& l, const Model& m) {
    const auto c = l.center;
    const float spread = std::min(.5f * l.field.w - 36, l.size * .84f);
    for (int dir : {-1, 1}) {
        const Point p{c.x + float(dir) * spread, c.y};
        const auto r = centered(p, 50, 54);
        const auto s =
            ui.control(dir < 0 ? "previous" : "next", dir < 0 ? "Previous sprite" : "Next sprite", r);
        ui.image(centered(p, 47, 47), disc, rgb(0x06142b, s.hot ? 245 : 179));
        ui.image(centered(p, 48, 48), ring, s.focused ? focus : s.hot ? gold : rgb(0xc6e6ff, 177));
        const float d = float(dir), x = p.x + 4 * d + float(s.pressed);
        ui.line({x - 8 * d, p.y - 9}, {x, p.y}, 2.5f, ivory);
        ui.line({x, p.y}, {x - 8 * d, p.y + 9}, 2.5f, ivory);
    }
    const auto bottom = l.field.bottom();
    const auto y = bottom - (l.short_view ? 47.f : 66.f);
    const auto sz = l.short_view ? 24.f : 30.f;
    const auto& subject = subjects[m.subject];
    const Type type{sz, ivory, Align::center};
    const float side = measure(title, subject.name, type).width * .5f + 18;
    for (int i : {-1, 1}) {
        const auto x = c.x + float(i) * side;
        gem(ui, {x, y}, 4, 4, gold);
        ui.line({x + float(i) * 8, y}, {x + float(i) * 34, y}, 1, rgb(0xffd382, 157));
    }
    words(ui, title, subject.name, centered({c.x, y}, 300, 42), type);
    const auto hint = m.original              ? "Original artwork   •   Effects off"
                      : m.paused              ? "Paused   •   Press play to resume"
                      : (m.lights && m.water) ? "Drag the light or tap the water"
                      : m.water               ? "Tap the water to cast a ripple"
                      : m.lights              ? "Drag to move the light"
                                              : "Tap to restore lights and water";
    words(ui, body, hint, centered({c.x, bottom - (l.short_view ? 17.f : 28.f)}, l.field.w - 20, 24),
          {l.short_view ? 15.f : 17.f, rgb(0xd5e7ff), Align::center, .2f});
}

void cards(Ui& ui, const Layout& l, const Model& m, Rect r) {
    const bool compact = l.narrow || l.short_view;
    const float gap = l.narrow ? 7.f : 10.f;
    const size_t cols = l.narrow ? 3 : 6;
    const float w = (r.w - gap * float(cols - 1)) / float(cols);
    const float h = l.narrow ? (r.h - gap) * .5f : r.h;
    for (size_t i = 0; i < std::size(effects); ++i) {
        const Rect box{r.x + (w + gap) * float(i % cols), r.y + (h + gap) * float(i / cols), w, h};
        const auto& effect = effects[i];
        const bool active = size_t(m.effect) == i;
        const auto s = ui.control(effect.id, effect.label, box, Role::tab, true, active);
        const auto rim = s.focused ? focus : active ? gold : s.hot ? muted : rgb(0x283f5b);
        frame(ui, box, rim, active ? rgb(0x23334c) : s.hot ? rgb(0x1c314f) : rgb(0x101f36));
        const auto mid = box.center();
        const auto icon = centered({mid.x, box.y + h * .365f + float(s.pressed)}, h * .58f, h * .58f);
        if (active) {
            ui.image(centered(icon.center(), h * .95f, h * .75f), glow, rgb(0xffbb53, 88));
            gem(ui, {mid.x, box.y}, 4, 4, gold);
        }
        ui.image(icon, item(effect.icon));
        if (!compact) {
            char key[]{char('1' + i), 0};
            label(ui, body, key, {box.x + 9, box.y + 4, 12, 18}, {13, active ? gold : rgb(0x8299b6)});
        }
        label(ui, body, effect.label, centered({mid.x, box.y + h * .80f + float(s.pressed)}, w - 6, 24),
              {compact ? 16.f : 18.f, active ? gold : ink, Align::center});
    }
}

void palette(Ui& ui, const Layout& l, const Model& m, Rect r) {
    const auto c = r.center();
    const float x = l.narrow ? r.right() - 75 : c.x;
    const float y = l.narrow ? c.y : r.y + r.h * .43f;
    for (uint32_t i = 0; i < std::size(colors); ++i) {
        const auto& color = colors[i];
        const bool active = i == m.color;
        const Point at{x + 50 * (float(i) - 1), y};
        const auto s = ui.control(color.id, color.name, centered(at, 48, 46), Role::item, true, active);
        if (active || s.hot || s.focused) {
            ui.image(centered(at, 44, 44), ring, s.focused ? focus : active ? gold : muted);
        }
        ui.image(centered(at, 33, 33), disc, color.light, color.shadow);
        gem(ui, {at.x, at.y + float(s.pressed)}, 6, 10, color.light);
        gem(ui, {at.x - 1, at.y - 3 + float(s.pressed)}, 2, 4, ivory);
    }
    const auto& color = colors[m.color];
    if (l.narrow) {
        label(ui, body, "COLOR", {r.x, c.y - 22, 150, 20}, {12, muted, Align::start, 1.8f});
        label(ui, body, color.name, {r.x, c.y - 4, 150, 26}, {19, color.light});
    } else {
        label(ui, body, color.name, centered({c.x, r.y + r.h * .81f}, 160, 24),
              {l.short_view ? 16.f : 18.f, color.light, Align::center});
    }
}
} // namespace

void hud(Ui& ui, const Layout& l, const Model& m) {
    logo(ui, l);
    tools(ui, l, m);
    subjects_bar(ui, l, m);
    const auto dock = l.dock;
    const auto screen = ui.clip();
    ui.gradient({0, dock.y, screen.w, screen.h - dock.y}, rgb(0x0b192f), rgb(0x050e1c));
    ui.fill({0, dock.y, screen.w, 1}, rgb(0x42516a));
    const float width = std::min(dock.w - (l.narrow ? 24 : 56), 1116.f);
    const auto left = dock.center().x - width * .5f;
    const auto top = dock.y + (l.short_view ? 7.f : 10.f);
    const auto head = l.narrow ? "SPRITE EFFECT" : "SPRITE EFFECTS";
    label(ui, body, head, {left + 2, top, 200, 20}, {13, muted, Align::start, 2.f});
    if (l.narrow) {
        cards(ui, l, m, {left, top + 27, width, 128});
        palette(ui, l, m, {left + 3, dock.bottom() - 59, width - 6, 54});
    } else {
        const auto divide = left + width - 209;
        const float start = top + (l.short_view ? 24.f : 29.f);
        ui.fill({divide, top + 6, 1, dock.h - 2 * (top - dock.y) - 11}, rgb(0x293e5a));
        cards(ui, l, m,
              {left, start, divide - left - 22, dock.bottom() - start - (l.short_view ? 12.f : 23.f)});
        label(ui, body, "COLOR", {divide + 18, top, 191, 20}, {13, muted, Align::center, 2.f});
        palette(ui, l, m,
                {divide + 18, start - 8, 191, dock.bottom() - start - (l.short_view ? 4.f : 15.f)});
    }
}
} // namespace project
