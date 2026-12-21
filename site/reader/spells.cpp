#include "spells.hpp"
#include "art.hpp"
#include "lesson.hpp"
#include <algorithm>
#include <cmath>
#include <rift/fx/draw.hpp>
#include <rift/fx/elemental.hpp>
#include <rift/fx/motion.hpp>
#include <rift/fx/projectiles.hpp>

namespace reader {
using namespace rift;
namespace {
constexpr float tau = 6.28318530718f;
constexpr float clamp(float a) {
    return std::clamp(a, 0.f, 1.f);
}
constexpr float smooth(float a) {
    const float t = clamp(a);
    return t * t * (3 - 2 * t);
}
Color blend(Color a, Color b, float t) {
    const auto channel = [t](uint8_t x, uint8_t y) { return uint8_t(float(x) + (float(y) - x) * t); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), a.a};
}
float unit(uint32_t n) {
    return float(n & 65535u) / 65535.f;
}
Point polar(Point p, float angle, float radius) {
    return {p.x + std::cos(angle) * radius, p.y + std::sin(angle) * radius};
}
void clock_face(Ui& ui, Point p, float r, float spin, Color c) {
    const auto tick = [&](float start, float end, float angle, float w) {
        ui.line(polar(p, angle, start * r), polar(p, angle, end * r), w, c);
    };
    // An open counterclockwise arrow ending at ten o'clock.
    for (int i = 0; i < 27; ++i) {
        const float angle = .56f * tau + float(i) * tau / 32;
        ui.line(polar(p, angle, r), polar(p, angle + tau / 32, r), 2, c);
    }
    const Point end{p.x - r, p.y - 3};
    ui.line({end.x, end.y - 7}, end, 2, c);
    ui.line(end, {end.x + 7, end.y}, 2, c);
    tick(0, .64f, -.25f * tau - spin, 2);
    tick(0, .49f, .08f * tau - spin * .3f, 2);
}
void flight(Ui& ui, Point start, Point end, float t, Spell spell, float scale,
            std::span<fx::Mark> marks) {
    // Remap the projectile's flight to the elemental cue's impact. A very
    // long shot uses a moving origin for the excess distance, keeping both
    // the source and the trail in the library's art-pixel coordinate range.
    constexpr lib::Kind shots[]{lib::Kind::fireball, lib::Kind::lance, lib::Kind::chain,
                                lib::Kind::missile};
    const auto kind = shots[size_t(spell)];
    const auto impact = lib::lookup(kind)->time.impact_ms;
    auto cue = lib::cast(kind, std::min(impact - 1, uint32_t(t * float(impact))), 42);
    cue.palette = lib::lookup(runes[size_t(spell)].effect)->palette;
    cue.intensity = uint8_t(255 * smooth(t * 9) * (1 - smooth((t - .88f) / .12f)));
    const float dx = start.x - end.x, dy = start.y - end.y;
    const float distance = std::max(std::abs(dx), std::abs(dy));
    const float zoom = std::clamp(distance / 162, .94f, spell == Spell::bolt ? 3.f : 1.57f);
    const auto px = std::max(1, int(std::round(zoom * scale)));
    const float z = float(px) / scale;
    const float units = std::max(z, distance / 166);
    cue.source_x = int16_t(std::round(dx / units));
    cue.source_y = int16_t(std::round(dy / units) - 22);
    const Point anchor{end.x + (dx - float(cue.source_x) * z) * (1 - t),
                       end.y + (dy - float(cue.source_y + 22) * z) * (1 - t) + 22 * z};
    const auto shot = lib::projectiles::sample(marks, cue);
    // The page has no floor under the travelling projectile's shadow.
    fx::draw(ui, shot.body(), {anchor, px, scale}, art::glow);
    fx::draw(ui, shot.front(), {anchor, px, scale}, art::glow);
}

} // namespace

void Spells::clock(Ui& ui, Point p, float radius, float rotation, Color color) {
    clock_face(ui, p, radius, rotation, color);
}

const Spells::Strike* Spells::current() const {
    // A named timestamp inspects one specific cast. Other spells may be
    // visible at the same time, but the sample and Copy must describe it.
    if (paused_ && !reverse_ && inspect_ < count_ && hits_[inspect_].birth <= time_) {
        return &hits_[inspect_];
    }
    for (size_t i = count_; i; --i) {
        if (hits_[i - 1].birth <= time_) {
            return &hits_[i - 1];
        }
    }
    return nullptr;
}

lib::Cue Spells::sample() const {
    const auto* h = current();
    return lib::cast(runes[size_t(h ? h->spell : Spell::fire)].effect, h ? age(*h) : 0, 42);
}

bool Spells::targeted() const {
    for (const auto& hit : strikes()) {
        if (hit.directed) {
            return true;
        }
    }
    return false;
}

void Spells::cast(Spell which, Point p, uint32_t byte, bool reduced, Source from, bool directed) {
    if (which >= Spell::rewind || reverse_ || full()) {
        return;
    }
    // Fork a scrubbed timeline at the cursor. Do not replay abandoned casts.
    while (count_ && hits_[count_ - 1].birth > time_) {
        --count_;
    }
    hits_[count_++] = {p, byte, time_, which, reduced, from, directed};
    paused_ = completed_ = false;
    end_ = 0;
    for (const auto& h : strikes()) {
        end_ = std::max(end_, h.birth + timing(h.spell).end_ms);
    }
    if (reduced) {
        settle();
    }
}
void Spells::settle() {
    if (reverse_) {
        restored();
    } else if (count_) {
        paused_ = false;
        time_ = end_;
        for (auto& hit : strikes()) {
            hit.reduced = true;
        }
    }
}
void Spells::restored() {
    const bool done = (count_ > 1 && targeted()) || completed_;
    *this = {};
    completed_ = done;
}
void Spells::seek(uint32_t ms, size_t inspect) {
    if (!count_) {
        return;
    }
    // An explicit timestamp, scrub or replay requests the actual sample.
    // Reduced motion still settles new casts and restores the page instantly.
    for (auto& hit : strikes()) {
        hit.reduced = false;
    }
    reverse_ = false;
    paused_ = true;
    inspect_ = inspect;
    time_ = std::min(ms, end_);
}
void Spells::play() {
    if (animating()) {
        seek(time_);
    } else if (count_) {
        seek(time_ == end_ ? 0 : time_);
        paused_ = false;
    }
}
void Spells::rewind(bool reduced) {
    if (reduced || !time_ || reverse_) {
        restored();
        return;
    }
    reverse_ = true;
    start_ = time_;
    elapsed_ = 0;
}
void Spells::advance(uint32_t ms) {
    if (reverse_) {
        // Short takes play one-to-one. For a long chain accelerate continuously
        // through the middle, entering and leaving at normal playback speed.
        const auto span = std::min(start_, 4600u);
        elapsed_ += std::min(ms, span - elapsed_);
        if (elapsed_ == span) {
            restored();
        } else {
            const auto extra = float(start_ - span) * smooth(float(elapsed_) / float(span));
            time_ = start_ - elapsed_ - uint32_t(std::round(extra));
        }
    } else if (count_ && !paused_) {
        time_ += std::min(ms, end_ - time_);
    }
}

Spells::Pose Spells::pose(Point p, uint32_t byte, Color base, float em) const {
    Pose result{{}, 0, base};
    // Let the reaction spread along a line of type. On small faces the
    // neighbouring lines are close enough that a circular blast would erase
    // the whole paragraph, including the instructions for undoing it.
    const float radius = std::clamp(em * 4.2f, 96.f, 194.f);
    const float line = em * .79f;
    for (size_t i = 0; i < count_; ++i) {
        const auto& h = hits_[i];
        const auto when = timing(h.spell);
        const auto ms = age(h);
        const float dx = p.x - h.at.x, dy = p.y - h.at.y;
        if (ms <= when.impact_ms || std::abs(dx) >= radius || std::abs(dy) >= line) {
            continue;
        }
        const auto seed = fx::noise(h.byte + uint32_t(i) * 837, byte);
        const float a = unit(seed), b = unit(seed >> 16);
        const float distance = std::abs(dx) / radius;
        const float power =
            (1 - smooth((distance - .61f) / .39f)) * (1 - smooth((std::abs(dy) / line - .45f) / .55f));
        const float active = float(when.end_ms - when.impact_ms);
        const float delay = h.spell == Spell::bolt ? 47 * distance + b * 11 : 152 * distance + b * 30;
        const float t = clamp((float(ms - when.impact_ms) - delay) / (active - delay));
        const float wave = smooth(t * (h.spell == Spell::bolt ? 17.f : 6.f));
        const float strength = power * wave;
        if (strength < 1.f / 255) {
            continue;
        }
        const float pulse = std::sin(t * tau * .5f);
        const float side = dx < 0 ? -1.f : 1.f;
        float x = 0, y = 0, turn = 0;
        switch (h.spell) {
        case Spell::fire:
            // A convection current lifts the type. Each stroke keeps a
            // ragged, glowing edge when the paper underneath cools.
            x = side * (.04f + .11f * pulse) + (a - .5f) * .096f;
            y = (b - .5f) * .19f + .075f - pulse * (.16f + .32f * a);
            turn = (a - .5f) * (.28f + .46f * pulse);
            break;
        case Spell::frost: {
            const float split = std::sin(std::floor((dx + dy * .35f) / (em * .79f)) * 4.6f);
            x = side * (.032f + .08f * pulse);
            y = split * (.05f + .105f * pulse);
            turn = split * (.052f + .06f * pulse);
            break;
        }
        case Spell::bolt: {
            const float shock = std::sin(t * 39 + a * 4) * (1 - t) * (1 - t);
            x = side * .046f + shock * .094f;
            y = (a - .5f) * .14f + shock * .23f;
            turn = (b - .5f) * .24f + shock * .46f;
            break;
        }
        case Spell::abyss: {
            const float pull = std::exp(-std::abs(dx) / (em * 1.9f));
            x = -dx / em * pulse * .49f + side * .33f * pull;
            y = side * pull * (.19f + .68f * pulse) + (a - .5f) * .1f;
            turn = -pull * (.24f + 1.3f * pulse);
            break;
        }
        default:
            break;
        }
        const float move = h.reduced ? 0.f : strength * std::clamp(em / 36, .54f, 1.f);
        const float keep = 1 - strength;
        result.delta = {result.delta.x * keep + x * em * move, result.delta.y * keep + y * em * move};
        result.angle = result.angle * keep + turn * move;
        result.ink = blend(result.ink, rgb(runes[size_t(h.spell)].color), strength * .15f);
        // Let the original mask show through at the moving boundary. A
        // grazing hit at the edge of a settled word still keeps its colour.
        const float old = result.strength * keep;
        const float next = std::max(strength, old);
        const float mix = std::min(strength, old) / next * (1 - smooth((wave - .75f) * 4));
        result.strength = std::max(1.f / 255, next * (1 - smooth(mix)));
        if (strength >= old) {
            result.material = uint16_t(i + 1);
        }
    }
    return result;
}

namespace {
// Give flames, icicles and outer rims room on all four sides of the original
// glyph. The material contracts its UVs back into this exact tile.
constexpr float ink_width = 1.8f, ink_height = 3.6f;
Material ink_material(Spell spell, const lib::Cue& cue) {
    const auto time = timing(spell);
    const auto age = float(std::max(cue.age_ms, time.impact_ms) - time.impact_ms);
    const auto& p = cue.palette;
    Material m{1};
    m.params[0] = {float(spell), age * .001f, age / float(time.end_ms - time.impact_ms), 0};
    size_t i = 1;
    for (auto stop : {p.rim, p.shade, p.mid, p.bright, p.pale, p.core}) {
        const auto c = rgb(stop);
        m.params[i++] = {float(c.r) / 255, float(c.g) / 255, float(c.b) / 255, 1};
    }
    m.params[7] = {ink_width, ink_height, 0, 0};
    return m;
}

// Short discharges between successive letters. Jump points come from the
// original text bytes and the same 78 ms beats as Thunder's main fork.
void arc(Ui& ui, const Spells::Letter& prev, const Spells::Letter& next, uint32_t age) {
    const float weight = std::min(prev.pose.strength, next.pose.strength);
    const float h = std::min(prev.bounds.h, next.bounds.h);
    const auto a = prev.bounds.center(), b = next.bounds.center();
    if (weight < .17f || h < 5 || b.x <= a.x || b.x - a.x > 4.6f * h ||
        std::abs(a.y - b.y) > h * 1.6f) {
        return;
    }
    const auto key = fx::noise(prev.byte, age / 78);
    const float side = key & 1u ? 1.f : -1.f;
    const float height = h * (.51f + .71f * unit(key)) * side;
    const auto contact = [side](Rect r) {
        return Point{r.center().x, r.center().y + side * r.h * .31f};
    };
    const auto from = contact(prev.bounds), to = contact(next.bounds);
    const auto point = [&](float f, float k) {
        return Point{a.x + (b.x - a.x) * f, from.y + (to.y - from.y) * f + k * height};
    };
    const float split = .14f + .45f * unit(key >> 16);
    const Point bends[]{from,
                        point(split, .9f),
                        point(split + .18f, .64f),
                        point(split + .11f, .78f),
                        point(.75f, .54f),
                        to};
    const float width = std::clamp(h * .048f, .58f, 1.37f);
    const auto strike = [&](Point p, Point q, float w, float power) {
        ui.line(p, q, w * 6, rgb(0x364aff, uint8_t(71 * power)));
        ui.line(p, q, w * 2.4f, rgb(0x498fff, uint8_t(215 * power)));
        ui.line(p, q, w, rgb(0xf2ffff, uint8_t(255 * power)));
    };
    for (int i = 0; i < 5; ++i) {
        strike(bends[i], bends[i + 1], width, weight);
    }
    if (h > 14) {
        const auto spur = point(split - .12f, 1.08f);
        strike(bends[1], spur, width * .66f, weight * .77f);
        strike(spur, point(split + .22f, 1.33f), width * .43f, weight * .66f);
        art::star(ui, bends[1], width * 3.7f, rgb(0xd8fcff, uint8_t(225 * weight)));
    }
}

// A fleck is part of the actual font tile. Its source rectangle, lift and
// spin depend only on the source byte and the spell's clock.
void fragment(Ui& ui, const Spells::Letter& glyph, Spell spell, Point target, float life,
              const fx::Palette& palette) {
    const auto r = glyph.bounds;
    if (r.h < 15 || spell == Spell::bolt || life >= 1) {
        return;
    }
    const auto seed = fx::noise(glyph.byte, 177);
    const float a = unit(seed), b = unit(seed >> 16);
    const float t = clamp((life - .07f - .27f * a) / (.48f + .18f * b));
    if (t <= 0 || t >= 1) {
        return;
    }
    const float side = seed & 1 ? -1.f : 1.f;
    const float x = side > 0 ? .52f : .02f;
    const float y = spell == Spell::fire ? .04f : spell == Spell::frost ? .7f : .31f + a * .28f;
    const auto uv = glyph.image.uv;
    const Image chip{glyph.image.page, {uv.x + uv.w * x, uv.y + uv.h * y, uv.w * .46f, uv.h * .23f}};
    Point at{r.x + (x + .23f) * r.w, r.y + (y + .115f) * r.h};
    const float h = std::min(42.f, r.h);
    if (spell == Spell::abyss) {
        // Spiral toward the centre of the eclipse, carrying the fragment of
        // the stroke into the same orbit as the stars on the disk.
        const float angle = (3.25f + a * 2) * t;
        const float dx = at.x - target.x, dy = at.y - target.y;
        const float c = std::cos(angle), s = std::sin(angle);
        at = {target.x + (dx * c - dy * s) * (1 - t),
              target.y + (dy * c + dx * s * .44f) * (1 - t) - h * .48f * t};
    } else {
        at.x += side * h * (.45f + a) * t;
        at.y += spell == Spell::fire ? -h * t * (1.65f + b) : h * t * (1.5f * t - .51f);
    }
    const float size = 1 - t * .6f;
    const float opacity = smooth(t * 6) * (1 - smooth((t - .55f) / .45f)) * glyph.pose.strength;
    ui.sprite(centered(at, r.w * .46f * size, r.h * .23f * size), chip,
              {glyph.pose.angle + side * t * (4 + a * 6)},
              rgb(a > .5f ? palette.pale : palette.bright, uint8_t(240 * opacity)));
}

// When the full Eclipse collapses, the remaining split in the line of
// type holds a tiny dark core with a tilted rim. Its width follows the type.
void singularity(Ui& ui, Point at, float r, float life, const fx::Palette& palette) {
    const float fade = smooth((life - .54f) * 3.1f);
    r *= fade;
    if (r < 2) {
        return;
    }
    at.x -= r * .58f;
    const auto alpha = uint8_t(255 * fade);
    const auto dark = rgb(0x05021a, alpha);
    ui.image(centered(at, 6 * r, 6 * r), art::glow, rgb(palette.mid, alpha));
    for (int i = 0; i < 24; ++i) {
        const float angle = float(i) * tau / 24;
        const auto p = polar(at, angle, r);
        const auto q = polar(at, angle + tau / 24, r);
        ui.polygon({at, p, q, at}, dark, dark);
        ui.line(p, q, r * .14f, rgb(i < 9 ? palette.bright : palette.pale, alpha));
    }
    const auto orbit = [&](float a) {
        const float x = std::cos(a) * 1.75f;
        return Point{at.x + r * x, at.y + r * (.24f * std::sin(a) - .32f * x)};
    };
    for (int i = 0; i < 16; ++i) {
        const float angle = float(i) * tau / 32;
        const auto p = orbit(angle), q = orbit(angle + tau / 32);
        ui.line(p, q, r * .36f, rgb(palette.mid, uint8_t(alpha / 2)));
        ui.line(p, q, r * .13f, rgb(palette.pale, alpha));
    }
    art::star(ui, orbit(.74f), r * .54f, rgb(palette.core, alpha));
}

void write_ink(Ui& ui, std::span<const Spells::Letter> letters, uint16_t slot,
               const Spells::Strike& hit, Point target, const lib::Cue& cue) {
    const auto spell = hit.spell;
    const auto time = timing(spell);
    const float life = float(cue.age_ms - time.impact_ms) / float(time.end_ms - time.impact_ms);
    const auto& p = cue.palette;
    if (spell == Spell::bolt) {
        // A fork spans several letters and passes behind the stems.
        const Spells::Letter* prior = nullptr;
        size_t chains = 0;
        const auto age = cue.age_ms - timing(spell).impact_ms;
        for (const auto& glyph : letters) {
            if (glyph.pose.material != slot || chains >= 7) {
                continue;
            }
            if (prior) {
                if (glyph.bounds.center().x - prior->bounds.center().x < glyph.bounds.h * 1.22f &&
                    fx::noise(glyph.byte, age / 78) % 4) {
                    continue;
                }
                arc(ui, *prior, glyph, age);
                ++chains;
            }
            prior = &glyph;
        }
    }
    // Soft light is a separate page. Group it to leave the text itself in
    // one batch, even for a whole line of small type.
    for (const auto& glyph : letters) {
        if (glyph.pose.material != slot) {
            continue;
        }
        const auto r = glyph.bounds;
        const auto color = rgb(p.mid, uint8_t(111 * glyph.pose.strength));
        ui.image(centered(r.center(), r.w + 1.8f * r.h, r.h * 2.6f), art::glow, color);
    }
    if (spell == Spell::abyss) {
        for (const auto& glyph : letters) {
            if (glyph.pose.material == slot && hit.byte == glyph.byte && glyph.bounds.h >= 16) {
                const float r = std::min(glyph.bounds.h * .37f, 18.f);
                singularity(ui, target, r * glyph.pose.strength, life, p);
                break;
            }
        }
    }
    {
        const MaterialScope surface(ui, slot);
        for (const auto& glyph : letters) {
            if (glyph.pose.material != slot) {
                continue;
            }
            const auto r = glyph.bounds;
            auto tint = glyph.pose.ink;
            tint.a = uint8_t(std::round(glyph.pose.strength * 255));
            ui.sprite(centered(r.center(), r.w * ink_width, r.h * ink_height), glyph.image,
                      {glyph.pose.angle}, tint);
        }
    }
    for (const auto& glyph : letters) {
        if (glyph.pose.material != slot) {
            continue;
        }
        const auto r = glyph.bounds;
        const auto n = fx::noise(glyph.byte, 83);
        const float h = std::min(r.h, 46.f);
        const float t = float(cue.age_ms) * .001f;
        const auto strength = glyph.pose.strength;
        if (h < 7 || strength < .23f) {
            continue;
        }
        fragment(ui, glyph, spell, target, life, p);
        if (spell == Spell::fire) {
            // Spent pieces of the stroke keep rising after the main flash.
            for (uint32_t i = 0; i < (h < 16 ? 1u : 4u); ++i) {
                const auto k = fx::noise(n, i);
                const float f = std::fmod(unit(k) + t * (.59f + .64f * unit(k >> 16)), 1.f);
                const float lift = std::sin(f * tau * .5f);
                const float x =
                    r.x + unit(k >> 16) * r.w + h * f * .52f * std::sin(7 * f + float(k % 35));
                const float y = r.y - f * h * (h < 16 ? .93f : 2.35f);
                const float w = (1 + h * .067f) * lift;
                ui.fill(centered({x, y}, w, w * (1 + f)),
                        rgb(i % 2 ? p.bright : p.pale, uint8_t(strength * lift * 255)));
            }
        } else if ((n % 3 || spell == Spell::abyss) && h >= 12) {
            const auto sparkle = .5f + .5f * std::cos(12 * t + float(n % 45));
            const float size = (1.8f + h * .24f * sparkle) * strength;
            const Point at{r.x + unit(n) * r.w, n % 2 ? r.y : r.bottom()};
            art::star(ui, at, size, rgb(p.pale, uint8_t(253 * strength)));
            art::diamond(ui, at, size * .24f, rgb(p.core));
        }
    }
}
} // namespace

void Spells::effects(Ui& ui, Point origin, Rect clip, float scale, Point wand, Rect lesson, Point word,
                     Point dial, std::span<const Letter> letters) const {
    if (!count_) {
        return;
    }
    std::array<Material, limit> materials;
    for (size_t i = 0; i < count_; ++i) {
        const auto& h = hits_[i];
        materials[i] = ink_material(h.spell, lib::cast(runes[size_t(h.spell)].effect, age(h), 42));
    }
    ui.materials(1, {materials.data(), count_});
    std::array<fx::Mark, lib::full_marks> marks;
    for (size_t i = 0; i < count_; ++i) {
        const auto& hit = hits_[i];
        const auto ms = age(hit);
        const auto timing_ = timing(hit.spell);
        const Point p{origin.x + hit.at.x, origin.y + hit.at.y};
        if (!ms || p.y < clip.y - 300 || p.y > clip.bottom() + 300) {
            continue;
        }
        const auto& rune = runes[size_t(hit.spell)];
        const auto impact = timing_.impact_ms;
        const auto release = hit.source == Source::wand ? 80u : 0u;
        if (!hit.reduced && ms > release && ms < impact) {
            // Always sample the original arc. The return flight ends in the
            // same wand or rune that sent it, even after a scroll or resize.
            Point from{origin.x - 14, p.y + 112};
            if (hit.source == Source::wand) {
                from = wand;
            } else if (hit.source == Source::rune) {
                from = Lesson::rune(lesson, size_t(hit.spell)).center();
            } else if (hit.source == Source::word) {
                from = word;
            } else if (hit.source == Source::dial) {
                from = dial;
            }
            flight(ui, from, p, float(ms - release) / float(impact - release), hit.spell, scale, marks);
        }
        // Same full-detail sampler, seed, age and palette as the C++ lesson.
        // The heading is the target sprite. The foreground sparks pass in
        // front of it and the large silhouettes stay behind the letterforms.
        const auto cue = lib::cast(rune.effect, ms, 42);
        const int px = std::max(1, int(std::round((clip.w < 500 ? 1.23f : 1.67f) * scale)));
        const float z = float(px) / scale;
        const float baseline = hit.spell == Spell::abyss  ? 27.f
                               : hit.spell == Spell::bolt ? 11.f
                                                          : 15.f;
        const fx::Grid grid{{p.x, p.y + baseline * z}, px, scale};
        fx::Sample sample{};
        if (!hit.reduced && ms < timing_.end_ms) {
            sample = lib::elemental::sample(marks, cue);
            const auto response = lib::response(cue);
            ui.image(centered({p.x, p.y - 21 * z}, 176 * z, 125 * z), art::glow,
                     rgb(cue.palette.mid, uint8_t(response.light / 2)));
            ui.image(centered(p, 122 * z, 20 * z), art::glow,
                     rgb(cue.palette.bright, uint8_t(response.light * 3 / 4)));
            fx::draw(ui, sample.ground(), grid, art::glow);
            fx::draw(ui, sample.body(), grid, art::glow);
        }
        if (ms > impact) {
            write_ink(ui, letters, uint16_t(i + 1), hit, p, cue);
        }
        fx::draw(ui, sample.front(), grid, art::glow);
    }
}

void Spells::sight(Ui& ui, Point at, Point target, Spell spell, Rect clip) {
    const auto& rune = runes[size_t(spell)];
    const auto color = rgb(rune.color);
    const auto dark = rgb(0x030c19);
    const float dx = target.x - at.x, dy = target.y - at.y;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (distance > 30) {
        // Aiming into an illustration or link still lands on real text.
        // Show the snapped point without hiding it under the instructions.
        for (int i = 0; i < 60; ++i) {
            const float end = distance - 8 - 8 * float(i);
            if (end < 33) {
                break;
            }
            art::diamond(ui, {at.x + dx * end / distance, at.y + dy * end / distance}, 1.8f, color);
        }
        ui.image(centered(target, 84, 60), art::glow, rgb(rune.color, 124));
        art::diamond(ui, target, 7, dark);
        art::diamond(ui, target, 5, color);
        art::diamond(ui, target, 2, art::paper);
    }
    for (int i = 0; i < 32; ++i) {
        const float angle = float(i) * tau / 32;
        const Point a = polar(at, angle, 29);
        const Point b = polar(at, angle + tau / 32, 29);
        ui.line(a, b, 4, dark);
        ui.line(a, b, 1.8f, color);
        if (i % 8 == 0) {
            art::diamond(ui, a, 7, dark);
            art::diamond(ui, a, 5, color);
        }
    }
    art::star(ui, at, 12, dark);
    art::star(ui, at, 8, art::paper);
    const float y = target.y < clip.center().y ? clip.bottom() - 45 : clip.y + 9;
    const auto caption = centered({clip.center().x, y + 18}, std::min(306.f, clip.w - 8), 36);
    ui.fill(caption, dark);
    ui.stroke(caption, 1, color);
    label(ui, atlas::strong, "Arrows to aim    Enter to cast    Esc to exit", caption,
          {14, art::paper, Align::center});
}

} // namespace reader
