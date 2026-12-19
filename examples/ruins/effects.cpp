#include "skin.hpp"
#include <cmath>

namespace ruins::skin {
namespace {
Color fade(Color color, float amount) {
    color.a = uint8_t(std::clamp(amount, 0.f, 1.f) * float(color.a));
    return color;
}

void cast(Ui& ui, Point start, Point end, float scale, float progress, Color color) {
    // Sample one trajectory at different times. No particle state survives a frame.
    const auto at = [&](float t) {
        const float height = 45 * scale * 4 * t * (1 - t);
        return Point{start.x + (end.x - start.x) * t, start.y + (end.y - start.y) * t - height};
    };
    for (int i = 10; i > 0; --i) {
        const float t = progress - .034f * float(i);
        if (t < 0 || t > 1) {
            continue;
        }
        const float strength = 1 - float(i) / 11;
        const auto p = at(t);
        ui.image(square(p, scale * (17 + 50 * strength)), glow, fade(color, strength));
        diamond(ui, p, 5 * scale * strength, fade(ivory, strength));
    }
    if (progress < 1) {
        const auto head = at(progress);
        ui.image(square(head, 86 * scale), glow, color);
        ui.sprite(square(head, 27 * scale), ring, {progress * 4}, ivory);
        diamond(ui, head, 10 * scale, ivory);
    }
}

void impact(Ui& ui, Point center, float scale, float t, Color color) {
    struct SparkDir {
        float angle, c, s;
    };
    static const auto dirs = [] {
        std::array<SparkDir, 12> out{};
        for (size_t i = 0; i < 12; ++i) {
            const float angle = float(i) * .52359878f + .24f;
            out[i] = {angle, std::cos(angle), std::sin(angle)};
        }
        return out;
    }();
    const float fade_out = 1 - t;
    ui.image(square(center, (110 + 70 * t) * scale), glow, fade(color, fade_out * 1.4f));
    ui.image(square(center, (42 + 172 * t) * scale), ring, fade(color, fade_out * fade_out));
    // Project radial sparks with constant downward acceleration. The same age
    // gives the same vertices after an edit, even when frames were skipped.
    const float drop = (63 * t * t - 31 * t) * scale;
    const float streak_w = (11 + 46 * fade_out) * scale;
    const float streak_h = 11 * scale;
    const float dia_r = 3.5f * scale * fade_out;
    const Color streak_c = fade(color, fade_out);
    const Color dia_c = fade(ivory, fade_out * 1.6f);
    for (int i = 0; i < 12; ++i) {
        const auto& d = dirs[size_t(i)];
        const float distance = (12 + t * (i % 2 ? 122 : 88)) * scale;
        const Point p{center.x + d.c * distance, center.y + d.s * distance + drop};
        const auto streak = centered(p, streak_w, streak_h);
        ui.sprite(streak, glow, {d.angle}, streak_c);
        diamond(ui, p, dia_r, dia_c);
    }
}

void restore(Ui& ui, Rect hero, float scale, float t, bool tonic) {
    const auto color = tonic ? rgb(0xa4ed8c) : blue;
    const float alpha = 1 - t * t;
    auto p = hero.center();
    ui.image(square(p, hero.w * 1.35f), glow, fade(color, .7f * alpha));
    for (int i = 0; i < 6; ++i) {
        const float a = float(i) * 1.04719755f + t * 2;
        Point spot{p.x + std::cos(a) * hero.w * .52f, p.y + std::sin(a) * hero.h * .52f};
        if (tonic) {
            spot.y -= 44 * t * scale;
            ui.fill(centered(spot, 4 * scale, 16 * scale), fade(color, alpha));
            ui.fill(centered(spot, 16 * scale, 4 * scale), fade(color, alpha));
        } else {
            diamond(ui, spot, 6 * scale, fade(ivory, alpha));
        }
    }
}
} // namespace

void skill_effect(Ui& ui, const Model& model, Rect hero, Rect foe, float scale) {
    if (!model.effect_ms || !model.foe) {
        return;
    }
    const float age = float(effect_duration - model.effect_ms);
    const Skill skill = model.last_skill;
    if (skill == Skill::ward || skill == Skill::tonic) {
        return restore(ui, hero, scale, age / effect_duration, skill == Skill::tonic);
    }
    const Point start{hero.x + hero.w * .74f, hero.center().y};
    const Point end{foe.x + foe.w * .36f, foe.y + foe.h * .52f};
    const float hit = float(impact_time(skill));
    const Color color = skill == Skill::frost   ? rgb(0x50dfff)
                        : skill == Skill::ember ? rgb(0xff8720)
                                                : gold;
    if (skill == Skill::strike) {
        const float alpha = std::max(0.f, 1 - std::abs(age - hit) / 150);
        if (alpha > 0) {
            ui.sprite(centered(end, 204 * scale, 46 * scale), glow, {-.75f}, fade(gold, alpha));
            ui.sprite(centered(end, 214 * scale, 10 * scale), glow, {-.75f}, fade(ivory, alpha));
        }
    } else if (age < hit * 1.35f) {
        cast(ui, start, end, scale, age / hit, color);
    }
    if (age >= hit) {
        impact(ui, end, scale, (age - hit) / (effect_duration - hit), color);
    }
}
} // namespace ruins::skin
