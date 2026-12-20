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
    const bool tall = w < h * 1.13f, small = w / density < 1070 || h / density < 627;
    const float dw = tall ? 420 : small ? 820 : 1280;
    const float dh = tall ? 728 : small ? 408 : 697;
    return Viewport::fit(width, height, safe, std::min(w / dw, h / dh));
}

namespace paint {
namespace {
int px(float x) {
    return int(std::round(x));
}
float ease(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}
Stage stage_at(Viewport v, Layout l, bool cinema) {
    const auto a = v.safe;
    const float width = l.tall ? 207.f : cinema ? 258.f : 328.f;
    const float height = cinema ? a.h : l.arena.h + (l.small ? 30 : 54);
    const float unit = std::min(a.w / width, height / (cinema ? 153.f : 136.f));
    const int z = std::clamp(px(unit * v.scale), 1, 256);
    const float cell = float(z) / v.scale;
    const float x = std::round(a.center().x * v.scale) / v.scale;
    float floor = l.arena.bottom() - cell * 12;
    if (cinema) {
        floor = a.y + a.h * .70f;
    } else if (l.tall) {
        // Leave the top controls clear of high arcs on shorter phones.
        const auto rest = l.arena.center().y + std::min(cell * 52.f, l.arena.h * .33f);
        floor = std::min(floor, std::max(rest, l.arena.y + cell * 108));
    }
    const float y = std::round(floor * v.scale) / v.scale;
    return {{{x, y}, z, v.scale}, cell};
}
void sky(Ui& ui, Viewport v, Stage s, const Model& m) {
    const auto back = s.box(-288, -180, 576, 288);
    ui.gradient(v.screen, rgb(0x090d26), rgb(0x080d22));
    if (back.x > v.screen.x) {
        ui.image({v.screen.x, back.y, back.x - v.screen.x, back.h}, tile(0, 0, 2, 288));
    }
    if (back.right() < v.screen.right()) {
        ui.image({back.right(), back.y, v.screen.right() - back.right(), back.h}, tile(574, 0, 2, 288));
    }
    ui.image(back, plate);
    const int a = int(m.wind) * 1024 / int(sky_ms);
    for (int i = 0; i < 75; ++i) {
        const auto n = fx::noise(1146, uint32_t(i));
        const int x = int(n % 433) - 216, y = -71 - int(n >> 11) % 184;
        const float f = fx::wave(i * 55 + a * (i % 3 + 2));
        if (f <= 0.f) {
            continue;
        }
        ui.fill(s.box(x, y, 1, 1), rgb(0xfff4c3, uint8_t(245 * f)));
        if (f > .83f && i % 3 == 1) {
            ui.fill(s.box(x - 1, y, 3, 1), rgb(0xfce8d7, 116));
            ui.fill(s.box(x, y - 2, 1, 5), rgb(0xfffabd, 154));
        }
    }
    for (int sign : {-1, 1}) {
        const int k = sign * 253 + a * 7;
        const int u = sign * 119;
        ui.image(s.box(u - 23, -63, 46, 46), glow, rgb(0xff794c, uint8_t(107 + px(34 * fx::wave(k)))));
    }
    // Moving glints on the open lake, behind the ground strip.
    for (int i = 0; i < 54; ++i) {
        auto n = fx::noise(230, uint32_t(i));
        const int x = int(n % 311) - 155 + px(fx::wave(a + i * 223) * 4);
        const int y = int((n >> 11) % 10) - 22;
        const float strength = fx::wave(a * 4 + i * 65);
        if (strength > 0) {
            ui.fill(s.box(x, y, 3 + i % 7, 1), rgb(0x83f7fd, uint8_t(strength * 135)));
        }
    }
    ui.image(s.box(-176, -20, 352, 46), tile(0, 288 + int(m.surface) * 46, 352, 46));
}
void shadow(Ui& ui, Stage s, int x, int w = 49) {
    ui.image(s.box(x - w / 2, -5, w, 13), glow, rgb(0x080c2b, 193));
    ui.image(s.box(x - w / 3, -3, w * 2 / 3, 8), glow, rgb(0x090722, 215));
}
void sprite(Ui& ui, Stage s, int x, int y, bool flip, int pose, int row, Color tint = {}) {
    ui.sprite(s.box(x - (flip ? 41 : 38), y - 64, 80, 74), actor(pose, row), {.flip_x = flip}, tint);
}
void reflection(Ui& ui, Stage s, int x, bool flip, int pose, int row) {
    ui.sprite(s.box(x - (flip ? 41 : 38), 1, 80, 11),
              tile(360 + pose * 80, 288 + row * 74 + 49, 80, 15), {.flip_x = flip, .flip_y = true},
              rgb(0x88cfe9, 72));
}
void reeds(Ui& ui, Stage s, const Model& m, lib::Response r, int origin) {
    if (surfaces[m.surface] != Surface::meadow) {
        return;
    }
    for (int i = 0; i < 58; ++i) {
        const auto seed = fx::noise(2603, uint32_t(i));
        int x = int(seed % 214) - 107;
        int y = int((seed >> 10) % 8) + 4;
        int h = 3 + int((seed >> 15) % 6);
        const int wind = px(2 * fx::wave(int(m.wind) * 2048 / int(sky_ms) + x * 11));
        const int gust = r.gust * (x > origin ? 1 : -1) * std::max(0, 85 - std::abs(x - origin)) / 85;
        const int bend = wind + gust;
        const int mid = x + bend / 3;
        ui.fill(s.box(x, y - h / 2, 1, h / 2 + 1), rgb(0x235947));
        ui.fill(s.box(std::min(x, mid), y - h / 2, 1 + std::abs(x - mid), 1), rgb(0x408b52));
        ui.fill(s.box(mid, y - h, 1, h - h / 2), rgb(0x43a96b));
        ui.fill(s.box(std::min(x + bend, mid), y - h, 1 + std::abs(x + bend - mid), 1),
                rgb(i % 4 ? 0x8cce77 : 0xf8dc86));
    }
}
void sparks(Ui& ui, Stage s, const Model& m) {
    const int turn = int(m.wind) * 1024 / int(sky_ms);
    for (int i = 0; i < 17; ++i) {
        const auto n = fx::noise(411, uint32_t(i));
        const int x = int(n % 301) - 150 + px(6 * fx::wave(turn + i * 183));
        int y = 3 - int((n >> 11) % 34) + px(3 * fx::wave(turn * 3 + i * 121));
        const int alpha = 94 + px(87 * fx::wave(turn * 4 + i * 113));
        ui.image(s.box(x - 4, y - 4, 9, 9), glow, rgb(0xf3b459, uint8_t(alpha / 2)));
        ui.fill(s.box(x, y, 1, 1), rgb(0xffeeb2, uint8_t(alpha)));
    }
}
Counts scene(App& app, Viewport v, Stage s) {
    auto& ui = app.ui;
    const auto& m = app.model;
    const auto e = m.entry();
    auto c = m.cue();
    const auto k = m.kind();
    const int t = int(m.time_ms) - int(e.time.impact_ms);
    const auto p = m.colors();
    const int sign = m.mirror ? -1 : 1;
    const bool shot = m.pack() == Pack::projectiles, spell = m.pack() == Pack::elemental;
    const bool melee = m.pack() == Pack::combat && k != Kind::heal;
    const bool blink = k == Kind::blink;
    const bool duel = melee || spell || (shot && !blink);
    const bool solo =
        m.pack() == Pack::rewards && k != Kind::level && k != Kind::revive && k != Kind::xp;
    // Keep the actors at integer zoom and compress the distance between
    // them before sacrificing either silhouette. The projectile uses the
    // same departure point as the staff, including in the mirrored view.
    const int half = int(v.safe.w / (2 * s.cell)) - 1;
    const int left = std::max(0, half - 39);
    const int right = std::max(0, half - 42);
    const int aim = shot   ? std::min(64, std::max(0, right - 3))
                    : duel ? std::min(32, std::max(0, right - (spell ? 14 : 16)))
                           : 0;
    if (shot) {
        const int start = blink ? -std::min(40, left) : 33 - std::min(73, left);
        c.source_x = int16_t(start - aim);
    }
    const auto aura = lib::response(c);
    const auto sample = lib::sample(app.scratch, c);
    const int base = sign * aim;
    const auto target = s.shift(base, 0);
    // This traveller wears a tall hat. Keep overhead signals off its brim.
    const int overhead = k == Kind::stun ? 18 : k == Kind::level ? 14 : k == Kind::revive ? 9 : 0;
    const auto effect = target.shift(0, -overhead);
    sky(ui, v, s, m);
    if (k == Kind::storm) {
        ui.fill(v.screen, rgb(0x0a1140, 115));
    }
    if (k == Kind::snow) {
        ui.fill(v.screen, rgb(0x578ed4, 39));
    }
    const int backlight = aura.light;
    ui.image(target.box(-88, -82, 176, 125), glow, rgb(p.mid, uint8_t(backlight / 2)));
    if (backlight > 0) {
        ui.image(target.box(-61, -9, 122, 18), glow, rgb(p.bright, uint8_t(backlight * 3 / 4)));
    }
    // A luminous gate feeds the waterfall.
    if (k == Kind::waterfall) {
        ui.image(s.box(-68, -123, 136, 34), glow, rgb(p.mid, 222));
        for (int i = 0; i < 48; ++i) {
            const int angle = i * 1024 / 48;
            int u = px(fx::cosine(angle) * 36), y = px(fx::wave(angle) * 7);
            ui.fill(s.box(u - 2, y - 106, 5, 2), rgb(i % 6 ? p.bright : p.pale, 222));
            if (i % 6 == 0) {
                ui.fill(s.box(u, y - 109, 1, 7), rgb(p.core, 215));
            }
        }
    }
    fx::draw(ui, sample.ground(), effect.grid, glow);
    const int idle = int(m.wind / 660 % 2);
    int mage = idle, hero = -68;
    int foe = idle;
    if (shot) {
        mage = t < 50 ? 3 : t < 216 ? 4 : idle;
        hero = aim + int(c.source_x) - 33;
    } else if (spell) {
        mage = t < 0 ? 2 : t < 465 ? 3 : t < 617 ? 4 : idle;
        hero = -std::min(62, left);
    } else if (melee) {
        const float lunge =
            t < 0 ? ease(float(m.time_ms) / float(e.time.impact_ms)) : 1.f - ease(float(t) / 350);
        mage = t < 0 ? 2 : t < 144 ? 3 : t < 310 ? 4 : idle;
        const int reach = std::min(53, left);
        hero = -reach + px(float(reach - 1) * lunge);
    } else {
        hero = 0;
    }
    const int phase = int(m.wind) * 1024 / int(sky_ms);
    if (!solo) {
        int lift = duel ? 0 : aura.lift;
        if (blink) {
            hero = t < 0 ? aim + c.source_x : aim;
            mage = t < 0 ? 2 : t < 237 ? 4 : idle;
        }
        const int x = sign * hero;
        const int gleam = blink ? std::min(255, 2 * std::abs(t)) : 255;
        if (c.surface == Surface::water) {
            reflection(ui, s, x, m.mirror, mage, 0);
        }
        shadow(ui, s, x);
        sprite(ui, s, x, -lift, m.mirror, mage, 0, rgb(0xffffff, uint8_t(gleam)));
        constexpr int tip_x[]{21, 21, 15, 33, 11};
        constexpr int tip_y[]{-44, -44, -53, -32, -40};
        const int tx = x + sign * tip_x[mage], ty = tip_y[mage] - lift;
        const int intensity = mage == 2 ? 233 : 125 + px(41 * fx::wave(phase * 6));
        ui.image(s.box(tx - 12, ty - 12, 25, 25), glow,
                 rgb(mage >= 2 ? p.bright : 0x57dfff, uint8_t(intensity * gleam / 255)));
    }
    if (duel) {
        const bool struck = t >= 0 && t < 220 && k != Kind::miss && k != Kind::dodge;
        if (k == Kind::block && t >= -113 && t < 310) {
            foe = 2;
        } else if (struck) {
            foe = 3;
        } else if (aura.lift) {
            foe = 4;
        }
        const bool dodge = k == Kind::dodge || k == Kind::miss;
        const int shove = dodge    ? px(23 * std::max(0.f, 1.f - float(std::abs(t - 67)) / 205))
                          : struck ? px(6.f * (1.f - float(t) / 220))
                                   : 0;
        const int x = base + sign * std::min(shove, right - aim);
        if (c.surface == Surface::water) {
            reflection(ui, s, x, m.mirror, foe, 1);
        }
        shadow(ui, s, x);
        sprite(ui, s, x, -aura.lift, m.mirror, foe, 1);
        if (spell && t >= 0 && t < 650) {
            const int strength = std::min(145, backlight);
            sprite(ui, s, x, -aura.lift, m.mirror, foe, 2, rgb(p.mid, uint8_t(strength / 2)));
            ui.image(s.box(x - 42, -41 - aura.lift, 84, 64), glow, rgb(p.bright, uint8_t(strength)));
        }
        if (t >= 0 && t < 108 && struck) {
            sprite(ui, s, x, -aura.lift, m.mirror, foe, 2, rgb(p.pale, uint8_t((108 - t) * 184 / 108)));
        }
    }
    fx::draw(ui, sample.body(), effect.grid, glow);
    reeds(ui, s, m, aura, base);
    fx::draw(ui, sample.front(), effect.shift(0, k == Kind::bleed || k == Kind::haste ? -18 : 0).grid,
             glow);
    if (m.pack() != Pack::environment) {
        sparks(ui, s, m);
    }
    Counts counts;
    counts.add(sample);
    return counts;
}
Counts crowd(App& app, Viewport v, Layout l, Stage s) {
    auto& ui = app.ui;
    const auto& m = app.model;
    sky(ui, v, s, m);
    ui.fill(v.screen, rgb(0x070a22, 183));
    const auto arena = m.cinema ? v.safe.inset(12) : l.arena;
    auto count = loads[m.load];
    const bool weather = m.pack() == Pack::environment, shot = m.pack() == Pack::projectiles;
    const float width = weather ? 337.f : shot ? 209.f : 143.f;
    const float height = weather ? 179.f : shot ? 148.f : 139.f;
    float ratio = 0;
    uint32_t cols = 1;
    for (uint32_t n = 1; n <= count; ++n) {
        const auto rows = (count + n - 1) / n;
        float z = std::min(arena.w / float(n) / width, arena.h / float(rows) / height);
        if (z > ratio) {
            ratio = z;
            cols = n;
        }
    }
    const float cell_w = arena.w / float(cols);
    const float cell_h = arena.h / float((count + cols - 1) / cols);
    const float pixel = 1 / v.scale;
    const float art = std::max(pixel * .125f, ratio);
    const auto snap = [&](float x) { return std::round(x * v.scale) * pixel; };
    const int sign = m.mirror ? -1 : 1;
    const uint32_t cap = m.load == 1 ? lib::full_marks : lib::compact_marks;
    Counts next;
    for (uint32_t i = 0; i < count; ++i) {
        const auto row = i / cols, col = i % cols;
        const auto shift = float(cols - std::min(cols, count - row * cols)) * .5f;
        const float x =
            snap(arena.x + (float(col) + .5f + shift) * cell_w + art * float(shot ? sign * 51 : 0));
        const float y = snap(arena.y + (float(row) + .5f) * cell_h + art * (weather ? 54 : 39));
        const auto sample = lib::sample(app.scratch, m.cue(i), {.marks = cap});
        next.add(sample);
        auto layer = [&](std::span<const fx::Mark> marks) {
            for (const auto& q : marks) {
                const float left = snap(float(q.x) * art), top = snap(float(q.y) * art);
                const Rect r{x + left, y + top, std::max(pixel, snap(float(q.x + q.w) * art) - left),
                             std::max(pixel, snap(float(q.y + q.h) * art) - top)};
                if (q.light) {
                    ui.image(r, glow, rgb(q.rgb, q.alpha));
                } else {
                    ui.fill(r, rgb(q.rgb, q.alpha));
                }
            }
        };
        layer(sample.ground());
        if (m.pack() != Pack::rewards) {
            ui.sprite({x - 38 * art, y - 64 * art, 80 * art, 74 * art}, actor(0, weather ? 0 : 1),
                      {.flip_x = m.mirror}, rgb(0xffffff, 173));
        }
        layer(sample.body());
        layer(sample.front());
    }
    return next;
}
} // namespace
} // namespace paint
Error App::render(Viewport v) {
    Counts next;
    const auto result = compose(ui, v, 1, paint::white, [&] {
        const auto layout = paint::layout(v);
        const auto stage = paint::stage_at(v, layout, model.cinema);
        next = model.load ? paint::crowd(*this, v, layout, stage) : paint::scene(*this, v, stage);
        if (next.omitted) {
            ui.reject(Error::quad_overflow);
        }
        paint::hud(ui, model, next, fps(), v, layout);
    });
    if (result == Error::ok) {
        counts = next;
    }
    return result;
}
} // namespace project
