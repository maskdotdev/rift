#include "skin.hpp"
#include <rift/widgets.hpp>

#include <charconv>
#include <cmath>
#include <cstring>

namespace ruins {
namespace {
using namespace skin;
struct Layout {
    Rect screen, safe;
    bool portrait, small;
};
void backdrop(Ui& u, Layout l) {
    constexpr float ratio = 1672.f / 941.f;
    const Rect s = l.screen;
    const float w = std::max(s.w, s.h * ratio);
    const float h = w / ratio;
    u.image(centered(s.center(), w, h), {2});
    u.gradient({0, 0, s.w, s.h * .30f}, rgb(0x04131e, 191), rgb(0x04131e, 0));
    u.gradient({0, s.h * .67f, s.w, s.h * .33f}, rgb(0x06141b, 0), rgb(0x031018, 212));
}

void bar(Ui& u, Rect r, int current, int max, Color high, Color low, bool text) {
    widgets::meter(u, r, float(current), float(max), {high, low});
    if (text) {
        char value[32];
        char* p = std::to_chars(value, value + 12, current).ptr;
        std::memcpy(p, " / ", 3);
        p += 3;
        p = std::to_chars(p, p + 12, max).ptr;
        text_shadow(u, {value, size_t(p - value)}, r, std::min(15.f, r.h * .86f));
    }
}

void ranger(Ui& u, const Model& m, Layout l) {
    const bool compact = l.portrait || l.small;
    const float left = l.safe.x + (compact ? 12 : 28);
    const float top = l.safe.y + (compact ? 10 : 26);
    const float size = compact ? 63.f : 87.f;
    const Point center{left + size / 2, top + size / 2};
    const float width = compact ? 139.f : 204.f;
    const float x = left + size - 5;
    const float mid = center.y;
    panel(u, {center.x, top + 2, width + size * .5f + 12, size - 4}, rgb(0x07171f, 219));
    title(u, "Aster", {x + 5, top + 1, width - 14, size * .32f}, compact ? 20.f : 25.f);
    if (m.ward) {
        body(u, "WARD", {x + 42, top + 1, width - 47, size * .32f}, 13, blue, Align::end, 1);
    }
    const float height = compact ? 16.f : 20.f;
    bar(u, {x - 5, mid - height * .68f, width + 5, height}, m.hero, 100, rgb(0xeb6b4b), rgb(0xa73438),
        true);
    bar(u, {x - 5, mid + height * .52f, width + 5, height - 2}, m.focus, 80, rgb(0x48b6c5),
        rgb(0x136282), true);
    u.image(square(center, size + 5), disc, shadow);
    u.image(square(center, size), disc, edge);
    u.image(square(center, size - 4), disc, rgb(0x172829));
    u.image(square({center.x, center.y - 3}, size - 5), actor(1));
    const Point level{center.x, center.y + size * .41f};
    const float rad = compact ? 13.f : 16.f;
    diamond(u, level, rad, gold);
    diamond(u, level, rad - 2, ink);
    body(u, "12", square(level, 23), compact ? 13.f : 15.f, ivory, Align::center);
}

void location(Ui& u, Layout l, bool won) {
    const float x = l.safe.center().x;
    const float top = l.safe.y + (l.portrait ? 109.f : l.small ? 30.f : 46.f);
    const float size = l.portrait ? 27.f : l.small ? 25.f : 34.f;
    u.image(centered({x, top + 9}, 376, 110), glow, rgb(0x05131b, 220));
    title(u, "The Amber Gate", centered({x, top}, 320, size), size, ivory, Align::center);
    const float y = top + size * .86f;
    text_shadow(u, won ? "CLAIM THE RELIC" : "DEFEAT THE WARDEN", centered({x, y}, 270, 16),
                l.small ? 12.f : 14.f, gold, Align::center, 1.9f);
    const float d = l.small ? 92.f : 101.f;
    for (float side : {-1.f, 1.f}) {
        diamond(u, {x + side * d, y}, 3, gold);
        u.line({x + side * (d + 6), y}, {x + side * (d + 24), y}, 1, edge);
    }
}

void pack_button(Ui& u, Layout l) {
    const bool compact = l.small || l.portrait;
    const float size = compact ? 54.f : 66.f;
    const Rect r{l.safe.right() - size - (compact ? 14 : 29), l.safe.y + (compact ? 13 : 25), size,
                 size};
    const State s = u.control("pack.open", "Open inventory", r, Role::button);
    framed(u, r, s.hot ? rgb(0x284749) : rgb(0x0a1c24, 238), s.focused || s.hot ? gold : edge,
           s.focused ? 3.f : 1.6f);
    u.image(r.inset(s.pressed ? 8 : 5), icon(15));
    focus_mark(u, r, s);
    if (!compact) {
        text_shadow(u, "Pack  [B]", {r.x - 14, r.bottom() + 3, r.w + 28, 23}, 17);
    }
}

void actors(App& app, Layout l, bool active) {
    Ui& u = app.ui;
    const Model& m = app.model;
    const float factor = std::min(l.safe.w / 1080, l.safe.h / 660);
    const float scale = l.portrait ? std::min(1.f, l.safe.w / 540.f) : std::min(1.3f, factor);
    const float dx = std::min(l.safe.w * .205f, 156.f * scale);
    const Point pivot = l.safe.center();
    const float y = pivot.y + (l.portrait ? 45 : (l.small ? 69 : 39) * scale);
    const Point left{pivot.x - dx, y + 51 * scale}, right{pivot.x + dx, y - 23 * scale};
    const auto age = effect_duration - m.effect_ms;
    const auto impact = impact_time(m.last_skill);
    const bool attack = m.last_damage != 0 && m.effect_ms && m.foe;
    const bool hit = attack && age >= impact;
    const float recoil = hit ? std::max(0.f, 1 - float(age - impact) / 170) : 0;
    const float lunge = attack && m.last_skill == Skill::strike
                            ? std::max(0.f, 1 - std::abs(float(age) - float(impact)) / 100) * scale
                            : 0;
    const float hero_size = 145 * scale, foe_size = (m.foe ? 183 : 113) * scale;
    const Rect hero = square({left.x + lunge * 35, left.y - hero_size * .44f - lunge * 8}, hero_size);
    const Rect foe = square({right.x, right.y - foe_size * .43f}, foe_size);
    State s{};
    if (active) {
        s = u.control(m.foe ? "enemy" : "chest", m.foe ? "Strike the Stone Warden" : "Open chest", foe,
                      Role::target);
    }
    u.image(centered(left, hero_size * 1.2f, 39 * scale), glow, rgb(0x04131c, 238));
    u.image(centered(right, foe_size * 1.28f, 51 * scale), glow, rgb(0x04131c, 245));
    u.image(centered(left, 108 * scale, 35 * scale), ring, m.ward ? blue : rgb(0x8eddd4, 178));
    u.image(centered(right, foe_size * .86f, 46 * scale), ring,
            s.focused || s.hot || !m.foe ? gold : rgb(0xe17342, 202));
    if (s.hot || s.focused || !m.foe) {
        u.image(foe.inset(-26 * scale), glow, rgb(0xffcd67, 150));
    }
    app.scene.reset();
    app.scene.add({hero, actor(0), left.y});
    app.scene.add({foe.shifted(11 * scale * recoil, 0), actor(m.foe ? 2 : 3), right.y, 0,
                   recoil > .25f ? rgb(0xffaa8a) : ivory});
    app.scene.paint(u);
    if (m.ward) {
        u.image(square(hero.center(), hero_size * 1.16f), ring, rgb(0x68f9e5, 183));
    }
    skill_effect(u, m, hero, foe, scale);
    const auto name = centered({right.x, foe.y - (m.foe ? 31 : 18)}, l.portrait ? 144.f : 177.f, 27);
    panel(u, name, rgb(0x08151c, 214));
    text_shadow(u, m.foe ? "Stone Warden" : "Open chest", name, l.small ? 16.f : 18.f);
    if (m.foe) {
        bar(u, {name.x + 4, name.bottom() + 1, name.w - 8, 9}, m.foe, 180, rgb(0xf3844a), rgb(0xbd3431),
            false);
    }
    if (s.focused || s.hot) {
        diamond(u, {right.x, name.y - 8}, 5, gold);
    }
    if (hit) {
        char buffer[24];
        buffer[0] = '-';
        char* const end = std::to_chars(buffer + 1, buffer + sizeof buffer, m.last_damage).ptr;
        const float t = float(age - impact) / float(effect_duration - impact);
        title(u, {buffer, size_t(end - buffer)},
              centered({right.x + foe_size * .13f, foe.center().y - (30 + 50 * t) * scale}, 90, 42), 34,
              ivory, Align::center);
    }
    if (m.effect_ms && m.notification != Notice::none) {
        const auto note = centered({left.x, hero.y - 12}, 150, 27);
        panel(u, note, shadow);
        text_shadow(u, notices[size_t(m.notification)], note, 16, blue);
    }
}

void hotbar(Ui& u, Layout l, const Model& m, bool active) {
    const float size = l.small ? 53.f : l.portrait ? 60.f : 70.f;
    const float gap = l.small ? 8.f : l.portrait ? 10.f : 13.f;
    const float width = 5 * size + 4 * gap;
    const float x = l.safe.center().x - width / 2;
    const float y = l.safe.bottom() - size - (l.small ? 30.f : 47.f);
    framed(u, {x - 14, y - 12, width + 28, size + (l.small ? 37 : 45)}, rgb(0x08161c, 235),
           rgb(0xb18d5d, 200));
    const Grid grid{{x, y, width, size}, 5, 5, size, gap};
    for (size_t i = 0; i < 5; ++i) {
        const Rect r = grid.cell(uint32_t(i));
        const bool enabled = m.active_slot(i);
        const State s =
            active ? u.control(slot_keys[i], slot_labels[i], r, Role::button, enabled) : State{};
        const auto color = s.focused || s.hot ? gold : enabled ? edge : rgb(0x546368);
        panel(u, r, color, 8);
        panel(u, r.inset(s.focused ? 3 : 1.6f), s.hot ? rgb(0x415143) : rgb(0x15242b), 7);
        u.image(r, glow, rgb(0x6cb9b0, 66));
        u.image(r.inset(s.pressed ? 9 : 5), icon(int(i)), enabled ? Color{} : rgb(0x778386, 160));
        if (!l.portrait && !l.small) {
            const Rect key{r.x - 2, r.y - 3, 18, 19};
            panel(u, key, ink, 5);
            const char number[]{char('1' + i), 0};
            body(u, number, key, 14, gold, Align::center);
        }
        if (i == 4) {
            const Rect tag{r.right() - 19, r.bottom() - 18, 21, 20};
            panel(u, tag, ink, 4);
            const char count[]{char('0' + m.counts[2]), 0};
            body(u, count, tag, 15, ivory, Align::center);
        }
        body(u, slot_labels[i], {r.x - gap / 2, r.bottom() + 2, size + gap, l.small ? 19.f : 25.f},
             l.small ? 14.f : 16.f, enabled ? ivory : quiet, Align::center);
        focus_mark(u, r, s);
    }
}
} // namespace

void paint(App& app, rift::Viewport v) {
    const Layout l{v.screen, v.safe, v.safe.w < v.safe.h * 1.12f, v.safe.h < 550};
    const bool active = app.model.page == Page::field;
    backdrop(app.ui, l);
    actors(app, l, active);
    ranger(app.ui, app.model, l);
    location(app.ui, l, app.model.foe == 0);
    if (active) {
        pack_button(app.ui, l);
    }
    hotbar(app.ui, l, app.model, active);
    if (active) {
        return;
    }
    app.ui.fill(l.screen, rgb(0x040f16, app.model.page == Page::pack ? 104 : 165));
    if (app.model.page == Page::pack) {
        skin::pack(app, l.safe);
    } else {
        skin::result(app, l.safe);
    }
}
} // namespace ruins
