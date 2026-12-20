#include "paint.hpp"
#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;

Viewport viewport(int width, int height, Insets safe, float density) {
    if (!(density >= .25f && density <= 16)) {
        return {};
    }
    const auto w = float(width) - safe.left - safe.right, h = float(height) - safe.top - safe.bottom;
    const bool tall = w < 1.13f * h, small = w / density < 1024 || h / density < 570;
    const float dw = tall ? 420 : small ? 820 : 1280;
    const float dh = tall ? 650 : small ? 390 : 685;
    return Viewport::fit(width, height, safe, std::min(w / dw, h / dh));
}

namespace paint {
namespace {
int px(float x) {
    return int(std::round(x));
}
float ramp(int t, int from, int to) {
    return std::clamp(float(t - from) / float(to - from), 0.f, 1.f);
}
float curve(int t, int from, int to) {
    const auto x = ramp(t, from, to);
    return x * x * (3.f - 2.f * x);
}
Stage stage_at(Viewport v, Layout l, bool cinema) {
    const float unit = std::min(v.safe.w / (l.tall   ? 193.f
                                            : cinema ? 242.f
                                                     : 318.f),
                                v.safe.h / (l.tall   ? 282.f
                                            : cinema ? 137.f
                                                     : 174.f));
    const int z = std::clamp(px(unit * v.scale), 1, 256);
    const auto x = std::round(v.safe.center().x * v.scale) / v.scale;
    const auto y = std::round((v.safe.y + v.safe.h * (l.tall   ? (cinema ? .575f : .53f)
                                                      : cinema ? .663f
                                                               : .587f)) *
                              v.scale) /
                   v.scale;
    return {{{x, y}, z, v.scale}, float(z) / v.scale};
}
void sky(Ui& ui, Viewport v, Stage s, int wind) {
    const auto a = s.box(-288, -180, 576, 288);
    ui.gradient(v.screen, rgb(0x14142c), rgb(0x0d0d19));
    if (a.y > v.screen.y) {
        ui.fill({v.screen.x, v.screen.y, v.screen.w, a.y - v.screen.y}, rgb(0x16162f));
    }
    if (a.bottom() < v.screen.bottom()) {
        ui.fill({v.screen.x, a.bottom(), v.screen.w, v.screen.bottom() - a.bottom()}, rgb(0x0d0d19));
    }
    if (a.x > v.screen.x) {
        ui.image({v.screen.x, a.y, a.x - v.screen.x, a.h}, tile(0, 0, 12, 288));
    }
    if (a.right() < v.screen.right()) {
        ui.image({a.right(), a.y, v.screen.right() - a.right(), a.h}, tile(564, 0, 12, 288));
    }
    ui.image(a, background);
    if (s.box(0, -134, 1, 1).y > v.safe.y) {
        // The extra sky visible in portrait continues above the horizon plate.
        for (int i = 0; i < 36; ++i) {
            const auto n = fx::noise(920, uint32_t(i));
            const int x = int(n % 243) - 121, y = -int((n >> 12) % 113) - 123;
            const int t = wind * 1024 / int(wind_ms) + i * 135;
            const float f = fx::wave(t * (2 + i % 4));
            if (f > .1f) {
                ui.fill(s.box(x, y, 1, 1), rgb(0xffdfae, uint8_t(165 * f)));
            }
            if (f > .79f && !(i % 4)) {
                ui.fill(s.box(x - 1, y, 3, 1), rgb(0xffe4cc, 89));
                ui.fill(s.box(x, y - 2, 1, 5), rgb(0xffe4cc, 89));
            }
        }
    }
    // Flicker, drifting cinders and a glint on the floor under each lamp.
    for (int x : {-178, -98, 98, 178}) {
        const int phase = wind * 1024 / int(wind_ms) + x * 11;
        const float f = fx::wave(phase * 7) + .4f * fx::wave(phase * 19);
        ui.image(s.box(x - 20, -43, 40, 40), glow, rgb(0xff7021, uint8_t(135 + 30 * f)));
        ui.image(s.box(x - 23, -5, 46, 10), glow, rgb(0xff7624, uint8_t(99 + 12 * f)));
        for (int j = 0; j < 4; ++j) {
            const int age = (wind + 1680 + j * 420 + x) % 1680;
            int dx = px(4 * fx::wave(age * 1024 / 1680 + j * 312)) + age / 183;
            ui.fill(s.box(x + dx, -27 - age / 58, 1, 1), rgb(0xffbb54, uint8_t((1680 - age) / 7)));
        }
    }
}
struct Duel {
    int t, wind, dir;
    Kind kind;
    fx::Palette color;
    float force;
    explicit Duel(const Model& m)
        : t(int(m.time_ms) - int(contact_ms)), wind(int(m.wind)), dir(m.mirror ? -1 : 1),
          kind(m.kind()), color(m.colors()) {
        force = kind == Kind::critical ? 1
                : kind == Kind::block  ? .70f
                : kind == Kind::impact ? .65f
                : kind == Kind::slash  ? .5f
                                       : 0;
    }
    int camera() const {
        if (t < 0 || t > 144) {
            return 0;
        }
        return dir * px(force * 3.f * (1 - ramp(t, 20, 144)) * fx::cosine(t * 15));
    }
    int hero_x() const {
        if (kind == Kind::heal) {
            return -47;
        }
        const float draw = curve(t, -313, -150) - curve(t, -138, -55);
        const float run = curve(t, -135, -6);
        float distance = 36 * (run - curve(t, 242, 517));
        if (kind == Kind::block) {
            distance = 25 * run - 19 * curve(t, 24, 161) - 6 * curve(t, 224, 370);
        }
        if (kind == Kind::impact) {
            distance = 35 * (curve(t, -92, -9) - curve(t, 80, 286));
        }
        if (kind == Kind::critical) {
            distance = 37 * run + 8 * curve(t, 64, 125) - 45 * curve(t, 283, 532);
        }
        if (kind == Kind::miss) {
            distance = 27 * (run - curve(t, 186, 393));
        }
        return -47 + px(distance - 6 * draw);
    }
    int hero_y() const {
        if (kind == Kind::critical) {
            return -px(10 * fx::wave(px(ramp(t, -92, 119) * 512)));
        }
        if (kind == Kind::block) {
            return -px(4 * fx::wave(px(ramp(t, 33, 158) * 512)));
        }
        return 0;
    }
    struct PoseKey {
        int until_ms, frame;
    };
    template <size_t N> int run(const PoseKey (&track)[N], int idle) const {
        for (const auto& key : track) {
            if (t < key.until_ms) {
                return key.frame;
            }
        }
        return idle;
    }
    int form() const {
        const int idle = wind / 336 % 2;
        if (kind == Kind::heal) {
            if (t >= -220 && t < 555) {
                return t < -125 || t > 485 ? 11 : 10;
            }
            return idle;
        }
        if (t < -300 || t >= 600) {
            return idle;
        }
        // Signed times measured from contact. The heavy cut reverses
        // direction on its second stroke before the swordsman lands.
        static constexpr PoseKey strike[]{{-111, 2}, {-58, 3}, {-25, 5}, {99, 6}, {154, 7}, {300, 2}};
        static constexpr PoseKey recoil[]{{85, 8}, {152, 9}, {255, 11}, {369, 2}};
        static constexpr PoseKey heavy[]{{-30, 5}, {18, 6},  {55, 7},  {88, 8},  {112, 7},
                                         {141, 6}, {322, 5}, {409, 4}, {487, 3}, {556, 2}};
        static constexpr PoseKey whiff[]{{-17, 6}, {68, 7}, {142, 8}, {245, 9}, {320, 11}, {427, 2}};
        static constexpr PoseKey cut[]{{-192, 2}, {-126, 3}, {-67, 4},  {-23, 5},  {46, 6},  {100, 7},
                                       {205, 8},  {300, 9},  {390, 10}, {482, 11}, {540, 2}, {600, 1}};
        if (kind == Kind::impact) {
            return run(strike, idle);
        }
        if (kind == Kind::block && t >= 25) {
            return run(recoil, idle);
        }
        if (kind == Kind::critical && t >= -74) {
            return run(heavy, idle);
        }
        if (kind == Kind::miss && t >= -51) {
            return run(whiff, idle);
        }
        return run(cut, idle);
    }
    int response() const {
        if (kind == Kind::dodge && t >= -105 && t < 460) {
            return t < -44 || t >= 292 ? 5 : 6;
        }
        if (kind == Kind::block && t >= -101 && t < 389) {
            return 4;
        }
        if (kind == Kind::miss && t >= -81 && t < 332) {
            return t < -18 || t >= 221 ? 5 : 7;
        }
        if (kind == Kind::heal && t >= -185 && t < 715) {
            return 8;
        }
        if (force > 0 && t >= 0 && t < 367) {
            return t < 142 ? 2 : 3;
        }
        return (wind + 147) / 336 % 2;
    }
    int dx() const {
        if (kind == Kind::dodge) {
            return px(31 * (curve(t, -53, 102) - curve(t, 263, 532)));
        }
        if (kind == Kind::miss) {
            return px(7 * (curve(t, -53, 63) - curve(t, 204, 380)));
        }
        if (kind == Kind::block) {
            return px(4 * (curve(t, 0, 54) - curve(t, 112, 270)));
        }
        if (kind == Kind::critical) {
            return px(13 * curve(t, 0, 70) + 9 * curve(t, 77, 150) - 22 * curve(t, 212, 535));
        }
        return px(force * 16 * (curve(t, 0, 90) - curve(t, 167, 513)));
    }
    int dy() const {
        if (kind == Kind::dodge) {
            return px(-11 * fx::wave(px(ramp(t, -26, 227) * 512)));
        }
        if (kind == Kind::heal) {
            return px(-4 * fx::wave(px(ramp(t, -88, 721) * 512)));
        }
        if (kind == Kind::critical) {
            return px(-7 * fx::wave(px(ramp(t, 3, 180) * 512)));
        }
        return 0;
    }
};
void leaves(Ui& ui, Stage s, const Duel& d) {
    // Closed-form wind lets pause, replay and a direct jump to contact agree.
    for (int i = 0; i < 74; ++i) {
        const auto n = fx::noise(159, uint32_t(i));
        const int u = (int(n % wind_ms) + d.wind) % int(wind_ms);
        const int angle = u * 1024 / int(wind_ms) + i * 93;
        const int x = int((n >> 12) % 451) - 259 + u / 83 + px(8 * fx::wave(3 * angle));
        const int y = -145 + u / 44 + px(6 * fx::cosine(angle * 4));
        if (y > 2 || (y > -53 && x > -80 && x < 80)) {
            continue;
        }
        const bool flat = fx::wave(angle * 5) < 0;
        const auto ink = i % 7 == 0 ? 0xffbb42u : i % 3 ? 0xfa4723u : 0xd01d32u;
        if (i % 4 == 0) {
            ui.image(s.box(x - 2, y - 2, 5, 4), tile(623 + i % 3 * 7, 48, 5, 4), rgb(ink, 229));
        } else {
            ui.fill(s.box(x, y, flat ? 2 : 1, flat ? 1 : 2), rgb(ink, 197));
        }
    }
    // Disturb only leaves near the contact point. Kick out, tumble, settle.
    const float time = ramp(d.t, 0, 760);
    for (int i = 0; i < 42; ++i) {
        const auto n = fx::noise(15, uint32_t(i));
        int x = int(n % 357) - 178, y = int((n >> 8) % 17) - 4;
        const int distance = x - 32 * d.dir;
        const float push = d.force * std::max(0.f, 1.f - float(std::abs(distance)) / 81.f);
        const float age = std::clamp(time * (1.3f + .1f * float(i % 7)), 0.f, 1.f);
        const float flight = 4 * age * (1 - age);
        const int lift = px(float(18 + (n >> 16) % 37) * push * flight);
        y -= lift;
        x += px((distance < 0 ? -29.f : 29.f) * push * flight * age * 2);
        const bool hot = lift > 3 && age < .42f;
        const auto hue = hot ? d.color.pale : i % 4 ? 0xc7371au : 0xfb8031u;
        ui.fill(s.box(x, y, lift > 0 ? 1 : 2, lift > 0 ? 2 : 1), rgb(hue, 211));
        if (i % 3 == 0) {
            ui.fill(s.box(x - 1, y - 1, 2, 1), rgb(hot ? d.color.bright : 0x761a28));
        }
    }
}
void actors(Ui& ui, Stage s, const Duel& d) {
    const int dir = d.dir, man = d.hero_x(), guard = 32 + d.dx(), y = d.dy();
    const auto pose = Pose{.flip_x = dir < 0};
    auto shadow = [&](int x, int w, int opacity) {
        ui.image(s.box(dir * x - w, 0, 2 * w, 10), glow, rgb(0x050312, uint8_t(opacity)));
        ui.image(s.box(dir * x - w * 2 / 3, 1, w * 4 / 3, 5), glow, rgb(0x09051c, uint8_t(opacity)));
    };
    shadow(man, 38, 230 + d.hero_y() * 8);
    shadow(guard, 40, 230 + y * 9);
    if (d.kind != Kind::heal && d.t >= -132 && d.t < 296) {
        // A short tail of dust runs along the deck, below both fighters.
        for (int i = 0; i < 17; ++i) {
            const float u = ramp(d.t, -132 + i * 7, 133 + i * 8);
            if (u <= 0 || u >= 1) {
                continue;
            }
            const int x = -54 - px(float(15 + i % 6 * 4) * u) + i * 2;
            const int lift = px(float(3 + i % 5) * 4 * u * (1 - u));
            ui.fill(s.box(dir * x, 4 - lift, 2 + i % 4, 1 + i % 2),
                    rgb(i % 3 ? 0xff9e50 : 0xffdf84, uint8_t(133 * (1 - u))));
        }
    }
    const int form = d.form(), response = d.response();
    const auto hero = tile(form % 6 * 120, 288 + form / 6 * 72, 120, 72);
    const auto sentinel = tile(response * 80, 432, 80, 72);
    auto hero_box = [&](int x) {
        return s.box(dir * x - (dir > 0 ? 68 : 51), -63 + d.hero_y(), 120, 72);
    };
    auto guard_box = [&](int x) { return s.box(dir * x - (dir > 0 ? 40 : 39), -63 + y, 80, 72); };
    if (d.kind != Kind::heal && d.t >= -110 && d.t < 62) {
        const auto a = uint8_t(93 * (1 - ramp(d.t, -55, 62)));
        ui.sprite(hero_box(man - 18), hero, pose, rgb(d.color.bright, uint8_t(a / 2)));
        ui.sprite(hero_box(man - 10), hero, pose, rgb(d.color.pale, a));
    }
    ui.sprite(hero_box(man), hero, pose);
    if (d.kind == Kind::dodge && d.t >= -24 && d.t < 302) {
        for (int i = 0; i < 4; ++i) {
            const auto a = uint8_t((36.f + float(i) * 31) * (1 - ramp(d.t, 140, 302)));
            ui.sprite(guard_box(32 + d.dx() * i / 4), sentinel, pose, rgb(d.color.bright, a));
        }
    }
    const auto b = guard_box(guard);
    if (d.force > 0 && d.t >= 0 && d.t < 142) {
        const auto rim = tile(580 + (response == 4 ? 86 : 0), 180, 80, 72);
        ui.sprite(b.shifted(float(-2 * dir) * s.cell, 0), rim, pose,
                  rgb(d.color.bright, uint8_t(215 * (1 - ramp(d.t, 38, 142)))));
    }
    ui.sprite(b, sentinel, pose);
    if (d.force > 0 && d.t >= 0 && d.t < 80) {
        const auto hit = tile(580 + (response == 4 ? 86 : 0), 180, 80, 72);
        ui.sprite(b, hit, pose, rgb(d.color.pale, uint8_t(158 * (1 - ramp(d.t, 9, 80)))));
    }
}
Counts duel(App& app, Viewport v, Stage stage) {
    const auto& m = app.model;
    auto& ui = app.ui;
    const Duel d(m);
    const auto s = stage.shift(d.camera(), 0);
    sky(ui, v, s, d.wind);
    const auto effect = combat::sample(app.scratch, m.cue());
    Counts counts;
    counts.add(effect);
    const int x = (32 + (d.kind == Kind::dodge ? d.dx() / 3 : 0)) * d.dir;
    const int y = d.kind == Kind::miss ? -17 : d.kind == Kind::dodge ? 3 + d.dy() / 2 : 3;
    const auto anchor = s.shift(x, y).grid;
    if (d.t >= 0 && d.t < 320 && d.force > 0) {
        const float bounce = d.force * (1 - ramp(d.t, 18, 320));
        ui.image(s.box(x - 87, -6, 174, 20), glow, rgb(d.color.mid, uint8_t(174 * bounce)));
        ui.image(s.box(98 * d.dir - 35, -58, 70, 70), glow, rgb(d.color.bright, uint8_t(98 * bounce)));
    }
    leaves(ui, s, d);
    fx::draw(ui, effect.ground(), anchor, glow);
    actors(ui, s, d);
    fx::draw(ui, effect.body(), anchor, glow);
    fx::draw(ui, effect.front(), anchor, glow);
    return counts;
}
// Pack the stress test around the actual available pixels, including the
// extra space above the controls on a phone in landscape orientation.
struct CrowdGrid {
    int columns = 1, pixels = 1, eighths = 8;
    float w = 0, h = 0;
    CrowdGrid(Rect area, float scale, int count) {
        float best = 0;
        for (int n = 1; n <= count; n *= 2) {
            const auto width = area.w / float(n), height = area.h / float(count / n);
            const auto fit = std::min(width / 76, height / 74) * scale;
            if (fit > best) {
                best = fit;
                w = width;
                h = height;
                columns = n;
            }
        }
        if (best < 1) {
            eighths = std::clamp(int(best * 8), 1, 7);
        } else {
            pixels = std::clamp(int(best), 1, 256);
        }
    }
    // Keep one-pixel accents visible when the whole grid cannot fit at 1:1.
    int snap(int n) const { return (n * eighths + 4) >> 3; }
    void draw(Ui& ui, Stage s, std::span<const fx::Mark> layer) const {
        if (eighths == 8) {
            return fx::draw(ui, layer, s.grid, glow);
        }
        for (const auto& m : layer) {
            const int x = snap(m.x), y = snap(m.y);
            const auto box =
                s.box(x, y, std::max(1, snap(m.x + m.w) - x), std::max(1, snap(m.y + m.h) - y));
            const auto color = rgb(m.rgb, m.alpha);
            if (m.light) {
                ui.image(box, glow, color);
            } else {
                ui.fill(box, color);
            }
        }
    }
};
Counts crowd(App& app, Viewport v, Layout l, Stage scene) {
    auto& ui = app.ui;
    const auto& m = app.model;
    sky(ui, v, scene, int(m.wind));
    ui.fill(v.screen, rgb(0x090923, 203));
    const auto area = m.cinema ? v.safe.inset(12) : l.arena;
    const int count = int(loads[m.load]);
    const CrowdGrid grid{area, v.scale, count};
    const float cell = float(grid.pixels) / v.scale;
    const uint32_t cap = count == 16 ? combat::full_marks : combat::compact_marks;
    Counts counts;
    combat::Group group{app.scratch, m.cue(), {.marks = cap}};
    for (int i = 0; i < count; ++i) {
        const auto x = area.x + (float(i % grid.columns) + .5f) * grid.w;
        const auto y = area.y + (float(i / grid.columns) + .5f) * grid.h;
        const Point p{std::round(x * v.scale) / v.scale,
                      std::round(y * v.scale) / v.scale + float(grid.snap(26)) * cell};
        const Stage s{{p, grid.pixels, v.scale}, cell};
        const auto sample = group.sample(fx::noise(41, uint32_t(i)));
        counts.add(sample);
        grid.draw(ui, s, sample.ground());
        ui.sprite(s.box(grid.snap(-32), grid.snap(-62), grid.snap(64), grid.snap(64)), crowd_guard,
                  {.flip_x = m.mirror}, rgb(0xffffff, 161));
        grid.draw(ui, s, sample.body());
        grid.draw(ui, s, sample.front());
    }
    return counts;
}
} // namespace
} // namespace paint
Error App::render(Viewport v) {
    Counts next;
    const auto status = compose(ui, v, 1, paint::white, [&] {
        const auto l = paint::layout(v);
        const auto s = paint::stage_at(v, l, model.cinema);
        next = model.load ? paint::crowd(*this, v, l, s) : paint::duel(*this, v, s);
        if (next.omitted) {
            ui.reject(Error::quad_overflow);
        }
        paint::hud(ui, model, next, fps(), v, l);
    });
    if (status == Error::ok) {
        counts = next;
    }
    return status;
}
} // namespace project
