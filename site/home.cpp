#include "home.hpp"
#include "scenery.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace site {
namespace {
using namespace project;
using namespace project::paint;

// A slanted, cut-metal wordmark. Its edges stay sharp at any display scale.
void wordmark(Ui& ui, Point origin, float width) {
    const auto p = [=](float x, float y) {
        const float s = width / 344;
        return Point{origin.x + (x + .19f * (100 - y)) * s, origin.y + y * s};
    };
    const auto band = [&](float l, float r, float y, float l2, float r2, float y2) {
        ui.polygon({p(l, y), p(r, y), p(r2, y2), p(l2, y2)}, paper, paper);
    };
    // R
    band(0, 76, 0, 0, 93, 19);
    band(0, 25, 19, 0, 25, 100);
    band(68, 93, 19, 68, 93, 48);
    band(30, 93, 48, 40, 75, 66);
    band(40, 75, 66, 63, 99, 100);
    // I
    band(108, 134, 0, 108, 134, 100);
    // F
    band(150, 232, 0, 150, 232, 21);
    band(150, 176, 21, 150, 176, 100);
    band(176, 222, 42, 176, 209, 62);
    // T
    band(242, 325, 0, 242, 325, 21);
    band(270, 296, 21, 270, 296, 100);
}

void arrow(Ui& ui, Point p, Color c, bool external) {
    if (external) {
        ui.line({p.x - 5, p.y + 5}, {p.x + 5, p.y - 5}, 1.8f, c);
        ui.fill({p.x - 4, p.y - 6, 10, 1.8f}, c);
        ui.fill({p.x + 4.2f, p.y - 6, 1.8f, 10}, c);
    } else {
        ui.fill({p.x - 11, p.y - 1.1f, 21, 2.2f}, c);
        ui.line({p.x + 2, p.y - 8}, {p.x + 11, p.y + .7f}, 2.3f, c);
        ui.line({p.x + 2, p.y + 8}, {p.x + 11, p.y - .7f}, 2.3f, c);
    }
}

void focus(Ui& ui, State s, Rect r) {
    if (s.focused) {
        ui.stroke(r, 2, paper);
    }
}

void link(Ui& ui, const char* id, const char* name, Rect r) {
    const auto s = ui.control(id, name, r);
    const auto c = s.hot || s.focused ? aqua : paper;
    text(ui, name, r.inset({0, 0, 26, 0}), 18, c, Align::end);
    arrow(ui, {r.right() - 11, r.center().y}, c, true);
    focus(ui, s, r);
}

void launch(Ui& ui, Rect r) {
    const auto s = ui.control("site.enter", "Open the performance lab", r);
    const auto face = s.pressed ? rgb(0x37c3bd) : s.hot ? paper : aqua;
    const auto b = r.shifted(0, s.pressed ? 2.f : 0.f);
    ui.fill({b.x, b.y, b.w - 12, b.h}, face);
    ui.polygon({{{b.right() - 12, b.y},
                 {b.right(), b.y},
                 {b.right(), b.bottom() - 12},
                 {b.right() - 12, b.bottom()}}},
               face, face);
    text(ui, "Open the lab", b.inset({22, 0, 36, 0}), 21, ink);
    arrow(ui, {b.right() - (s.hot ? 25.f : 30.f), b.center().y}, ink, false);
    focus(ui, s, r.inset(-4));
}

// Small original emblems share the lab masks so the first frame can skip the item sheet.
void emblem(Ui& ui, Mode mode, Point p, float k) {
    const auto pos = [=](float x, float y) { return Point{p.x + k * x, p.y + k * y}; };
    const auto c = std::array{
        gold, rgb(0xb490ff), aqua, rgb(0xff8457), rgb(0x729aff), rgb(0xff7292)}[size_t(mode)];
    light(ui, p, 68 * k, fade(c, .22f));
    if (mode == Mode::orbit) {
        dot(ui, p, 23 * k, gold);
        dot(ui, pos(.8f, .5f), 21 * k, ink);
        ui.sprite(centered(p, 40 * k, 12 * k), ring, {-.45f}, aqua);
        dot(ui, pos(-12, 4), 4 * k, paper);
    } else if (mode == Mode::vault) {
        const auto a = pos(9, -18), b = pos(13, -3), d = pos(-9, 18), e = pos(-13, 3);
        ui.polygon({a, b, d, e}, rgb(0x97fbff), rgb(0x5781ff));
        ui.polygon({a, pos(3, 0), d, pos(-3, -1)}, paper, rgb(0x2981de));
        ui.polygon({pos(3, 0), b, d, d}, rgb(0x5972dd), rgb(0x5ddcec));
        ui.line(b, e, k, rgb(0x8afaff));
        spark(ui, pos(9, -13), 4 * k, paper);
    } else if (mode == Mode::loom) {
        for (int n = 0; n < 7; ++n) {
            const float y = float(n) * 3 - 9;
            const auto pen = tint(rgb(0x869bff), n < 4 ? aqua : gold, float(n + 1) / 7);
            Point a = pos(-17, y + 4);
            for (int i = 1; i <= 16; ++i) {
                const float u = float(i) / 16;
                const Point b = pos(-17 + u * 34, y + 4 * std::cos(u * tau * 1.4f));
                ui.line(a, b, 1.7f * k, pen);
                a = b;
            }
        }
    } else if (mode == Mode::pond) {
        ui.sprite(centered(pos(-2, -2), 32 * k, 12 * k), disc, {-.52f}, paper);
        ui.polygon({pos(-13, 4), pos(-20, 2), pos(-17, 14), pos(-11, 7)}, c, c);
        dot(ui, pos(6, -7), 9 * k, c);
        dot(ui, pos(-5, 0), 6 * k, c);
        dot(ui, pos(9, -8), 2 * k, ink);
        ui.line(pos(1, 11), pos(14, 5), 1.5f * k, aqua);
        ui.line(pos(8, 13), pos(17, 9), 1.5f * k, aqua);
    } else if (mode == Mode::city) {
        for (int i = 0; i < 3; ++i) {
            const float x = float(i - 1) * 11, y = i == 1 ? -16.f : i == 0 ? -6.f : -1.f;
            ui.gradient({pos(x - 4, y).x, pos(x, y).y, 8 * k, (14 - y) * k}, i == 1 ? aqua : c,
                        rgb(0x334681));
            for (float h = y + 3; h < 14; h += 4) {
                ui.fill({pos(x - 4, h).x, pos(x, h).y, 5 * k, 1.5f * k}, ink);
            }
        }
    } else {
        for (uint32_t i = 0; i < 16; ++i) {
            const float angle = float(i) * tau / 16;
            const auto tip = polar(p, angle, (12 + unit(scatter(i)) * 7) * k);
            ui.line(polar(p, angle, 4 * k), tip, 1.6f * k, i % 2 ? gold : c);
            dot(ui, tip, 2.4f * k, paper);
        }
        spark(ui, p, 5 * k, paper);
    }
}

void experiments_bar(Ui& ui, Rect r, bool phone, bool compact) {
    constexpr const char* captions[]{"Depth sorting", "Virtual grid",    "Batch cost",
                                     "Joint motion",  "Isometric light", "Spark trails"};
    static_assert(std::size(captions) == std::size(experiments));
    const int cols = phone ? 3 : 6;
    const float w = r.w / float(cols), h = phone ? r.h / 2 : r.h;
    ui.fill({r.x, r.y, r.w, 1}, line);
    if (phone) {
        ui.fill({r.x, r.y + h, r.w, 1}, line);
    }
    for (int i = 0; i < 6; ++i) {
        const auto& e = experiments[i];
        const Rect cell{r.x + float(i % cols) * w, r.y + float(i / cols) * h, w, h};
        const auto s = ui.control(e.id, e.name, cell);
        if (i % cols) {
            ui.fill({cell.x, cell.y + h * .23f, 1, h * .54f}, line);
        }
        if (s.hot || s.pressed || s.focused) {
            ui.gradient(cell.inset(1), rgb(0x123036), rgb(0x0a1624));
            ui.fill({cell.x, cell.y, w, 2}, aqua);
        }
        const float x = cell.x + (phone ? 12.f : compact ? 10.f : 20.f);
        const float dy = s.pressed ? 2.f : 0.f;
        const float y = cell.center().y + dy;
        const bool simple = phone || compact;
        emblem(ui, Mode(i), {x + (simple ? 13.f : 19.f), y}, simple ? .72f : 1.f);
        const float left = x + (simple ? 35.f : 52.f);
        text(ui, e.name, {left, y - (simple ? 15.f : 27.f), cell.right() - left, 30},
             simple ? 18.f : 22.f, s.hot ? aqua : paper);
        if (!simple) {
            text(ui, captions[i], {left, y + 2, cell.right() - left - 2, 25}, 16, quiet);
        }
        focus(ui, s, cell.inset(3));
    }
}

void playback(Ui& ui, const App& app, Rect r) {
    const bool paused = app.model.paused;
    const auto s = ui.control("motion.pause", paused ? "Resume motion" : "Pause motion", r,
                              Role::toggle, true, paused);
    const auto center = r.center();
    const float x = r.right() - 21, y = center.y;
    const auto c = s.hot ? paper : aqua;
    char fps[24] = "";
    if (app.fps() > 0) {
        std::snprintf(fps, sizeof fps, "%.0f FPS", app.fps());
    }
    const auto desc = paused ? "PAUSED" : *fps ? fps : "LIVE";
    text(ui, desc, r.inset({0, 0, 46, 0}), 15, c, Align::end, 1);
    ui.image(centered({x, y}, 34, 34), ring, fade(c, s.hot ? 1.f : .55f));
    if (paused) {
        ui.polygon({{{x - 3, y - 6}, {x + 6, y}, {x + 6, y + .5f}, {x - 3, y + 6}}}, c, c);
    } else {
        ui.fill({x - 4, y - 5, 2.5f, 10}, c);
        ui.fill({x + 1.5f, y - 5, 2.5f, 10}, c);
    }
    focus(ui, s, r);
}

// A tap on the eclipse accelerates the same sorted cloud for a single pass.
// The streaks start behind the planet and fade before the edges of the screen.
void sky(App& app, Rect screen, Point center, float span, const Flight& flight) {
    auto& ui = app.ui;
    const float t = flight.progress();
    const float speed = 4 * t * (1 - t);
    const auto field = centered(center, span, span * .61f);
    for (uint32_t i = 0; i < 220; ++i) {
        const auto seed = scatter(i + 119);
        const auto q = at(screen, unit(seed), unit(seed, 8));
        dot(ui, q, 1 + unit(seed, 24) * 1.2f, rgb(0xa7cbeb, uint8_t(15 + unit(seed, 16) * 73)));
        if (speed > 0) {
            const float d = fraction(unit(seed, 24) + t * (1.5f + unit(seed, 16)));
            const float length = d * d * span;
            const float angle = unit(seed, 0) * tau;
            const auto a = polar(center, angle, length);
            const auto b = polar(center, angle, length * (1 + .24f * speed));
            const auto pen = i % 5 == 0 ? gold : i % 3 == 0 ? aqua : rgb(0x8cbaff);
            ui.line(a, b, 1.4f, fade(pen, speed * (1 - d) * .82f));
        }
    }
    app.orbit.draw(ui, app.scene, app.model, field);
    if (speed > 0) {
        const float diameter = span * (.23f + .7f * t);
        ui.image(centered(center, diameter, diameter), ring, fade(aqua, (1 - t) * speed * .48f));
    }
}

void boost(Ui& ui, Point center, float side, const Flight& flight) {
    const auto r = centered(center, 76, 50);
    const auto s = ui.control("site.boost", "Accelerate Orbit", centered(center, side, side));
    const bool active = s.hot || s.focused || s.pressed || flight.remaining;
    if (active) {
        light(ui, center, 90, fade(aqua, .23f));
    }
    const auto pen = active ? aqua : rgb(0x97bdce);
    const float y = center.y - (active ? 11 : 3);
    for (float dx : {-9.f, 1.f}) {
        const float x = center.x + dx;
        ui.line({x, y - 7}, {x + 7, y + .7f}, 2.4f, pen);
        ui.line({x, y + 7}, {x + 7, y - .7f}, 2.4f, pen);
    }
    if (active) {
        text(ui, flight.remaining ? "WARP" : "BOOST", {r.x, center.y, r.w, 23}, 13, pen, Align::center,
             1.8f);
    }
    focus(ui, s, r);
}

void draw(App& app, Viewport view, const Flight& flight) {
    auto& ui = app.ui;
    const bool phone = view.safe.w < view.safe.h * 1.2f;
    const bool compact = !phone && (view.safe.w < 1100 || view.safe.h < 555);
    const float margin = phone ? 19 : compact ? 32 : 66;
    const Rect r =
        centered(view.safe.center(), std::min(view.safe.w - margin * 2, phone ? 560.f : 1560.f),
                 std::min(view.safe.h, phone ? 1040.f : 980.f));
    const float head = phone ? 68 : compact ? 58 : 92;
    const float foot = phone ? 126 : compact ? 72 : 118;
    const Rect bar{r.x, r.bottom() - foot, r.w, foot};
    const float labelY = bar.y - (compact ? 21 : 29);
    const auto middle = (r.y + head + labelY - 18) * .5f;
    ui.gradient(view.screen, rgb(0x070e1a), rgb(0x050c13));
    const Point center = phone ? Point{r.center().x, (r.y + head + labelY) * .5f + 27}
                               : Point{r.x + r.w * .718f, middle};
    const float span = phone ? std::min(r.w * 1.14f, (labelY - r.y - head - 208) * 1.49f)
                             : std::min(r.w * .72f, (labelY - r.y - head) * 1.93f);
    const Point sun{center.x + flight.tilt.x * 26, center.y + flight.tilt.y * 19};
    sky(app, view.screen, sun, span, flight);

    const float h = phone ? 69 : compact ? 76 : 119;
    const float x = phone ? r.center().x - h * 1.72f : r.x;
    const float y = phone ? r.y + head + 13 : middle - (compact ? 108 : 157);
    wordmark(ui, {x, y}, h * 3.44f);
    const float size = phone ? 20 : compact ? 19 : 26;
    const float descriptionY = y + h + (phone ? 14 : compact ? 17 : 28);
    const auto align = phone ? Align::center : Align::start;
    text(ui, "A C++20 library for game UI.", {r.x, descriptionY, r.w, size + 4}, size, paper, align);
    text(ui, "Desktop, mobile and web.", {r.x, descriptionY + size + 6, r.w, size + 4}, size, quiet,
         align);
    const float ctaY = phone ? labelY - 86 : descriptionY + size * 2 + (compact ? 24 : 44);
    const auto button = Rect{phone ? r.center().x - 163 : r.x, ctaY, 192, compact ? 48.f : 56.f};
    launch(ui, button);
    link(ui, "site.start", "Quick start", {button.right() + 14, button.y, 116, button.h});

    const float nav = r.y + head * .5f;
    ui.polygon({{{r.x, nav + 14}, {r.x + 11, nav - 14}, {r.x + 22, nav - 14}, {r.x + 11, nav + 14}}},
               aqua, rgb(0x37bba9));
    ui.polygon(
        {{{r.x + 15, nav + 14}, {r.x + 26, nav - 14}, {r.x + 34, nav - 14}, {r.x + 23, nav + 14}}},
        paper, aqua);
    if (!phone) {
        text(ui, "OPEN SOURCE  /  MIT", {r.x + 52, nav - 17, 232, 34}, 15, quiet, Align::start, 2);
    }
    link(ui, "site.guide", "Project guide", {r.right() - 236, nav - 22, 136, 44});
    link(ui, "site.github", "GitHub", {r.right() - 86, nav - 22, 86, 44});

    text(ui, "EXPERIMENTS", {r.x, labelY - 16, 180, 32}, 14, quiet, Align::start, 2.6f);
    if (!phone) {
        text(ui, "Orbit    /    4,096 sprites", {r.right() - 360, labelY - 16, 218, 32}, 17, quiet,
             Align::end);
    }
    if (!app.model.paused) {
        boost(ui, sun, span * .18f, flight);
    }
    playback(ui, app, {r.right() - 126, labelY - 22, 126, 44});
    experiments_bar(ui, bar, phone, compact);
}
} // namespace

uint32_t Flight::advance(uint32_t ms) {
    const float k = 1.f - std::exp(-.006f * float(ms));
    tilt.x += (target.x - tilt.x) * k;
    tilt.y += (target.y - tilt.y) * k;
    // Integrate the speed envelope, so a boost advances exactly six extra
    // seconds regardless of frame cadence.
    const auto extra = [](float t) { return uint32_t(6000 * t * t * (3 - 2 * t)); };
    const auto before = extra(progress());
    remaining -= std::min(ms, remaining);
    return ms + extra(progress()) - before;
}

rift::Error home(project::App& lab, rift::Viewport view, const Flight& flight) {
    return rift::compose(lab.ui, view, 1, project::paint::white, [&] { draw(lab, view, flight); });
}
} // namespace site
