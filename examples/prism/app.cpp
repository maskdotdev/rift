#include "project.hpp"
#include <algorithm>
#include <cmath>

namespace project {
using namespace rift;

Viewport viewport(int width, int height, Insets insets, float density) {
    const float w = float(width) - insets.left - insets.right;
    const float h = float(height) - insets.top - insets.bottom;
    if (!(w > 0 && h > 0 && density > 0) || !std::isfinite(density)) {
        return {};
    }
    const bool wide = w > h * 1.20f;
    const auto lo = std::min(w / (wide ? 1280 : 560), h / (wide ? 760 : 920));
    const auto hi = std::min(w / (wide ? 732 : 340), h / (wide ? 378 : 620));
    return Viewport::fit(width, height, insets, std::clamp(density, lo, hi));
}

Layout::Layout(Rect safe) {
    narrow = safe.w < 720 || (safe.w < 820 && safe.h >= 580);
    short_view = !narrow && (safe.h < 580 || safe.w < 900);
    const float depth = narrow ? 226.f : short_view ? 124.f : 164.f;
    dock = {safe.x, safe.bottom() - depth, safe.w, depth};
    field = {safe.x, safe.y, safe.w, safe.h - depth};
    center = {field.center().x, field.y + field.h * .474f};
    size = std::min(field.h * .485f, field.w * .54f);
    waterline = field.y + field.h * .612f;
    // The moon starts 19% down the sky. Keep the toolbar clear of it even
    // when a camera cutout pushes the controls down the portrait display.
    sky_top = narrow ? std::clamp((safe.y + 65 - .19f * waterline) / .81f, 0.f, waterline * .45f) : 0.f;
}

namespace {
constexpr float turn = 6.28318530718f;
constexpr float horizon = 517.f / 941;
constexpr Image lake{2, {0, horizon, 1, 1 - horizon}};
constexpr float phase(uint32_t ms, uint32_t period) {
    return float(ms % period) / float(period);
}
Color opacity(Color c, uint8_t a) {
    c.a = a;
    return c;
}

using Table = Kit::Table<4>;
float dissolve(uint32_t ms) {
    return .43f + .29f * std::sin(turn * phase(ms, 4000));
}

uint16_t sprite_effect(Table& table, const Model& m, Rect uv) {
    const auto& c = colors[m.color];
    switch (m.effect) {
    case Effect::aura:
        return table.add(fx::Aura{uv, c.light, m.effect_ms});
    case Effect::outline:
        return table.add(fx::Outline{uv, c.light, uv.h * 7});
    case Effect::shine:
        return table.add(fx::Shine{uv, c.light, phase(m.effect_ms + 880, 2000), .18f});
    case Effect::flash: {
        const float pulse = .5f + .5f * std::cos(turn * phase(m.effect_ms, 2400));
        return table.add(fx::Flash{c.light, .08f + .65f * pulse * pulse * pulse});
    }
    case Effect::dissolve:
        return table.add(fx::Dissolve{uv, c.light, dissolve(m.effect_ms)});
    case Effect::duotone:
        return table.add(fx::Duotone{c.shadow, c.light});
    }
    return {};
}

struct Slots {
    uint16_t sky = 0, water = 0, reflection = 0, sprite = 0;
};

Slots materials(Ui& ui, const Layout& l, const Model& m, Point light, Image subject) {
    if (m.original) {
        return {};
    }
    const auto color = colors[m.color].light;
    const auto r = l.size;
    Table table;
    Slots slots;
    if (m.lights) {
        const auto moon = Point{l.center.x, std::lerp(l.sky_top, l.waterline, .375f)};
        fx::Lighting rig{.ambient = rgb(0x788dc3)};
        rig.lights[0] = {moon, r * .61f, rgb(0xffc78b, 131)};
        rig.lights[1] = {l.center, r * .93f, opacity(color, 100)};
        rig.lights[2] = {light, r * 1.10f, opacity(color, 196)};
        slots.sky = table.add(rig);
    }
    if (m.water) {
        const Point contact{light.x, std::max(light.y, l.waterline + 6)};
        const fx::Ripple ripple{contact, r * 1.4f, m.age};
        slots.water = table.add(fx::Water{lake.uv, m.ms, 1, opacity(color, 180), ripple});
        slots.reflection = table.add(fx::Water{subject.uv, m.ms, .83f, rgb(0, 0), ripple});
    }
    slots.sprite = sprite_effect(table, m, subject.uv);
    table.bind(ui);
    return slots;
}

void sparkle(Ui& ui, Point p, float r, Color ink) {
    const auto star = [&](float w, float h) {
        ui.polygon({{{p.x - w, p.y}, {p.x, p.y - h}, {p.x + w, p.y}, {p.x, p.y + h}}}, ink, ink);
    };
    star(r, .18f * r);
    star(.18f * r, r * 1.38f);
}

// A single five-degree step builds the whole dial at compile time.
constexpr auto dial = [] {
    std::array<Point, 72> points{};
    Point p{1, 0};
    for (auto& point : points) {
        point = p;
        p = {p.x * .996194698f - p.y * .087155743f, p.y * .996194698f + p.x * .087155743f};
    }
    return points;
}();

void ellipse(Ui& ui, Point center, float radius, float depth, float width, Color color) {
    Point previous{center.x + radius, center.y};
    for (size_t i = 1; i <= dial.size(); ++i) {
        const auto p = dial[i % dial.size()];
        const Point next{center.x + p.x * radius, center.y + p.y * depth};
        ui.line(previous, next, width, color);
        previous = next;
    }
}

void orbit(Ui& ui, const Layout& l, const Model& m) {
    const auto c = l.center;
    const auto color = colors[m.color].light;
    const float d = l.size;
    const auto disk = [&](Image image, float s, Color ink) {
        ui.image(centered(c, d * s, d * s), image, ink);
    };
    disk(glow, 1.9f, opacity(color, 95));
    disk(glow, 1.22f, opacity(color, 147));
    disk(ring, 1.31f, opacity(color, 49));
    ellipse(ui, c, .613f * d, .613f * d, 1.35f, opacity(color, 170));
    const float angle = turn * (phase(m.ms, 24000) + .019f);
    const Point axis{std::cos(angle), std::sin(angle)};
    for (size_t i = 0; i < 36; ++i) {
        const auto v = dial[i * 2];
        const Point dir{v.x * axis.x - v.y * axis.y, v.y * axis.x + v.x * axis.y};
        const auto on = [&](float radius) {
            return Point{c.x + dir.x * d * radius, c.y + dir.y * d * radius};
        };
        const auto ink = i % 3 == 0 ? rgb(0xffe9b1, 212) : opacity(color, 187);
        if (i % 9 == 0) {
            const auto p = on(.613f);
            ui.image(centered(p, .17f * d, .17f * d), glow, opacity(color, 192));
            sparkle(ui, p, .031f * d, ink);
        } else {
            ui.line(on(.59f), on(i % 3 == 0 ? .63f : .602f), 1.5f, ink);
        }
    }
    for (int i = 0; i < 54; ++i) {
        const float a = turn * float(i) * .618034f;
        const float t = phase(m.ms + uint32_t(i) * 1397, 6000);
        const float fade = std::sin(t * 3.14159265f);
        const Point p{c.x + d * (.79f * std::cos(a) + .08f * std::sin(turn * t)),
                      c.y + d * (.56f - 1.12f * t + .13f * std::sin(a))};
        const auto ink = i % 3 == 0 ? rgb(0xffe9a8) : color;
        const auto radius = (i % 7 == 0 ? .022f : .009f) * d * fade;
        ui.image(centered(p, radius * 6, radius * 6), glow, opacity(ink, uint8_t(140 * fade)));
        sparkle(ui, p, radius, opacity(ink, uint8_t(250 * fade)));
    }
}

void scene(Ui& ui, Viewport v, const Layout& l, const Model& m, Point aim) {
    const auto actor = subjects[m.subject].image;
    const auto color = colors[m.color].light;
    const Point light{l.field.x + aim.x * l.field.w, l.field.y + aim.y * l.field.h};
    const auto w = v.screen.w;
    const float y = l.waterline;
    const auto slots = materials(ui, l, m, light, actor);
    // Extend behind safe insets. End the water at the opaque bottom bar.
    const float sky_height = y - l.sky_top;
    const float span = sky_height * 1672.f / 517.f;
    const float x = std::clamp(l.center.x - span * .5f, std::min(w - span, 0.f), 0.f);
    ui.use_material(slots.sky);
    const auto band = [&](float top, float height, float uv, float uv_height) {
        if (span >= w) {
            ui.image({x, top, span, height}, {2, {0, uv, 1, uv_height}});
            return;
        }
        // Keep the moon circular on ultrawide screens. Stretch only the mountains.
        const float half = span * .20f;
        const float middle = std::clamp(l.center.x, half, w - half);
        const float left = middle - half, right = middle + half;
        ui.image({0, top, left, height}, {2, {0, uv, .3f, uv_height}});
        ui.image({left, top, 2 * half, height}, {2, {.3f, uv, .4f, uv_height}});
        ui.image({right, top, w - right, height}, {2, {.7f, uv, .3f, uv_height}});
    };
    if (l.sky_top > 0) {
        // Stretch just the strip of stars above the moon, including behind the cutout.
        constexpr float strip = horizon * .125f;
        const float split = l.sky_top + sky_height * .125f;
        band(0, split, 0, strip);
        band(split, y - split, strip, horizon - strip);
    } else {
        band(0, y, 0, horizon);
    }
    ui.use_material(slots.water);
    ui.image({x, y, std::max(w, span), l.dock.y - y + .5f}, lake);
    ui.use_material(0);
    ui.gradient({0, 0, w, 105}, rgb(0x040c1b, 193), rgb(0x040c1b, 0));
    const float d = l.size;
    const float float_y = std::sin(turn * phase(m.ms, 4000)) * d * .035f;
    const auto body = centered({l.center.x, l.center.y + float_y}, d, d);
    const auto floor = l.center.y + d * .535f;
    if (!m.original) {
        orbit(ui, l, m);
        const auto shadow = Point{l.center.x, floor};
        ui.image(centered(shadow, d * 1.70f, d * .36f), glow, opacity(color, 135));
        ui.image(centered(shadow, d * .95f, d * .13f), ring, opacity(color, 182));
        ellipse(ui, shadow, d * .46f, d * .065f, 1.75f, opacity(color, 244));
        ellipse(ui, shadow, d * .64f, d * .084f, 1.25f, opacity(color, 168));
        if (slots.reflection) {
            MaterialScope reflected(ui, slots.reflection);
            const float fade = m.effect == Effect::dissolve ? 1 - 1.32f * dissolve(m.effect_ms) : 1;
            const auto echo = m.effect == Effect::duotone ? color : rgb(0xb7ccff);
            ui.sprite({body.x, floor - float_y * .35f, d, d * .40f}, actor, {.flip_y = true},
                      opacity(echo, uint8_t(100 * fade)));
        }
    }
    {
        MaterialScope shade(ui, slots.sprite);
        ui.image(body, actor);
    }
    if (slots.sky) {
        const auto p = Point{light.x, light.y + std::sin(turn * phase(m.ms, 2400)) * 3};
        ui.image(centered(p, d * .52f, d * .52f), glow, opacity(color, 173));
        ui.image(centered(p, d * .18f, d * .18f), glow, color);
        sparkle(ui, p, d * .041f, rgb(0xfffbdb));
    }
    ui.gradient({0, l.dock.y - l.field.h * .27f, w, l.field.h * .27f + .5f}, rgb(0x061327, 0),
                rgb(0x061327, 242));
}
} // namespace

Error App::render(Viewport v) {
    return compose(ui, v, uint16_t(pages.size()), white, [&] {
        const Layout layout(v.safe);
        const auto field =
            ui.control("cast", "Move the light and cast a ripple", layout.field, Role::target);
        const auto aim = ui.captured().view() == "cast"
                             ? preview
                             : Point{float(model.x) / 10000, float(model.y) / 10000};
        scene(ui, v, layout, model, aim);
        if (field.focused) {
            ui.stroke(layout.field.inset(2), 2, rgb(0xffdb99));
        }
        hud(ui, layout, model);
    });
}
} // namespace project
