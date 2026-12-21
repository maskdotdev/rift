#include "paint.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

namespace project {
using namespace rift;

Viewport viewport(int w, int h, Insets safe, float density) {
    if (w <= 0 || h <= 0 || !(density >= .25f && density <= 16)) {
        return {};
    }
    const float width = float(w) - safe.left - safe.right;
    const float height = float(h) - safe.top - safe.bottom;
    const bool portrait = width < height * 1.2f;
    const bool compact = width / density < 1000 || height / density < 550;
    const float design_w = portrait ? 400.f : compact ? 820.f : 1280.f;
    const float design_h = portrait ? 670.f : compact ? 380.f : 644.f;
    return Viewport::fit(w, h, safe, std::min(width / design_w, height / design_h));
}

namespace paint {
namespace {
struct Layout {
    Rect header, body, footer;
    bool portrait, compact;
};
Layout layout(Rect safe) {
    const bool portrait = safe.w < safe.h * 1.2f;
    const bool compact = !portrait && (safe.w < 1100 || safe.h < 555);
    const float margin = portrait ? 18 : compact ? 24 : 52;
    const auto area = centered(safe.center(), std::min(safe.w - margin * 2, portrait ? 610.f : 1640.f),
                               std::min(safe.h, portrait ? 1050.f : 930.f));
    const float header = portrait ? 112 : compact ? 58 : 88;
    const float footer = portrait ? 82 : compact ? 64 : 102;
    return {{area.x, area.y, area.w, header},
            {area.x, area.y + header, area.w, area.h - header - footer},
            {area.x, area.bottom() - footer, area.w, footer},
            portrait,
            compact};
}

void brand(Ui& ui, Rect box, bool short_name) {
    const auto c = box.center();
    const float x = box.x, y = c.y;
    ui.polygon({{{x, y + 14}, {x + 11, y - 13}, {x + 21, y - 13}, {x + 10, y + 14}}}, aqua,
               rgb(0x37bba9));
    ui.polygon({{{x + 14, y + 14}, {x + 25, y - 13}, {x + 32, y - 13}, {x + 21, y + 14}}}, paper, aqua);
    text(ui, "RIFT", {x + 44, y - 20, 82, 40}, 26, paper, Align::start, 3.7f);
    if (!short_name) {
        ui.fill({x + 128, y - 10, 1, 20}, line);
        text(ui, "PERFORMANCE LAB", {x + 149, y - 15, 182, 30}, 14, quiet, Align::start, 2.2f);
    }
}

void symbol(Ui& ui, Mode mode, Point p, Color c) {
    if (mode == Mode::orbit) {
        ui.image(centered(p, 18, 18), ring, c);
        dot(ui, p, 6, c);
        ui.line({p.x - 11, p.y + 5}, {p.x + 11, p.y - 5}, 1.4f, c);
    } else if (mode == Mode::vault) {
        for (int i = 0; i < 4; ++i) {
            ui.stroke({p.x - 8 + float(i % 2) * 9, p.y - 8 + float(i / 2) * 9, 7, 7}, 1.4f, c);
        }
    } else if (mode == Mode::loom) {
        for (int i = 0; i < 3; ++i) {
            const float y = p.y + float(i - 1) * 5;
            ui.line({p.x - 9, y + 1}, {p.x - 3, y - 2}, 1.6f, c);
            ui.line({p.x - 3, y - 2}, {p.x + 3, y + 1}, 1.6f, c);
            ui.line({p.x + 3, y + 1}, {p.x + 9, y - 2}, 1.6f, c);
        }
    } else if (mode == Mode::pond) {
        ui.image(centered({p.x + 2, p.y}, 16, 10), disc, c);
        ui.polygon({{{p.x - 10, p.y - 5}, {p.x - 4, p.y}, {p.x - 4, p.y + 1}, {p.x - 10, p.y + 5}}}, c,
                   c);
        dot(ui, {p.x + 5, p.y - 1}, 2.5f, ink);
    } else if (mode == Mode::city) {
        ui.stroke({p.x - 9, p.y - 2, 5, 10}, 1.4f, c);
        ui.stroke({p.x - 2, p.y - 9, 5, 17}, 1.4f, c);
        ui.stroke({p.x + 5, p.y - 5, 5, 13}, 1.4f, c);
    } else {
        dot(ui, p, 4, c);
        constexpr Point dirs[8]{{1.f, 0.f},           {0.70710678f, 0.70710678f},
                                {0.f, 1.f},           {-0.70710678f, 0.70710678f},
                                {-1.f, 0.f},          {-0.70710678f, -0.70710678f},
                                {0.f, -1.f},          {0.70710678f, -0.70710678f}};
        for (int i = 0; i < 8; ++i) {
            const Point d = dirs[i];
            const float r = (i & 1) == 0 ? 10.f : 8.f;
            ui.line({p.x + d.x * 4, p.y + d.y * 4}, {p.x + d.x * r, p.y + d.y * r}, 1.6f, c);
        }
    }
}

char* put_str(char* dst, std::string_view s) {
    if (!s.empty()) {
        std::memcpy(dst, s.data(), s.size());
    }
    return dst + s.size();
}
char* put_u32(char* dst, uint32_t v) {
    return std::to_chars(dst, dst + 12, v).ptr;
}
char* put_u64(char* dst, uint64_t v) {
    return std::to_chars(dst, dst + 22, v).ptr;
}
char* put_3digits(char* dst, uint32_t v) {
    dst[0] = char('0' + (v / 100u) % 10u);
    dst[1] = char('0' + (v / 10u) % 10u);
    dst[2] = char('0' + v % 10u);
    return dst + 3;
}
std::string_view format_fixed(char* buf, double value, int decimals, std::string_view suffix = {}) {
    static constexpr double scales[]{1.0, 10.0, 100.0, 1000.0};
    const uint64_t scale = decimals == 1 ? 10u : decimals == 2 ? 100u : 1000u;
    const uint64_t fixed = uint64_t(std::round(value * scales[decimals]));
    char* p = put_u64(buf, fixed / scale);
    *p++ = '.';
    uint64_t frac = fixed % scale;
    for (int i = decimals - 1; i >= 0; --i) {
        p[i] = char('0' + (frac % 10u));
        frac /= 10u;
    }
    p += decimals;
    p = put_str(p, suffix);
    return {buf, size_t(p - buf)};
}

void focus(Ui& ui, State state, Rect r) {
    if (state.focused) {
        ui.stroke(r.inset(2), 2, paper);
    }
}
void header(Ui& ui, const Model& m, Layout l) {
    const auto r = l.header;
    const float y = l.portrait ? r.y + 31 : r.center().y;
    const Rect step{r.right() - 46, y - 22, 46, 44}, pause{step.x - 111, y - 22, 104, 44};
    const bool short_name = l.portrait || r.w < 1120;
    const float start = r.x + (short_name ? 120 : 322);
    const float room = pause.x - 86 - start;
    const float tab_w =
        l.portrait ? r.w / std::size(experiments) : std::min(114.f, room / std::size(experiments));
    const float tab_x = l.portrait ? r.x : start + (room - tab_w * std::size(experiments)) / 2;
    const float tab_h = l.portrait ? 53 : r.h;
    brand(ui, {r.x, y - 18, 118, 36}, short_name);
    ui.fill({r.x, r.bottom() - 1, r.w, 1}, line);
    for (uint32_t i = 0; i < std::size(experiments); ++i) {
        const Rect tab{tab_x + tab_w * float(i), r.bottom() - tab_h, tab_w, tab_h};
        const auto& scene = experiments[i];
        const bool selected = i == uint32_t(m.mode);
        const auto state = ui.control(scene.id, scene.name, tab, Role::tab, true, selected);
        const auto color = state.hot ? paper : selected ? aqua : quiet;
        const auto p = tab.center();
        if (state.pressed || state.hot) {
            ui.fill(tab.inset(3), rgb(0x12232e));
        }
        if (tab_w < 86 || l.portrait) {
            symbol(ui, Mode(i), {p.x, p.y - 11}, color);
            text(ui, scene.name, {tab.x, p.y, tab.w, 22}, 16, color, Align::center);
        } else {
            symbol(ui, Mode(i), {p.x - 23, p.y}, color);
            text(ui, scene.name, {p.x - 7, p.y - 20, 50, 40}, 18, color);
        }
        if (selected) {
            ui.fill({tab.x + 9, tab.bottom() - 3, tab.w - 18, 3}, aqua);
        }
        focus(ui, state, tab.inset(4));
    }
#ifdef RIFT_LAB_SITE
    const Rect home{r.x - 16, y - 22, 128, 44};
    const auto back = ui.control("site.home", "Back to Rift", home);
    const auto pen_back = back.hot || back.pressed ? aqua : quiet;
    ui.line({r.x - 7, y - 5}, {r.x - 12, y + .5f}, 1.8f, pen_back);
    ui.line({r.x - 7, y + 5}, {r.x - 12, y - .5f}, 1.8f, pen_back);
    focus(ui, back, home);
#endif
    if (m.paused) {
        char at[24];
        char* p = put_u32(at, m.time_ms / 1000u);
        *p++ = '.';
        p = put_3digits(p, m.time_ms % 1000u);
        p = put_str(p, " s");
        const float left = l.portrait ? r.x + 120 : tab_x + std::size(experiments) * tab_w;
        text(ui, {at, size_t(p - at)}, {left, y - 14, pause.x - left - 2, 28}, 15, quiet,
             Align::center);
    }
    const auto button =
        ui.control("motion.pause", m.paused ? "Resume" : "Pause", pause, Role::toggle, true, m.paused);
    const auto color = m.paused ? aqua : paper;
    ui.fill(pause, button.hot ? rgb(0x253949) : rgb(0x17242f));
    if (m.paused) {
        const float x = pause.x + 15;
        ui.polygon({{{x, y - 7}, {x + 11, y}, {x + 11, y + .6f}, {x, y + 7}}}, color, color);
    } else {
        for (float x : {17.f, 23.f}) {
            ui.fill({pause.x + x, y - 6, 3, 12}, color);
        }
    }
    text(ui, m.paused ? "Resume" : "Pause", {pause.x + 34, y - 16, 65, 32}, 17, color);
    focus(ui, button, pause);
    const auto next = ui.control("motion.step", "Advance 16 ms", step, Role::button, m.paused);
    const auto pen = !m.paused ? rgb(0x4e6171) : next.hot ? aqua : paper;
    ui.stroke(step, 1, next.hot ? aqua : line);
    const float x = step.center().x;
    ui.polygon({{{x - 7, y - 7}, {x + 3, y}, {x + 3, y + .6f}, {x - 7, y + 7}}}, pen, pen);
    ui.fill({x + 5, y - 7, 2, 14}, pen);
    focus(ui, next, step);
}

void choices(Ui& ui, const Model& m, Rect bar, bool secondary) {
    const bool jump = secondary && m.mode == Mode::vault;
    const bool style = secondary && !jump;
    const uint32_t count = style ? 2 : 3;
    const float cell = (bar.w + 5) / float(count) - 5;
    constexpr const char* locations[]{"First", "Middle", "Last"};
    const auto& ex = m.experiment();
    for (uint32_t i = 0; i < count; ++i) {
        const Rect r{bar.x + float(i) * (cell + 5), bar.y, cell, bar.h};
        const auto* title = jump ? locations[i] : style ? ex.styles[i].label : ex.labels[i];
        const auto id = jump ? jumps[i] : style ? ex.styles[i].id : presets[i];
        const bool selected = jump    ? (m.paused && m.anchor == i * (scroll_units / 2) && !m.time_ms)
                              : style ? m.alternate() == bool(i)
                                      : m.level() == i;
        char description[64];
        std::string_view desc_view;
        if (!secondary) {
            const std::string_view unit = m.mode == Mode::loom && i == 0 ? "clip" : ex.unit;
            char* p = put_str(description, title);
            *p++ = ' ';
            p = put_str(p, unit);
            desc_view = {description, size_t(p - description)};
        } else if (jump) {
            char* p = put_str(description, "Jump to ");
            p = put_str(p, title);
            desc_view = {description, size_t(p - description)};
        } else {
            desc_view = title;
        }
        auto state = ui.control(id, desc_view, r, jump ? Role::button : Role::tab, true, selected);
        const auto face = state.pressed ? rgb(0x305958)
                          : state.hot   ? rgb(0x25404c)
                          : selected    ? rgb(0x103734)
                                        : rgb(0x121f29);
        ui.fill(r, face);
        ui.stroke(r, 1, selected || state.hot ? aqua : line);
        text(ui, title, r.shifted(0, state.pressed ? 1.f : 0), secondary ? 16.f : 19.f,
             selected ? aqua : paper, Align::center);
        focus(ui, state, r);
    }
}

const char* quantity(const Model& m) {
    if (m.mode == Mode::vault) {
        constexpr const char* counts[]{"1,000", "100,000", "1,000,000"};
        return counts[m.level()];
    }
    return m.experiment().labels[m.level()];
}
void details(Ui& ui, const Model& m, Rect rect, bool compact) {
    const auto& ex = m.experiment();
    const float h = compact ? 228 : 325;
    const auto panel = centered(rect.center(), rect.w, h);
    const float x = panel.x, y = panel.y, w = panel.w;
    char caption[64];
    const char key[]{char('1' + unsigned(ex.key) - unsigned(Shortcut::slot1)), 0};
    const Rect cap{x, y - 1, 23, 23};
    ui.stroke(cap, 1, rgb(0x347774));
    text(ui, key, cap, 15, aqua, Align::center);
    text(ui, ex.method, {x + 36, y, w - 36, 21}, compact ? 13.f : 15.f, aqua, Align::start, 2);
    label(ui, atlas::title, ex.name, {x, y + (compact ? 21.f : 33.f), w, compact ? 64.f : 94.f},
          {compact ? 60.f : 88.f, paper});
    const float top = y + (compact ? 97 : 154);
    const std::string_view unit = m.mode == Mode::loom && m.workload() == 1 ? "clip" : ex.unit;
    char* cp = put_str(caption, quantity(m));
    *cp++ = ' ';
    cp = put_str(cp, unit);
    text(ui, {caption, size_t(cp - caption)}, {x, top, w, 28}, compact ? 21.f : 25.f, paper);
    const float row = top + (compact ? 36.f : 45.f);
    choices(ui, m, {x, row, w, compact ? 43.f : 48.f}, false);
    const float base = row + (compact ? 51 : 65);
    if (m.mode == Mode::vault || ex.styles[0].id) {
        choices(ui, m, {x, base, w, compact ? 44.f : 46.f}, true);
    } else {
        const bool orbiting = m.mode == Mode::orbit;
        const char* first = orbiting ? "Particles pass behind the sun." : "One mesh, 8,192 quads.";
        const char* last = orbiting ? "Depth sets the paint order." : "Only the clip groups change.";
        const float size = compact ? 16 : 19, line_h = compact ? 20 : 25;
        text(ui, first, {x, base, w, line_h}, size, quiet);
        text(ui, last, {x, base + line_h, w, line_h}, size, quiet);
    }
}

void phone(Ui& ui, const Model& m, Rect r, Rect& field) {
    const auto& ex = m.experiment();
    const bool second_row = m.mode == Mode::vault || ex.styles[0].id;
    label(ui, atlas::title, ex.name, {r.x, r.y + 7, r.w * .42f, 55}, {43, paper});
    char count[52];
    char* cp = put_str(count, quantity(m));
    *cp++ = ' ';
    cp = put_str(cp, m.mode == Mode::loom && m.workload() == 1 ? "clip" : ex.unit);
    text(ui, {count, size_t(cp - count)}, {r.x + r.w * .42f, r.y + 6, r.w * .58f, 54}, 21, aqua,
         Align::end);
    choices(ui, m, {r.x, r.bottom() - 63, r.w, 47}, false);
    if (second_row) {
        choices(ui, m, {r.x, r.bottom() - 115, r.w, 44}, true);
    }
    field = r.inset({0, 64, 0, second_row ? 128.f : 76.f});
}

void chart(Ui& ui, const History& h, Rect r) {
    const float spacing = r.w / float(History::capacity);
    const float scale = .75f * r.h / float(std::max<uint64_t>(h.p95_ns(), 1));
    ui.fill({r.x, r.bottom() - 1, r.w, 1}, line);
    for (size_t i = 0; i < h.size(); ++i) {
        const float height = std::clamp(float(h.at(i)) * scale, 1.f, r.h);
        const auto col = height >= r.h ? gold : aqua;
        ui.fill({r.right() - float(h.size() - i) * spacing, r.bottom() - height,
                 std::max(.75f, spacing - .65f), height},
                col);
    }
}

void footer(Ui& ui, const App& app, Layout l, bool same_port) {
    const auto& h = app.history;
    const Rect r = l.footer;
    const bool small = l.compact || l.portrait;
    const float y = r.center().y;
    ui.fill({r.x, r.y, r.w, 1}, line);
    const auto stat = [&](float x, float w, std::string_view name, std::string_view value,
                          Color color = paper) {
        text(ui, name, {x, y - 24, w, 18}, small ? 12.f : 14.f, quiet, Align::start,
             small ? .9f : 1.55f);
        text(ui, value, {x, y - 5, w, 34}, small ? 21.f : 26.f, color);
    };
    char value[48];
    const bool live = same_port && h.size() > 0;
    const float meter_x = r.x + r.w * (l.portrait ? .20f : .12f);
    const float a = l.portrait ? .555f : .50f, b = l.portrait ? .78f : .665f;
    const double fps = same_port ? app.fps() : 0;
    stat(r.x, meter_x - r.x - 4, "FPS", fps > 0 ? format_fixed(value, fps, 1) : std::string_view("—"),
         fps > 0 ? aqua : quiet);
    if (live) {
        stat(meter_x, 122, "CPU BUILD P95",
             format_fixed(value, double(h.p95_ns()) * 1e-6, 3, " ms"));
        if (!l.portrait) {
            const float x = meter_x + (small ? 121.f : 145.f);
            chart(ui, h, {x, y - 19, r.x + r.w * .465f - x, 40});
        }
    } else {
        stat(meter_x, 122, "UI STORAGE",
             format_fixed(value, double(sizeof(Ui)) / 1048576., 2, " MiB"));
        if (!l.portrait) {
            char* p = put_u64(value, sizeof(Scene) / 1024);
            p = put_str(p, " KiB");
            stat(r.x + r.w * .30f, r.w * .20f, "SCENE STORAGE", {value, size_t(p - value)});
        }
    }
    const auto view = ui.view();
    char* p = put_u64(value, live ? view.quads.size() : quad_limit);
    stat(r.x + r.w * a, r.w * (b - a), live ? "QUADS" : "QUAD CAP", {value, size_t(p - value)});
    p = put_u64(value, live ? view.batches.size() : batch_limit);
    stat(r.x + r.w * b, r.w * (1.f - b), live ? "BATCHES" : "BATCH CAP", {value, size_t(p - value)});
    if (!l.portrait) {
        stat(r.x + r.w * .835f, r.w * .165f, "APP STORAGE",
             format_fixed(value, double(sizeof(App)) / 1048576., 2, " MiB"));
    }
}

char* put_count(char* p, uint32_t value) {
    if (value >= 1000000u) {
        p = put_u32(p, value / 1000000u);
        *p++ = ',';
        p = put_3digits(p, (value / 1000u) % 1000u);
        *p++ = ',';
        return put_3digits(p, value % 1000u);
    }
    if (value >= 1000u) {
        p = put_u32(p, value / 1000u);
        *p++ = ',';
        return put_3digits(p, value % 1000u);
    }
    return put_u32(p, value);
}

void draw(App& app, Viewport view, Grid& grid, bool same_port) {
    auto& ui = app.ui;
    const auto& m = app.model;
    const auto l = layout(view.safe);
    ui.gradient(view.screen, rgb(0x0a141f), rgb(0x070c13));
    header(ui, m, l);
    Rect field;
    if (l.portrait) {
        phone(ui, m, l.body, field);
    } else {
        const float width = l.compact ? 218.f : 295.f;
        details(ui, m, {l.body.x, l.body.y, width, l.body.h}, l.compact);
        field = l.body.inset({width + (l.compact ? 36.f : 50.f), 8, 0, 8});
    }
    {
        const Clip clip(ui, field);
        if (m.mode == Mode::orbit) {
            app.orbit.draw(ui, app.scene, m, field);
        } else if (m.mode == Mode::loom) {
            loom(ui, m, field);
        } else if (m.mode == Mode::pond) {
            pond(ui, m, field);
        } else if (m.mode == Mode::city) {
            city(ui, m, field);
        } else if (m.mode == Mode::flare) {
            flare(ui, m, field);
        } else {
            grid = table(field.inset({0, 8, 0, 34}), m);
            vault(app, grid);
            const auto range = grid.visible();
            char value[96];
            char* vp = value;
            if (m.selected) {
                vp = put_str(vp, "Slot ");
                vp = put_count(vp, m.selected);
                vp = put_str(vp, " selected");
            } else {
                vp = put_str(vp, "Slots ");
                vp = put_count(vp, range.first + 1);
                vp = put_str(vp, " – ");
                vp = put_count(vp, range.end);
            }
            const Rect caption{field.x, field.bottom() - 29, field.w, 28};
            text(ui, {value, size_t(vp - value)}, caption, 16, m.selected ? aqua : quiet);
            vp = put_u32(value, range.end - range.first);
            vp = put_str(vp, " in view");
            text(ui, {value, size_t(vp - value)}, caption, 16, aqua, Align::end);
        }
    }
    footer(ui, app, l, same_port);
}
} // namespace
} // namespace paint

Error App::render(Viewport v) {
    const bool same_port = v.screen == published_port.screen && v.safe == published_port.safe &&
                           v.scale == published_port.scale;
    Grid next{};
    char focus[24];
    std::string_view focus_view;
    if (focus_slot) {
        std::memcpy(focus, "slot.", 5);
        char* const end = std::to_chars(focus + 5, focus + sizeof focus, focus_slot).ptr;
        focus_view = {focus, size_t(end - focus)};
    }
    const auto result =
        compose(ui, v, 1, paint::white, [&] { paint::draw(*this, v, next, same_port); }, focus_view);
    if (result == Error::ok) {
        if (!same_port) {
            reset_timing();
        }
        published_port = v;
        published_grid = next;
    }
    focus_slot = 0;
    return result;
}
} // namespace project
