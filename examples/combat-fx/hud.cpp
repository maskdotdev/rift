#include "paint.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace project::paint {
namespace {
constexpr Color amber = rgb(0xffc771), paper = rgb(0xffefd4), ink = rgb(0x0c0a1a);
constexpr Color dim = rgb(0xbcb4c5), brass = rgb(0x987052);
constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-/+:#";
inline constexpr auto glyphs = [] {
    std::array<int, 128> a{};
    a.fill(-1);
    for (int i = 0; i < int(alphabet.size()); ++i) {
        a[uint8_t(alphabet[size_t(i)])] = i;
    }
    return a;
}();
void text(Ui& ui, Point p, std::string_view label, float z, Color c) {
    float x = std::round(p.x - (6 * float(label.size()) - 1) * z * .5f);
    const float y = std::round(p.y - 3.5f * z);
    for (char ch : label) {
        const int i = uint8_t(ch) < 128 ? glyphs[uint8_t(ch)] : -1;
        if (i >= 0) {
            ui.image({x, y, 5 * z, 7 * z}, tile(578 + i % 21 * 9, 2 + i / 21 * 10, 5, 7), c);
        }
        x += 6 * z;
    }
}
void diamond(Ui& ui, Point p, int r, Color c) {
    for (int j = -r; j <= r; ++j) {
        const auto half = r - std::abs(j);
        ui.fill({p.x - float(half), p.y + float(j), float(2 * half + 1), 1}, c);
    }
}
void brackets(Ui& ui, Rect r, float length, float thick, Color c) {
    for (int dir : {0, 1}) {
        for (int row : {0, 1}) {
            const float x = dir ? r.right() - thick : r.x, y = row ? r.bottom() - thick : r.y;
            ui.fill({dir ? r.right() - length : x, y, length, thick}, c);
            ui.fill({x, row ? r.bottom() - length : y, thick, length}, c);
        }
    }
}
void heading(Ui& ui, const Model& m, Counts counts, uint32_t fps, Viewport v, Layout l) {
    const auto a = v.safe;
    const bool slim = l.small || l.tall;
    const float z = l.tall ? 2 : slim ? 2.2f : 3.25f;
    const float x = a.x + l.margin, y = a.y + (l.tall ? 33 : slim ? 28 : 47);
    const Rect logo{x, y - z * 9, z * 18, z * 18};
    const auto label = tile(578, 23, 65, 11);
    const Rect title{logo.right() + 3 * z, y - z * 8.5f, 65 * z, 11 * z};
    ui.gradient({v.screen.x, v.screen.y, v.screen.w, y - v.screen.y + 66}, rgb(0x0b091a, 167),
                rgb(0x0b091a, 0));
    ui.image(logo, tile(582, 38, 33, 33));
    ui.image(title.shifted(0, z), label, ink);
    ui.image(title, label);
    text(ui, {title.center().x, y + 6.5f * z}, "RIFT / COMBAT FX", z * .57f, rgb(0xf7c38e));
    const float size = slim ? 40 : 52;
    const Rect hide{a.right() - l.margin - size, y - size / 2, size, size};
    auto state = ui.control("view.toggle", "Hide controls", hide);
    if (state.hot || state.focused) {
        brackets(ui, hide, 8, 2, amber);
    }
    brackets(ui, hide.inset(slim ? 10.f : 13.f), slim ? 7 : 10, slim ? 2 : 3,
             state.hot ? amber : paper);
    const float gap = slim ? 6 : 13;
    const float font = slim ? 1.55f : 2.f;
    char buffer[30];
    auto end = std::to_chars(buffer, buffer + sizeof buffer, fps ? fps : counts.marks).ptr;
    end = std::ranges::copy(fps ? std::string_view(" FPS") : std::string_view(" MARKS"), end).out;
    const std::string_view stat(buffer, size_t(end - buffer));
    const float w = font * float(6 * stat.size() - 1);
    const Point pos{hide.x - gap - w / 2, y};
    text(ui, pos, stat, font, paper);
    if (!l.tall) {
        for (int i = 0; i < 4; ++i) {
            const float h = float(i + 1) * 2 * font;
            ui.fill({pos.x - w / 2 - (16 - 3 * float(i)) * font, y + 4 * font - h, 2 * font, h},
                    i == 3 ? paper : amber);
        }
    }
    // A stable hit area even as the FPS or mark count changes width.
    const float span = l.tall ? 44 : slim ? 122 : 162;
    const Rect color{hide.x - (l.tall ? 104 : slim ? 131 : 172) - span, y - size / 2, span, size};
    const auto swatch = ui.control("palette.next", "Cycle effect colors", color);
    const auto accent = m.colors();
    const int r = slim ? 4 : 5;
    const float offset = slim ? 8 : 11;
    const float px = l.tall ? color.center().x : color.x + 2 * offset;
    diamond(ui, {px - offset, y + 1}, r, m.palette ? rgb(accent.shade) : rgb(0xff594a));
    diamond(ui, {px, y - offset * .55f}, r + 1, m.palette ? rgb(accent.bright) : rgb(0xffc553));
    diamond(ui, {px + offset, y + 1}, r, m.palette ? rgb(accent.pale) : rgb(0x61dfdd));
    if (!l.tall) {
        text(ui, {color.center().x + offset * 2, y}, palette_names[m.palette], font,
             m.palette ? rgb(accent.pale) : paper);
    }
    if (swatch.hot || swatch.focused) {
        brackets(ui, color.inset(2), 7, 2, amber);
    }
    if (m.load) {
        const std::string_view line = m.load == 1 ? "16 FULL" : "64 COMPACT";
        text(ui, {a.center().x, l.tall ? y + 34 : y}, line, font, amber);
    }
}
void slots(Ui& ui, const Model& m, Rect area, bool tall, bool slim) {
    const float step = area.w / 7.f;
    const float icon = tall ? std::min(step - 9, 60.f) : slim ? 54 : 78;
    const float font = slim ? 1.49f : 2;
    const auto selected = m.colors();
    if (tall) {
        const Point name{area.center().x, area.y - 18};
        text(ui, name, moves[m.selected].title, 2, rgb(selected.pale));
        for (int d : {-1, 1}) {
            const float sign = float(d);
            ui.fill({name.x + (d < 0 ? -132 : 70), name.y, 62, 1}, brass);
            diamond(ui, {name.x + sign * 62, name.y}, 3, amber);
        }
    }
    for (int i = 0; i < 7; ++i) {
        const auto& move = moves[i];
        bool on = uint32_t(i) == m.selected;
        const Rect r{area.x + float(i) * step + 1, area.y, step - 2, area.h};
        const auto state = ui.control(move.id, move.title, r, Role::tab, true, on);
        const auto p = on ? selected : combat::natural(move.kind);
        const float x = std::round(r.center().x);
        const float y = std::round(r.center().y - (tall   ? 0
                                                   : slim ? 9
                                                          : 15)) +
                        (state.pressed ? 2.f : 0);
        const float k = icon + (on ? 4.f : 0);
        Rect face = centered({x, y}, k, k);
        const float border = slim ? 3 : 5;
        const Rect rim = centered({x, y}, k + border * 2, k + border * 2);
        if (on || state.hot) {
            ui.image(centered({x, y}, k * 2.2f, k * 2.2f), glow, rgb(p.mid, 171));
            brackets(ui, rim, slim ? 9 : 15, slim ? 2 : 3, on ? amber : paper);
        }
        if (state.focused) {
            brackets(ui, rim, slim ? 8 : 13, 2, paper);
        }
        ui.image(face.shifted(0, 3), tile(580 + i % 4 * 46, 82 + i / 4 * 43, 37, 37), ink);
        ui.image(face, tile(580 + i % 4 * 46, 82 + i / 4 * 43, 37, 37),
                 on || state.hot ? paper : rgb(0xe1dbee));
        if (!tall) {
            text(ui, {x, r.bottom() - (slim ? 7.f : 12.f)}, move.title, font,
                 on          ? rgb(p.pale)
                 : state.hot ? paper
                             : dim);
            if (on) {
                diamond(ui, {x, rim.y}, slim ? 4 : 5, ink);
                diamond(ui, {x, rim.y}, slim ? 3 : 4, amber);
                diamond(ui, {x, rim.y}, 1, paper);
            }
        }
    }
}
void strip(Ui& ui, const Model& m, Rect bar, bool tall, bool slim) {
    struct Key {
        const char* id;
        const char* hint;
        const char* caption;
        bool on = false;
        bool toggle = false;
    };
    constexpr const char* groups[]{"1 FX", "16 FX", "64 FX"};
    const Key buttons[]{
        {"time.pause", m.paused ? "Resume" : "Pause", m.paused ? "PLAY" : "PAUSE", m.paused, true},
        {"time.step", "Pause and advance 16 milliseconds", "STEP"},
        {"time.contact", "Pause on first contact", "CONTACT"},
        {"time.slow", "Quarter speed", "1/4 X", m.slow, true},
        {"tour.toggle", "Cycle through all effects", "AUTO", m.tour, true},
        {"view.mirror", "Mirror the duel", "FLIP", m.mirror, true},
        {"load.next", "Cycle 1, 16 or 64 simultaneous effects", groups[m.load], m.load != 0, true},
    };
    const float z = tall ? 1.83f : slim ? 1.55f : 2;
    const float h = tall ? bar.h / 2 : bar.h;
    for (int i = 0; i < 7; ++i) {
        const bool second = tall && i >= 4;
        const float w = bar.w / (tall ? (second ? 3 : 4) : 7);
        const Rect r{bar.x + w * float(second ? i - 4 : i) + 1, bar.y + (second ? h : 0), w - 2, h};
        const auto k = buttons[i];
        const auto state =
            ui.control(k.id, k.hint, r, k.toggle ? Role::toggle : Role::button, true, k.on);
        const auto p = r.center();
        const auto c = k.on ? amber : state.hot || state.focused ? paper : dim;
        if (state.hot || state.focused) {
            brackets(ui, r.inset(3), 6, 2, amber);
        }
        if (i != 0 && !(second && i == 4)) {
            ui.fill({r.x, p.y - 6, 1, 12}, rgb(0x554050));
        }
        const float shift = i <= 1 ? 6 * z : 0;
        text(ui, {p.x + shift, p.y + (state.pressed ? 2 : 0)}, k.caption, z, c);
        if (i <= 1) {
            const float x = p.x - 18 * z;
            if (i == 0 && !m.paused) {
                ui.fill({x, p.y - 3.5f * z, 2 * z, 7 * z}, c);
                ui.fill({x + 4 * z, p.y - 3.5f * z, 2 * z, 7 * z}, c);
            } else {
                for (int j = 0; j < 5; ++j) {
                    const float half = z * (4 - .8f * float(j));
                    ui.fill({x + float(j) * z, p.y - half, z, 2 * half}, c);
                }
                if (i == 1) {
                    ui.fill({x + 6 * z, p.y - 3.5f * z, 1.5f * z, 7 * z}, c);
                }
            }
        } else if (k.on) {
            diamond(ui, {p.x - 22 * z, p.y}, 2, amber);
        }
    }
}
} // namespace
void hud(Ui& ui, const Model& m, Counts counts, uint32_t fps, Viewport v, Layout l) {
    const auto a = v.safe;
    if (m.cinema) {
        ui.control("view.toggle", "Show controls", a);
        return;
    }
    const auto tap = ui.control("duel.replay", "Replay this effect", l.arena, Role::target);
    if (tap.focused) {
        brackets(ui, l.arena, 12, 2, amber);
    }
    heading(ui, m, counts, fps, v, l);
    const auto b = a.bottom() - (l.tall ? 15 : l.small ? 6 : 12);
    const float controls_h = l.tall ? 102 : l.small ? 37 : 51;
    const float w = std::min(a.w - 2 * l.margin, l.tall ? 520.f : l.small ? 711.f : 966.f);
    const Rect bar{a.center().x - w / 2, b - controls_h, w, controls_h};
    const float h = l.tall ? 64 : l.small ? 74 : 117;
    const float row_w = std::min(w, l.tall ? w : l.small ? 638.f : 850.f);
    const Rect row{a.center().x - row_w / 2, bar.y - h - (l.tall ? 11 : l.small ? 5 : 11), row_w, h};
    const float y = row.y - (l.tall ? 49 : l.small ? 21 : 45);
    ui.gradient({v.screen.x, y, v.screen.w, v.screen.bottom() - y}, rgb(0x0a081b, 0),
                rgb(0x080717, 247));
    slots(ui, m, row, l.tall, l.small);
    ui.fill({bar.x, bar.y, w, 1}, rgb(0x543f49));
    const auto progress = w * float(m.time_ms) / cycle_ms;
    if (progress > 0) {
        ui.fill({bar.x, bar.y, progress, 1}, rgb(0xd59359));
    }
    diamond(ui, {bar.x + progress, bar.y}, 2, amber);
    strip(ui, m, bar, l.tall, l.small);
}
} // namespace project::paint
