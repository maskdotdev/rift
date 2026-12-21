#include "spells.hpp"
#include "art.hpp"
#include "lesson.hpp"
#include <algorithm>
#include <cmath>
#include <rift/fx/draw.hpp>
#include <rift/fx/elemental.hpp>
#include <rift/fx/motion.hpp>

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
void flight(Ui& ui, Point start, Point end, float t, uint32_t tint) {
    // Quadratic arc from the rune into the document. Rewind samples the
    // identical path at the identical time, including the tail of the trail.
    // Keep the arc monotone along the flight direction. The previous
    // control point overshot a nearby target and then doubled back.
    const float bend = std::clamp((end.x - start.x) * .12f, -49.f, 49.f);
    const float lift = std::clamp(std::abs(end.x - start.x) * .5f, 65.f, 172.f);
    const auto arc = [&](float f) {
        return Point{start.x + (end.x - start.x) * f + 4 * bend * f * (1 - f),
                     start.y + (end.y - start.y) * f - lift * f * (1 - f)};
    };
    const float intensity = smooth(t * 8) * (1 - smooth((t - 1) * 3));
    const float core = smooth(t * 8) * (1 - smooth((t - .9f) * 5));
    const Point p = arc(clamp(t));
    Point prev = p;
    for (int i = 1; i <= 16; ++i) {
        const float h = 1 - float(i) / 17;
        const Point next = arc(clamp(t - float(i) * .026f));
        ui.line(prev, next, 14 * h, rgb(tint, uint8_t(66 * h * intensity)));
        ui.line(prev, next, 4 * h, rgb(tint, uint8_t(222 * h * intensity)));
        if (i % 3 == 0) {
            art::star(ui, {next.x, next.y + (i % 2 ? 1.f : -1.f) * float(i)}, 4 * h,
                      rgb(tint, uint8_t(245 * intensity)));
        }
        prev = next;
    }
    ui.image(centered(p, 94, 94), art::glow, rgb(tint, uint8_t(246 * core)));
    art::star(ui, p, 17 * core, rgb(tint));
    art::star(ui, p, 10 * core, rgb(0xffffff));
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

Spells::Pose Spells::pose(Point p, uint32_t byte, Color base, float drop) const {
    Pose result{{}, 0, base};
    // A new strike takes over a displaced letter as its shock wave arrives.
    // Weigh the poses in time order so even two moving waves can run backwards.
    float displaced = 0;
    for (size_t i = 1; i <= count_; ++i) {
        const auto& h = hits_[i - 1];
        const float dx = p.x - h.at.x, dy = p.y - h.at.y;
        const float d2 = dx * dx + dy * dy * 2.25f;
        if (d2 > 155 * 155 || std::abs(dy) >= 78) {
            continue;
        }
        const float d = std::sqrt(d2);
        const auto seed = fx::noise(h.byte + uint32_t(i) * 837, byte);
        const float a = unit(seed), b = unit(seed >> 16);
        const float power =
            (1 - smooth((d - 39 - a * 16) / 100)) * (1 - smooth((std::abs(dy) - 46) / 32));
        const auto when = timing(h.spell);
        const float delay = d * .65f + b * 28;
        const auto active = float(when.end_ms - when.impact_ms);
        const float t = clamp((float(age(h)) - float(when.impact_ms) - delay) / (active - 145));
        if (power <= 0 || t <= 0) {
            continue;
        }
        const float kick = smooth(t * 5);
        const float progress = 1 - (1 - t) * (1 - t);
        const float sign = dx >= 0 ? 1.f : -1.f;
        float x = 0, y = 0, rotation = 0;
        switch (h.spell) {
        case Spell::fire: {
            // Ballistic arc, short bounce and a scattered pile of hot type.
            const float f = std::min(1.f, t / (.68f + .13f * a));
            const float bounce = clamp((t - .68f - .13f * a) / (.32f - .13f * a));
            x = (dx * .8f + (a - .5f) * 118) * progress;
            const float floor = std::min(95 - dy + b * 18, std::max(0.f, drop));
            y = floor * f * f - (180 + b * 200) * f * (1 - f) - 74 * bounce * (1 - bounce);
            rotation = (a - .5f) * 8 * progress;
            break;
        }
        case Spell::frost: {
            // Letters freeze in small groups, then shear apart along the fault.
            const float facet = std::floor((dx + .4f * dy + 140) / 29);
            const float shear = std::sin(facet * 5.1f);
            x = sign * (7 + std::abs(shear) * 14) * kick;
            y = (shear * 34 + (b - .5f) * 7) * smooth((t - .08f) * 3);
            rotation = shear * .52f * kick;
            break;
        }
        case Spell::bolt: {
            const float flank = dx + 11 * std::sin(dy * .081f) > 0 ? 1.f : -1.f;
            const float shock = std::sin(t * 25) * (1 - progress);
            x = flank * (32 + 25 * a + shock * 18) * kick;
            y = (flank * 18 + dy * .34f + (b - .5f) * 32 + 23 * shock) * kick;
            rotation = (flank * .22f + (b - .5f) * .9f + shock) * kick;
            break;
        }
        case Spell::abyss: {
            const float angle = std::atan2(dy, dx) + (2.4f + a) * progress;
            const float radius =
                (std::sqrt(dx * dx + dy * dy) * (1 - progress) + (21 + b * 34) * progress);
            x = std::cos(angle) * radius - dx;
            y = std::sin(angle) * radius - dy;
            rotation = angle * progress;
            break;
        }
        default:
            break;
        }
        const float strength = power * kick;
        const float keep = 1 - strength;
        const float force = power * (1 - displaced * (1 - kick)) * (h.reduced ? .24f : 1.f);
        result.delta = {result.delta.x * keep + x * force, result.delta.y * keep + y * force};
        result.angle = result.angle * keep + rotation * force;
        const Color color = rgb(runes[size_t(h.spell)].color);
        result.ink = blend(result.ink, color, strength);
        displaced = displaced * keep + strength;
    }
    return result;
}

void Spells::effects(Ui& ui, Point origin, Rect clip, float scale, Point wand, Rect lesson, Point word,
                     Point dial) const {
    std::array<fx::Mark, lib::compact_marks> marks;
    for (const auto& hit : strikes()) {
        const auto ms = age(hit);
        const auto timing_ = timing(hit.spell);
        const Point p{origin.x + hit.at.x, origin.y + hit.at.y};
        if (!ms || hit.reduced || p.y < clip.y - 210 || p.y > clip.bottom() + 210) {
            continue;
        }
        const auto& rune = runes[size_t(hit.spell)];
        const auto impact = timing_.impact_ms;
        const auto release = hit.source == Source::wand ? 80u : 0u;
        if (ms > release && ms < impact + (impact - release) / 3) {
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
            flight(ui, from, p, float(ms - release) / float(impact - release), rune.color);
        }
        if (ms < timing_.end_ms) {
            // This is the same sampler, seed, budget and age as the live C++
            // example. The reader owns the trajectories of the letters.
            const auto cue = lib::cast(rune.effect, ms, 42);
            const auto sample = lib::elemental::sample(marks, cue);
            const int px = std::max(1, int(std::round((clip.w < 500 ? 1.15f : 1.65f) * scale)));
            const fx::Grid grid{{p.x, p.y + 25 * float(px) / scale}, px, scale};
            fx::draw(ui, sample.marks, grid, art::glow);
        }
        if (ms <= impact) {
            continue;
        }
        const float t = clamp(float(ms - impact) / float(timing_.end_ms - impact));
        const float fade = smooth(t * 10) * (1 - smooth((t - .28f) / .72f));
        const float radius = 8 + 113 * (1 - (1 - t) * (1 - t) * (1 - t));
        for (uint32_t i = 0; i < 40; ++i) {
            const auto n = fx::noise(hit.byte, i + 102);
            const float f = unit(n), b = unit(n >> 16);
            const Point q =
                polar(p, tau * f + (hit.spell == Spell::abyss ? 3 * t : 0), radius * (.32f + b));
            const Color ink = rgb(rune.color, uint8_t(235 * fade));
            if (i % 6 == 0) {
                art::star(ui, q, 2 + fade * b * 5, ink);
            } else {
                ui.fill(centered(q, 1.5f + b * 2, 1.5f + b * 2), ink);
            }
        }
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
