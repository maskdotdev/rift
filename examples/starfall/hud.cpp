#include "paint.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace project::paint {
namespace {
constexpr Color amber = rgb(0xffcd73), paper = rgb(0xffefd4), ink = rgb(0x0c0a1a);
constexpr Color dim = rgb(0xc3c6e0);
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
        if (ch >= 'a' && ch <= 'z') {
            ch = char(ch - 'a' + 'A');
        }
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
void strip(Ui& ui, const Model& m, Rect bar, bool tall, bool slim) {
    struct Key {
        const char* id;
        const char* hint;
        const char* caption;
        bool on = false;
        bool toggle = false;
    };
    constexpr const char* groups[]{"1 FX", "6 FX", "64 FX"};
    const Key buttons[]{
        {"time.pause", m.paused ? "Resume" : "Pause", m.paused ? "PLAY" : "PAUSE", m.paused, true},
        {"time.step", "Pause and advance 16 milliseconds", "STEP"},
        {"time.peak", "Hold a signature frame", "PEAK"},
        {"time.slow", "Quarter speed", "1/4 X", m.slow, true},
        {"tour.toggle", "Tour all fifty effects", "AUTO", m.tour, true},
        {"view.mirror", "Mirror the effect", "FLIP", m.mirror, true},
        {"load.next", "Cycle 1, 6 or 64 simultaneous effects", groups[m.load], m.load != 0, true},
    };
    const float z = tall ? 1.74f : slim ? 1.55f : 2;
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
            ui.fill({r.x, p.y - 6, 1, 12}, rgb(0x434059));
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
namespace {
void heading(Ui& ui, const Model& m, Counts counts, uint32_t fps, Viewport v, Layout l) {
    const auto a = v.safe;
    const bool tiny = l.tall || l.small;
    const float z = tiny ? 2 : 3;
    const float x = a.x + l.margin, y = a.y + (tiny ? 29 : 43);
    ui.gradient({v.screen.x, v.screen.y, v.screen.w, y + 62 - v.screen.y}, rgb(0x080c21, 195),
                rgb(0x080c21, 0));
    ui.image({x, y - z * 10, z * 22, z * 22}, tile(84, 479, 22, 22));
    ui.image({x + z * 25, y - z * 8, z * 70, z * 12}, tile(4, 484, 70, 12));
    text(ui, {x + z * 60, y + z * 7}, "RIFT / FX LIBRARY", z * .56f, rgb(0xf8d39e));
    const float size = tiny ? 41 : 48;
    const Rect hide{a.right() - l.margin - size, y - size / 2, size, size};
    auto state = ui.control("view.toggle", "Hide controls", hide);
    brackets(ui, hide.inset(tiny ? 10 : 12), tiny ? 7 : 9, tiny ? 2 : 3, state.hot ? amber : paper);
    if (state.focused) {
        brackets(ui, hide, 8, 2, amber);
    }
    char stat[32];
    const auto end = std::to_chars(stat, stat + sizeof stat, fps ? fps : counts.marks).ptr;
    const auto last =
        std::ranges::copy(fps ? std::string_view(" FPS") : std::string_view(" MARKS"), end).out;
    const float font = tiny ? 1.6f : 2.f;
    text(ui, {hide.x - (tiny ? 58 : 94), y}, {stat, size_t(last - stat)}, font, paper);
    const float span = tiny ? 115 : 164;
    const float w = l.tall ? (a.w - l.margin * 2) / 3 : span;
    const float start = l.tall ? x : hide.x - (tiny ? 116 : 178) - 3 * w;
    for (int i = 0; i < 3; ++i) {
        const float center = l.tall ? a.y + 76 : y;
        const Rect r{start + w * float(i) + 1, center - size / 2, w - 2, size};
        const char* ids[]{"surface.next", "palette.next", "intensity.next"};
        const char* labels[]{"Change ground material", "Change colors", "Cycle effect strength"};
        const char* powers[]{"Full", "Medium", "Low"};
        const char* names[]{surface_names[m.surface], palette_names[m.palette], powers[m.intensity]};
        const auto st = ui.control(ids[i], labels[i], r);
        const float u = r.center().x - 26 * font;
        if (i == 0) {
            constexpr uint32_t inks[]{0x67e2ff, 0xc3b8af, 0x7bd074, 0xd6feff};
            for (int j = 0; j < 3; ++j) {
                ui.fill({u + float(j % 2) * 3, center - 5 + 4 * float(j), font * 8, 2},
                        rgb(inks[m.surface]));
            }
        } else if (i == 1) {
            const auto p = m.colors();
            diamond(ui, {u, center + 2}, 4, m.palette ? rgb(p.shade) : rgb(0xff756f));
            diamond(ui, {u + 6, center - 4}, 4, m.palette ? rgb(p.bright) : amber);
            diamond(ui, {u + 12, center + 2}, 4, m.palette ? rgb(p.core) : rgb(0x58e3d8));
        } else {
            for (int j = 0; j < 3; ++j) {
                const float h = 5 + 5 * float(j);
                ui.fill({u + 5 * float(j), center + 7 - h, 3, h},
                        j < 3 - int(m.intensity) ? amber : rgb(0x615c72));
            }
        }
        text(ui, {r.center().x + 11, center}, names[i], font, st.hot ? amber : paper);
        if (st.focused || st.hot) {
            brackets(ui, r.inset(2), 6, 2, amber);
        }
    }
}
void packs(Ui& ui, const Model& m, Rect bar, Layout l) {
    const int cols = l.tall ? 3 : 6;
    const float w = bar.w / float(cols), h = l.tall ? bar.h / 2 : bar.h;
    for (int i = 0; i < 6; ++i) {
        const Rect r{bar.x + float(i % cols) * w + 1, bar.y + float(i / cols) * h, w - 2, h};
        const auto& tab = tabs[i];
        const bool active = m.pack() == Pack(i);
        const auto st = ui.control(tab.id, tab.title, r, Role::tab, true, active);
        const auto ink_color = active ? amber : st.hot ? paper : dim;
        const float scale = l.tall ? 1.55f : l.small ? 1.56f : 2.f;
        if (active) {
            ui.gradient(r, rgb(0xffc971, 0), rgb(0xf4a454, 35));
            ui.fill({r.x + 13, r.bottom() - 2, r.w - 26, 2}, amber);
            diamond(ui, {r.center().x, r.bottom() - 2}, 3, amber);
        }
        text(ui, {r.center().x, r.center().y - 1}, tab.title, scale, ink_color);
        if (st.focused) {
            brackets(ui, r.inset(3), 5, 2, paper);
        }
    }
}
void skills(Ui& ui, const Model& m, Rect area, Layout l) {
    const int count = int(m.tab().count);
    const int cols = l.tall ? (count + 1) / 2 : count;
    const float step = area.w / float(cols), h = l.tall ? area.h / 2 : area.h;
    const float size = l.tall ? 50 : l.small ? 44 : 68;
    for (int i = 0; i < count; ++i) {
        const int index = int(m.tab().first) + i;
        const auto& e = lib::catalog[size_t(index)];
        const bool on = uint32_t(index) == m.selected;
        const float offset = i < cols ? 0.f : .5f;
        const Rect r{area.x + step * (float(i % cols) + offset) + 1, area.y + h * float(i / cols),
                     step - 2, h};
        const auto st = ui.control(moves[index].id, e.name, r, Role::item, true, on);
        const auto p = on ? m.colors() : e.palette;
        const float x = std::round(r.center().x);
        const float y = std::round(r.center().y - (l.tall    ? 0
                                                   : l.small ? 8
                                                             : 13)) +
                        (st.pressed ? 2 : 0);
        const float k = size + (on ? 4.f : 0.f);
        const Rect face{x - k / 2, y - k / 2, k, k};
        const Rect corners = face.inset(on ? -4.f : -2.f);
        if (on || st.hot) {
            const float d = 2.1f * k;
            ui.image({x - d / 2, y - d / 2, d, d}, glow, rgb(p.mid, on ? 151 : 89));
            brackets(ui, corners, l.small ? 7 : 11, l.small ? 2 : 3, on ? amber : paper);
        }
        if (st.focused) {
            brackets(ui, corners, 8, 2, paper);
        }
        ui.image(face.shifted(0, 3), emblem(index), ink);
        ui.image(face, emblem(index), on || st.hot ? rgb(0xffffff) : rgb(0xe2e5ff));
        if (!l.tall) {
            const float f = l.small ? 1.35f : 2.f;
            text(ui, {x, r.bottom() - (l.small ? 8 : 12)}, e.name,
                 std::min(f, (step - 5) / (float(e.name.size()) * 6)),
                 on       ? rgb(p.pale)
                 : st.hot ? paper
                          : dim);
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
    const auto tap = ui.control("stage.replay", "Replay this effect", l.arena, Role::target);
    if (tap.focused) {
        brackets(ui, l.arena, 11, 2, amber);
    }
    heading(ui, m, counts, fps, v, l);
    const float w = std::min(a.w - 2 * l.margin, l.tall ? 520.f : l.small ? 804.f : 1116.f);
    const float row_h = l.tall ? 75 : l.small ? 31 : 46;
    const float y = l.arena.bottom();
    const Rect row{a.center().x - w / 2, y, w, row_h};
    ui.gradient({v.screen.x, y - (l.small ? 38.f : 58.f), v.screen.w, l.small ? 42.f : 65.f},
                rgb(0x080c20, 0), rgb(0x080c20, 246));
    const float bottom = y + (l.small ? 4.f : 7.f);
    ui.gradient({v.screen.x, bottom, v.screen.w, v.screen.bottom() - bottom}, rgb(0x080c20, 248),
                rgb(0x070919, 255));
    packs(ui, m, row, l);
    const float gap = l.tall ? 28 : l.small ? 4 : 9;
    if (l.tall) {
        text(ui, {a.center().x, row.bottom() + 16}, m.entry().name, 1.9f, rgb(m.colors().pale));
    }
    const float sw = std::min(w, l.tall ? w : float(m.tab().count) * (l.small ? 91 : 125));
    const Rect slots{a.center().x - sw / 2, row.bottom() + gap, sw,
                     l.tall    ? 132.f
                     : l.small ? 72.f
                               : 111.f};
    skills(ui, m, slots, l);
    const float height = l.tall ? 96 : l.small ? 37 : 51;
    const float bw = std::min(w, l.small ? 713.f : 1007.f);
    const Rect bar{a.center().x - bw / 2, a.bottom() - height - (l.small ? 2.f : 7.f), bw, height};
    ui.fill({bar.x, bar.y, bw, 1}, rgb(0x4b3f55));
    const float progress = bw * float(m.time_ms) / float(cycle(m.entry()));
    if (progress > 0) {
        ui.fill({bar.x, bar.y, progress, 1}, rgb(0xe4ac67));
    }
    diamond(ui, {bar.x + progress, bar.y}, 2, amber);
    strip(ui, m, bar, l.tall, l.small);
}
} // namespace project::paint
