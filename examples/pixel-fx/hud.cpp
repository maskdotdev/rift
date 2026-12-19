#include "paint.hpp"

#include <algorithm>
#include <charconv>

namespace project::paint {
namespace {
constexpr Color ivory = rgb(0xfff1cd), gold = rgb(0xf2ba69), quiet = rgb(0xbab9cf);
constexpr Color edge = rgb(0x5e5067), panel = rgb(0x121329, 239), black = rgb(0x07091a);

// All dynamic labels are small integer fields. Keep formatting bounded
// and independent of the process locale.
void digits3(char* field, uint32_t n) {
    for (int i = 2; i >= 0; --i) {
        field[i] = char('0' + n % 10);
        n /= 10;
    }
}
float width(std::string_view text, float px) {
    return (6 * float(text.size()) - 1) * px;
}
constexpr auto make_font_lut() {
    constexpr std::string_view font = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-/+:#";
    std::array<int8_t, 128> lut{};
    for (auto& v : lut) {
        v = -1;
    }
    for (size_t i = 0; i < font.size(); ++i) {
        lut[size_t(uint8_t(font[i]))] = int8_t(i);
    }
    return lut;
}
inline constexpr auto font_lut = make_font_lut();

void words(Ui& ui, Point center, std::string_view text, float px, Color c) {
    float x = std::round(center.x - width(text, px) * .5f);
    const float y = std::round(center.y - 3.5f * px);
    const float gw = 5.f * px, gh = 7.f * px, adv = 6.f * px;
    for (char letter : text) {
        const uint8_t ch = uint8_t(letter);
        if (ch < 128u) {
            const int8_t i = font_lut[ch];
            if (i >= 0) {
                const auto glyph = sprite(1028 + 22 * (i & 31), 1157 + 27 * (i >> 5), 15, 21);
                ui.image({x, y, gw, gh}, glyph, c);
            }
        }
        x += adv;
    }
}
void diamond(Ui& ui, Point p, int r, Color color) {
    for (int j = -r; j <= r; ++j) {
        const int n = r - std::abs(j);
        ui.fill({p.x - float(n), p.y + float(j), float(2 * n + 1), 1}, color);
    }
}
void plate(Ui& ui, Rect r, Color c) {
    ui.fill(r.inset({4, 0, 4, 0}), c);
    ui.fill({r.x, r.y + 4, 4, r.h - 8}, c);
    ui.fill({r.right() - 4, r.y + 4, 4, r.h - 8}, c);
    for (const float x : {r.x + 2, r.right() - 4}) {
        ui.fill({x, r.y + 2, 2, 2}, c);
        ui.fill({x, r.bottom() - 4, 2, 2}, c);
    }
}
void focus(Ui& ui, bool focused, Rect r) {
    if (focused) {
        for (const float x : {r.x, r.right() - 3}) {
            for (const float y : {r.y, r.bottom() - 3}) {
                ui.fill({x, y, 3, 3}, ivory);
                ui.fill({x == r.x ? x : x - 7, y, 10, 2}, ivory);
                ui.fill({x, y == r.y ? y : y - 7, 2, 10}, ivory);
            }
        }
    }
}
void button(Ui& ui, Rect r, State state, Color line = edge, Color fill = panel) {
    plate(ui, r.shifted(0, 3), black);
    plate(ui, r, state.hot ? gold : line);
    plate(ui, r.inset(2), state.pressed ? rgb(0x5b4350) : state.hot ? rgb(0x302743) : fill);
    ui.fill({r.x + 7, r.y + 3, r.w - 14, 1}, rgb(0xffffff, 25));
    focus(ui, state.focused, r);
}
void title(Ui& ui, float x, float y, float size) {
    const Rect r{x, y, 83 * size, 11 * size};
    const auto wordmark = sprite(1028, 1212, 332, 44);
    ui.image(r.shifted(0, 3), wordmark, black);
    ui.image(r, wordmark);
}

void settings(Ui& ui, const Model& m, Rect bar, bool slim) {
    const float h = bar.h, gap = slim ? 6 : 10, cell = (bar.w - 3 * gap - h) / 3;
    const auto colors = m.colors();
    const Rect a{bar.x, bar.y, cell, h};
    const auto palette = ui.control("palette.next", "Cycle spell palette", a);
    button(ui, a, palette);
    const float step = slim ? 5 : 7;
    const float x = a.x + (slim ? 8 : 14);
    const float y = a.center().y;
    const uint32_t accents[]{colors.mid, colors.bright, colors.pale};
    for (int i = 0; i < 3; ++i) {
        ui.fill({x + step * float(i), y - 7 + float(i - 1) * 2, step, 14}, rgb(accents[i]));
    }
    const float font = slim ? 1.65f : 2;
    words(ui, {a.center().x + (slim ? 11 : 16), y}, palettes[m.palette], font, ivory);
    const Rect b = a.shifted(cell + gap, 0);
    const auto seed = ui.control("seed.next", "Next pattern seed", b);
    button(ui, b, seed);
    char text[] = "SEED 000";
    digits3(text + 5, m.seed);
    words(ui, b.center(), text, font, ivory);
    const Rect c = b.shifted(cell + gap, 0);
    const auto load =
        ui.control("load.next", "Cycle ember stress load", c, Role::toggle, true, m.load != 0);
    button(ui, c, load, m.load ? gold : edge);
    constexpr const char* labels[]{"LOAD 64", "LOAD 2K", "LOAD 16K"};
    words(ui, c.center(), labels[m.load], font, m.load ? gold : ivory);
    const Rect d{bar.right() - h, bar.y, h, h};
    const auto hide = ui.control("view.toggle", "Hide controls", d);
    button(ui, d, hide);
    const auto p = d.center();
    for (float i : {-1.f, 1.f}) {
        for (float j : {-1.f, 1.f}) {
            ui.fill({p.x + (i < 0 ? -10 : 3), p.y + 8 * j - 1, 7, 3}, ivory);
            ui.fill({p.x + 9 * i - 1, p.y + (j < 0 ? -9 : 3), 3, 7}, ivory);
        }
    }
}

void transport(Ui& ui, const Model& m, Rect l, Rect r, bool short_label) {
    const auto pause =
        ui.control("time.pause", m.paused ? "Resume" : "Pause", l, Role::toggle, true, m.paused);
    button(ui, l, pause, m.paused ? gold : edge);
    const float x = l.center().x, y = l.center().y;
    if (m.paused) {
        for (int i = 0; i < 7; ++i) {
            ui.fill({x - 7 + 2 * float(i), y - 10 + float(i) * 1.5f, 2, 20 - float(i) * 3}, gold);
        }
    } else {
        for (float i : {-7.f, 2.f}) {
            ui.fill({x + i, y - 9, 5, 18}, ivory);
        }
    }
    const auto step = ui.control("time.step", "Pause and advance 16 ms", r);
    button(ui, r, step);
    const auto q = r.center();
    for (int i = 0; i < 6; ++i) {
        ui.fill({q.x - 8 + 2 * float(i), q.y - 9 + float(i) * 1.5f, 2, 18 - float(i) * 3}, ivory);
    }
    ui.fill({q.x + 6, q.y - 9, 3, 18}, ivory);
    if (!short_label && m.paused) {
        words(ui, {q.x, q.y + 19}, "+16", 1, gold);
    }
}

void slots(Ui& ui, const Model& m, Counts& counts, float scale, Rect bar, bool narrow) {
    const float gap = narrow ? 6 : 12;
    const float cell = std::floor((bar.w - 2 * gap) / 3);
    for (uint32_t i = 0; i < std::size(spells); ++i) {
        const bool on = i == m.spell;
        const auto& spell = spells[i];
        const auto tint = on ? m.colors() : fx::natural(spell.kind);
        const Rect r{bar.x + (cell + gap) * float(i), bar.y, cell, bar.h};
        const auto state = ui.control(spell.id, spell.name, r, Role::tab, true, on);
        button(ui, r, state, on ? rgb(tint.bright) : edge, on ? rgb(tint.rim) : panel);
        const auto p = r.center();
        const float size = narrow ? 39 : 48;
        const float shift = state.pressed ? 2.f : 0;
        const Point icon{narrow ? p.x : r.x + 33, (narrow ? r.y + 23 : p.y) + shift};
        ui.image(centered(icon, size * 1.7f, size * 1.7f), glow, rgb(tint.mid, on ? 153 : 71));
        // This is the public HUD path, using only 384 bytes of caller storage.
        std::array<fx::Mark, 32> marks;
        const auto size_px = std::max(1, int(std::round(scale)));
        const fx::Grid grid{icon, size_px, scale};
        auto pulse = m.flash();
        pulse.radius = uint32_t(std::round(size * .49f * scale / float(size_px)));
        const auto shimmer = on ? fx::pulse(marks, pulse) : fx::Sample{};
        counts.add(shimmer);
        fx::draw(ui, shimmer.ground(), grid, glow);
        ui.image(centered(icon, size, size), sprite(772 + int(i) * 80, 1156, 72, 72));
        fx::draw(ui, shimmer.front(), grid, glow);
        const float font = narrow ? std::min(2.f, (cell - 12) / 54) : cell < 205 ? 2.f : 2.5f;
        const Point label{narrow ? p.x : p.x + 24, (narrow ? r.bottom() - 14 : p.y) + shift};
        words(ui, label, spell.name, font, on || state.hot ? ivory : quiet);
        char digit[]{char('1' + i), 0};
        words(ui, {r.right() - 11, r.y + 11}, digit, 1, on ? ivory : quiet);
        if (on) {
            ui.fill({r.x + 8, r.bottom() - 4, cell - 16, 3}, rgb(tint.bright));
            diamond(ui, {p.x, r.y}, 5, rgb(tint.bright));
            diamond(ui, {p.x, r.y}, 2, ivory);
        }
    }
}
void timeline(Ui& ui, const Model& m, Rect bar, bool slim) {
    constexpr const char* phases[]{"GATHER", "IMPACT", "DECAY", "REST"};
    const auto t = fx::timing(m.kind());
    const auto ph = fx::phase(m.kind(), m.time_ms);
    const int phase = ph == fx::Phase::done ? 3 : int(ph);
    const float font = slim ? 1.45f : 1.75f;
    const float left = bar.x + 44 * font, right = bar.right() - 50 * font;
    const float y = bar.center().y;
    const auto accent = rgb(m.colors().pale);
    words(ui, {bar.x + 18 * font, y}, phases[phase], font, accent);
    char clock[] = "0.000 S";
    clock[0] = char('0' + m.time_ms / 1000);
    digits3(clock + 2, m.time_ms % 1000);
    words(ui, {bar.right() - 21 * font, y}, clock, font, ivory);
    const auto at = [&](uint32_t tick) { return left + (right - left) * float(tick) / cycle_ms; };
    constexpr const char* ids[]{"jump.gather", "jump.impact", "jump.decay"};
    constexpr const char* captions[]{"Inspect anticipation", "Inspect impact", "Inspect decay"};
    const float stops[]{left, at(t.impact_ms), at(t.decay_ms), right};
    for (int i = 0; i < 3; ++i) {
        const float h = std::clamp(bar.h, 29.f, 46.f);
        const Rect area{stops[i], y - h / 2, stops[i + 1] - stops[i], h};
        const auto action = ui.control(ids[i], captions[i], area);
        if (action.hot || action.focused) {
            ui.fill(area, rgb(0x62547b, 110));
            focus(ui, action.focused, area);
        }
    }
    ui.fill({left, y - 1, right - left, 3}, rgb(0x484159));
    ui.fill({left, y - 1, at(m.time_ms) - left, 3}, rgb(m.colors().bright));
    for (uint32_t tick : {t.impact_ms, t.decay_ms}) {
        diamond(ui, {at(tick), y}, 4, gold);
    }
    diamond(ui, {at(m.time_ms), y}, 6, black);
    diamond(ui, {at(m.time_ms), y}, 4, ivory);
}

} // namespace
void hud(Ui& ui, const Model& m, Counts& counts, Viewport v, Stage s) {
    const auto safe = v.safe;
    if (m.cinema) {
        ui.control("view.toggle", "Show controls", safe);
        return;
    }
    const bool tall = safe.w < safe.h * 1.13f;
    const bool compact = safe.w < 1050 || safe.h < 545;
    const float mx = compact ? 14 : 36, my = compact ? 13 : 26;
    const auto target = intersect(s.box(-53, -77, 106, 93), safe.inset({10, 104, 10, 137}));
    const auto cast = ui.control("altar.cast", "Recast at the altar", target, Role::target);
    // Keep the spell visible when a player leaves the mouse on the altar.
    focus(ui, cast.hot || cast.focused, target);
    if (tall) {
        title(ui, safe.center().x - 124, safe.y + 20, 3);
        settings(ui, m, {safe.x + mx, safe.y + 70, safe.w - 2 * mx, 44}, true);
    } else {
        title(ui, safe.x + mx, safe.y + my + 4, compact ? 2.5f : 3.5f);
        const float w = compact ? 402 : 526;
        settings(ui, m, {safe.right() - mx - w, safe.y + my, w, compact ? 38.f : 46.f}, compact);
    }
    const float w = std::min(safe.w - 2 * mx, tall ? 526.f : compact ? 742.f : 928.f);
    const float x = std::floor(safe.center().x - w * .5f);
    const float bottom = safe.bottom() - (compact ? 13 : 24);
    const float h = tall ? 68 : compact ? 52 : 66;
    const float y = bottom - h - (tall ? 67 : compact ? 25 : 36);
    const float side = tall ? 48 : h;
    ui.gradient({v.screen.x, y - 38, v.screen.w, v.screen.bottom() - y + 38}, rgb(0x08091a, 0),
                rgb(0x08091a, 248));
    if (tall) {
        slots(ui, m, counts, v.scale, {x, y, w, h}, true);
        transport(ui, m, {x, bottom - side, side, side}, {x + w - side, bottom - side, side, side},
                  true);
        timeline(ui, m, {x + side + 7, bottom - side, w - 2 * side - 14, side}, true);
    } else {
        slots(ui, m, counts, v.scale, {x + side + 14, y, w - 2 * side - 28, h}, false);
        transport(ui, m, {x, y, side, side}, {x + w - side, y, side, side}, compact);
        timeline(ui, m, {x, bottom - 16, w, 16}, compact);
    }
    if (m.load) {
        char line[64]; // 2 x 10 digits and 21 literal characters.
        char* end = std::to_chars(line, line + sizeof line, counts.particles).ptr;
        end = std::ranges::copy(std::string_view(" PARTICLES   "), end).out;
        end = std::to_chars(end, line + sizeof line, counts.dropped).ptr;
        end = std::ranges::copy(std::string_view(" DROPPED"), end).out;
        const Point p{safe.center().x, y - 23};
        plate(ui, centered(p, 305, 28), panel);
        words(ui, p, std::string_view(line, size_t(end - line)), 1.55f, counts.dropped ? gold : ivory);
    }
}
} // namespace project::paint
