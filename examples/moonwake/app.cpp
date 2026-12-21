#include "project.hpp"
#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;
namespace {
constexpr float shoreline = 517.f / 941.f;
constexpr uint16_t sky = 1, lake = 2, terrain = 3, spirit = 4, reflection = 5, echo = 6;
constexpr uint32_t magic[]{0x4de9ff, 0xff551a, 0xc25aff, 0xfeffff};

float pulse(float t) {
    return .5f + .5f * std::sin(t);
}
float unit(uint32_t x) {
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return float((x ^ (x >> 16)) & 65535) / 65535;
}
Point at(Rect r, float x, float y) {
    return {r.x + r.w * x, r.y + r.h * y};
}
Rect grounded(Point feet, float size, float ratio = 1.f) {
    return {feet.x - size * .5f, feet.y - size * ratio, size, size * ratio};
}
uint8_t opacity(float alpha) {
    return uint8_t(std::clamp(alpha, 0.f, 1.f) * 255 + .5f);
}

struct Stage {
    Rect screen, cover;
    bool tall;
    float w, h, u, horizon, left, right, time;
    Rect valley, water, home, shore, tower, actor, post;
    Point lens, tide, wisp, wake, moon;
    float age, power, flicker;

    Stage(Viewport v, const Model& m, bool aiming, Point preview)
        : screen(v.screen), tall(screen.w < screen.h * 1.02f), w(screen.w), h(screen.h),
          u(tall ? std::min(w / 640, h / 820) : std::min(w / 1120, h / 720)),
          horizon(tall ? h * .405f + v.safe.y * .35f : h * .495f), left(horizon + (tall ? 70 : 75) * u),
          right(horizon + (tall ? 258 : 145) * u), time(float(m.ms) * .001f) {
        if (!m.hidden) {
            const auto dock = control_dock(v.safe);
            // The dock has 12-point beveled corners. Leave those and a
            // margin for rounding outside the opaque rectangle.
            cover = dock.inset({13, 2, 13, 2});
        }
        // The top of the lunar disc is 19% down the sky texture. Give the
        // header and the device cutout their own space on narrow screens.
        const bool narrow = tall && v.safe.w < 520;
        const float gap =
            narrow ? std::clamp((v.safe.y + 66 - horizon * .19f) / .81f, 0.f, horizon * .45f) : 0;
        const float bw = std::max(w, (horizon - gap) * 1672 / 517);
        const float bh = std::min(bw * 517 / 1672, narrow ? horizon - gap : horizon * 1.12f);
        valley = {(w - bw) * .5f, horizon - bh, bw, bh + .5f};
        water = {valley.x, horizon, bw, h - horizon};
        moon = at(valley, .5f, 194.f / 517);
        const float shoreWidth = (tall ? 452 : 685) * u;
        const float homeWidth = (tall ? 337 : 570) * u;
        home = {w * (tall ? .21f : .156f) - homeWidth * .53f, left - homeWidth * .272f, homeWidth,
                homeWidth / 3};
        shore = {w * (tall ? .815f : .852f) - shoreWidth * .47f, right - shoreWidth * .27f, shoreWidth,
                 shoreWidth / 3};
        tower = grounded(at(home, .57f, .53f), (tall ? 150 : 221) * u, 784.f / 711);
        lens = at(tower, .223f, .249f);
        const float size = (tall ? 198 : 242) * u;
        actor = grounded(at(shore, .375f, .591f), size, .97f + .014f * std::sin(time * 2.5f));
        post = grounded(at(shore, .623f, .401f), (tall ? 102 : 143) * u);
        tide = at(post, .595f, .457f);
        age = aiming ? 0 : float(m.age) * .001f;
        const float k = std::clamp((age - 5.2f) / 2.f, 0.f, 1.f);
        const float drift = k * k * (3 - 2 * k);
        const Point idle{w * (.486f + .171f * std::sin(time * .67f - .55f)),
                         horizon + u * ((tall ? 96.f : 40.f) + 32 * std::sin(time * 1.23f))};
        Point aim = aiming ? preview : Point{float(m.x) * .0001f, float(m.y) * .0001f};
        wisp = {std::lerp(aim.x * w, idle.x, drift), std::lerp(aim.y * h, idle.y, drift)};
        wake = {aim.x * w, std::max(horizon + 12 * u, aim.y * h)};
        power = 1.35f + .14f * pulse(time * 4) + 2.5f * std::exp(-age * 3.7f);
        flicker = .92f + .07f * pulse(time * 7) + .13f * pulse(time * 13);
    }
};

void bind(Ui& ui, const Model& m, const Stage& s) {
    const float u = s.u;
    const auto c = rgb(magic[m.aura]);
    const auto center = at(s.actor, .46f, .61f);
    Parameters p{{
        {s.time, float(m.light), float(m.water), float((m.aura + 1) % 4)},
        {u, s.horizon / u, s.h / u, s.w / u},
        {s.lens.x / u, s.lens.y / u, .19f * std::sin(s.time * .72f) + .011f, s.flicker},
        {s.wisp.x / u, s.wisp.y / u, s.power, s.age},
        {center.x / u, center.y / u, s.tide.x / u, s.tide.y / u},
        {float(c.r) / 255, float(c.g) / 255, float(c.b) / 255, m.aura == 3 ? 0.f : 1.f},
        {s.wake.x / u, s.wake.y / u, std::clamp(1 - s.age / 2.f, 0.f, 1.f), s.moon.x / u},
        {},
    }};
    std::array table{Material{1, p}, Material{2, p}, Material{1, p},
                     Material{3, p}, Material{3, p}, Material{3, p}};
    table[sky - 1].params[7] = {1, s.moon.x / u, s.moon.y / u, s.valley.h * .39f / u};
    // Water and reflected sprites can skip work behind the dock. Pack its
    // top left into unused components and the bottom right into param[7].zw.
    // All four bounds are zero with the HUD hidden.
    const float x = s.cover.x / u, y = s.cover.y / u;
    const float right = s.cover.right() / u, bottom = s.cover.bottom() / u;
    auto& water = table[lake - 1].params;
    water[0][3] = x;
    water[1][3] = y;
    water[7] = {s.left / u, s.right / u, right, bottom};
    table[spirit - 1].params[7] = {1, 0, 0, 0};
    for (const auto id : {reflection, echo}) {
        table[id - 1].params[1] = {u, x, y, 0};
    }
    table[reflection - 1].params[7] = {0, 1, right, bottom};
    table[echo - 1].params[7] = {1, 1, right, bottom};
    ui.materials(App::shaders.size(), table);
}

void glimmer(Ui& ui, Point p, float r, uint32_t hue, float a) {
    ui.image(centered(p, r, r), halo, rgb(hue, opacity(a)));
}
void diamond(Ui& ui, Point p, float w, float h, Color c) {
    ui.polygon({{{p.x, p.y - h}, {p.x + w, p.y}, {p.x, p.y + h}, {p.x - w, p.y}}}, c, c);
}
void motes(Ui& ui, Point center, float width, float height, float time, float u, uint32_t hue,
           uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const float k = time * (.09f + unit(i + 12) * .24f) + unit(i + 642);
        const float age = k - std::floor(k), a = std::sin(age * 3.14159265f);
        const Point p{center.x + width * (unit(i + 9) - .5f) + 10 * u * std::sin(k * 8 + float(i)),
                      center.y - height * age};
        const float r = (1 + unit(i + 120) * 2.4f) * u;
        glimmer(ui, p, r * 6, hue, a * .51f);
        diamond(ui, p, r * .69f, r, rgb(hue, opacity(a)));
        if (i % 5 == 0) {
            diamond(ui, p, r * 2, r * .5f, rgb(0xfffbe1, opacity(a)));
            diamond(ui, p, r * .43f, r * 2.5f, rgb(0xfffbe1, opacity(a)));
        }
    }
}

void landscape(Ui& ui, const Stage& s, const Model& m) {
    const float u = s.u;
    const bool light = m.light && !m.compare, wet = m.water && !m.compare;
    const bool spell = m.aura != 3 && !m.compare;
    const auto color = magic[m.aura];
    const auto page = uint16_t(9 + m.companion);
    // Skip custom programs for inactive layers. Still water can receive light
    // and an unlit companion can keep its sprite effect.
    const auto slot = [&](uint16_t id) {
        const bool active = light || (id == lake && wet) || (id == spirit && spell);
        return uint16_t(active ? id : 0);
    };
    // Keep the moon circular even on ultrawide displays. Only the mountain
    // ranges, outside the middle third, expand to fill the extra space.
    const auto background = [&](Rect box, float y, float height, uint16_t id) {
        ui.use_material(slot(id));
        const float width = s.valley.h * 1672 / 517;
        if (width >= box.w) {
            ui.image(box, {2, {0, y, 1, height}});
            return;
        }
        const float middle = width / 3, side = (box.w - middle) * .5f;
        const auto strip = [&](float x, float w, float start) {
            ui.image({box.x + x, box.y, w, box.h}, {2, {start, y, 1.f / 3, height}});
        };
        strip(0, side, 0);
        strip(side, middle, 1.f / 3);
        strip(side + middle, side, 2.f / 3);
    };
    if (s.valley.y > 0) {
        background({s.valley.x, 0, s.valley.w, s.valley.y + .5f}, 0, 1.f / 941, sky);
    }
    background(s.valley, 0, shoreline, sky);
    background(s.water, shoreline, 1 - shoreline, lake);
    ui.use_material(0);

    // Draw each shoreline twice. Reflections use the same source and pose as
    // their subject, compressed below the waterline and clipped to the lake.
    const auto paint = [&](bool mirror) {
        const auto place = [&](Rect r, uint16_t id, float line, Color tint = {}, bool flip = false,
                               bool animal = false) {
            if (mirror) {
                const float compression = .52f;
                r.y = line + (line - r.bottom()) * compression;
                r.h *= compression;
                tint.a = uint8_t(uint32_t(tint.a) * (animal ? 148u : 115u) / 255);
                ui.use_material(animal ? echo : reflection);
                Clip clip(ui, {0, line, s.w, s.h - line});
                ui.sprite(r, {id}, {.flip_x = flip, .flip_y = true}, tint);
            } else {
                ui.use_material(slot(animal ? spirit : terrain));
                ui.sprite(r, {id}, {.flip_x = flip}, tint);
            }
        };
        const auto tree = [&](Rect base, float line, float x, float y, float height, uint32_t tint) {
            place(grounded(at(base, x, y), height * u, 1.13f), 5, line, rgb(tint));
        };
        const float f = s.tall ? .72f : 1.f;
        tree(s.home, s.left, .25f, .48f, 268 * f, 0x5378af);
        tree(s.home, s.left, .37f, .42f, 291 * f, 0x99bdcc);
        tree(s.home, s.left, .76f, .45f, 181 * f, 0x83a6c6);
        tree(s.home, s.left, .87f, .50f, 131 * f, 0x98c5e8);
        place(s.home, 3, s.left, {}, true);
        place(s.tower, 4, s.left);
        tree(s.home, s.left, .21f, .62f, 237 * f, 0x7ba8d4);
        tree(s.home, s.left, .312f, .615f, 154 * f, 0xbfddd7);
        for (int i = 0; i < 4; ++i) {
            place(grounded(at(s.home, .69f + float(i) * .061f, .535f),
                           (36 + 20 * unit(uint32_t(i))) * f * u),
                  7, s.left);
        }
        tree(s.shore, s.right, .76f, .426f, 352 * f, 0x416596);
        tree(s.shore, s.right, .845f, .433f, 383 * f, 0x648fac);
        tree(s.shore, s.right, .64f, .39f, 261 * f, 0x5977a4);
        place(grounded(at(s.shore, .724f, .445f), 222 * f * u, 1.25f), 6, s.right, rgb(0xd58eac));
        place(s.shore, 3, s.right);
        place(s.post, 8, s.right);
        for (int i = 0; i < 6; ++i) {
            place(grounded(at(s.shore, .571f + float(i) * .056f, .519f + .05f * unit(uint32_t(i))),
                           (47 + 37 * unit(uint32_t(i + 12))) * f * u),
                  7, s.right);
        }
        if (!mirror) {
            ui.use_material(0);
            ui.image(centered(at(s.actor, .48f, .908f), s.actor.w, s.actor.h * .27f), halo,
                     rgb(0x00051a, 242));
            if (spell) {
                glimmer(ui, at(s.actor, .5f, .55f), s.actor.w * 1.55f, color, .28f);
            }
        }
        place(s.actor, page, s.right, {}, m.companion == 1, true);
        ui.use_material(0);
    };
    if (wet) {
        paint(true);
    }
    paint(false);
    if (light) {
        glimmer(ui, s.lens, 176 * u, 0xff8015, .39f * s.flicker);
        glimmer(ui, s.lens, 73 * u, 0xffbc32, .51f * s.flicker);
        glimmer(ui, s.lens, 22 * u, 0xffed96, .87f);
        glimmer(ui, s.tide, 121 * u, 0x29ffe4, .43f);
        glimmer(ui, s.tide, 42 * u, 0x4dfffb, .51f);
        motes(ui, at(s.home, .54f, .62f), s.home.w * .81f, 146 * u, s.time, u, 0xffcc63, 30);
    }
    if (spell) {
        motes(ui, at(s.actor, .49f, 1.f), s.actor.w * 1.2f, s.actor.h, s.time * 1.75f, u, color, 39);
    }
    if (light) {
        const auto p = s.wisp;
        glimmer(ui, p, 122 * u, 0xffaf24, .31f);
        glimmer(ui, p, 53 * u, 0xffb526, .64f);
        const float r = u * (6.2f + 1.9f * pulse(5 * s.time));
        diamond(ui, p, r * 1.05f, r * 1.8f, rgb(0xffb533));
        diamond(ui, p, r * .7f, r * 1.38f, rgb(0xfffece));
        diamond(ui, p, r * 2.43f, r * .31f, rgb(0xfff5b9));
        motes(ui, {p.x, p.y + 14 * u}, 57 * u, 83 * u, s.time * 2, u, 0xffce56, 16);
    }
}

} // namespace

Viewport viewport(int w, int h, Insets inset, float density) {
    const float width = float(w) - inset.left - inset.right;
    const float height = float(h) - inset.top - inset.bottom;
    if (!(width > 0 && height > 0 && density > 0) || !std::isfinite(density)) {
        return {};
    }
    const bool tall = width < height * 1.02f;
    const float high = std::min(width / (tall ? 380 : 840), height / (tall ? 560 : 460));
    const float low = std::min(width / (tall ? 580 : 1280), height / (tall ? 840 : 720));
    return Viewport::fit(w, h, inset, std::clamp(density, low, high));
}
Error App::render(Viewport v) {
    return compose(ui, v, uint16_t(pages.size()), white, [&] {
        const auto control =
            ui.control("cast", "Cast a light and send out a ripple", v.screen, Role::target);
        const Stage stage(v, model, ui.captured().view() == "cast", preview);
        if (!model.compare && (model.light || model.water || model.aura != 3)) {
            bind(ui, model, stage);
        }
        landscape(ui, stage, model);
        if (control.focused) {
            ui.stroke(v.safe.inset(5), 2, rgb(0xffdc8c));
        }
        hud(ui, v, model);
    });
}
} // namespace project
