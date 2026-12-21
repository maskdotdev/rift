#include "lesson.hpp"
#include "../../examples/starfall/catalog.hpp"
#include "art.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <rift/fx/motion.hpp>

namespace reader {
using namespace rift;
namespace {
constexpr bool small(float width) {
    return width < 540;
}
constexpr float top = 43;
constexpr float choices_height(float width) {
    return small(width) ? 80.f : 68.f;
}
Rect choice(Rect line, size_t i) {
    const float w = line.w * .25f;
    return {line.x + float(i) * w, line.y, w, line.h};
}
Rect line_of(Rect r) {
    return {r.x, r.y + top, r.w, choices_height(r.w)};
}
} // namespace
float Lesson::height(float width) {
    return top + choices_height(width) + (small(width) ? 141 : 102);
}
Rect Lesson::rune(Rect r, size_t i) {
    return choice(line_of(r), i);
}
Rect Lesson::control(Rect r, size_t i) {
    if (i == 0) {
        return {r.right() - 76, line_of(r).bottom() + 5, 70, 40};
    }
    if (i == 1) {
        return {r.x + 7, r.bottom() - 49, 44, 44};
    }
    return {r.x + 57, r.bottom() - 49, r.w - 150, 44};
}

const char* Lesson::step(const Spells& history) {
    if (history.rewinding()) {
        return "Watch the ink mend itself.";
    }
    if (history.full()) {
        return "Rewind to restore the page.";
    }
    if (history.count() > 1 && history.targeted()) {
        return "Press Rewind to mend the page.";
    }
    if (const auto* strike = history.current()) {
        constexpr const char* next[]{"Tap a word to set it on fire.", "Tap a word to freeze it.",
                                     "Tap a word to electrify it.", "Tap a word to pull it apart."};
        static_assert(std::size(next) == size_t(Spell::rewind));
        return next[size_t(strike->spell)];
    }
    return history.completed() ? "Page restored. Try another spell."
                               : "Pick a spell to hit the heading.";
}

void Lesson::choices(Ui& ui, Rect line, const Spells& history) {
    using namespace art;
    const bool compact = small(line.w);
    const bool enabled = !history.full() && !history.rewinding();
    for (size_t i = 0; i < size_t(Spell::rewind); ++i) {
        const auto& s = runes[i];
        const auto r = choice(line, i);
        const bool chosen = history.count() && history.sample().kind == s.effect;
        const auto st = ui.control(s.id, s.label, r, Role::item, enabled, chosen);
        const auto tint = rgb(s.color);
        const bool hot = chosen || st.hot || st.pressed;
        if (i) {
            ui.fill({r.x, r.y + 16, 1, r.h - 32}, border);
        }
        if (hot) {
            ui.gradient(r.inset({1, 0, 1, 0}), rgb(s.color, 0), rgb(s.color, st.pressed ? 68 : 39));
            ui.fill({r.x + 4, r.bottom() - 2, r.w - 8, 2}, tint);
        }
        const float size = compact ? 36.f : 40.f;
        const auto p = compact ? Point{r.center().x, r.y + 24} : Point{r.center().x - 26, r.center().y};
        ui.image(centered(p, 68, 63), glow, rgb(s.color, hot ? 192 : 78));
        ui.image(centered(p, size, size), icon(s.effect), rgb(0xffffff, enabled ? 255 : 147));
        const Rect title =
            compact ? Rect{r.x, r.y + 45, r.w, 27} : Rect{p.x + 26, r.y, r.right() - p.x - 26, r.h};
        label(ui, atlas::strong, s.label, title,
              {compact ? 16.f : 19.f,
               !enabled ? dim
               : hot    ? paper
                        : tint,
               compact ? Align::center : Align::start});
        if (chosen) {
            diamond(ui, {r.center().x, r.bottom() - 1}, 4, tint);
        }
        focus(ui, st, r.inset(2));
    }
}

void Lesson::paint(Ui& ui, Rect r, const Spells& history, bool copied) {
    using namespace art;
    const bool compact = small(r.w);
    const bool phone = r.w < 440;
    const int task =
        history.completed() || history.full() || (history.count() > 1 && history.targeted()) ? 3
        : history.count()                                                                    ? 2
                                                                                             : 1;
    const bool done = history.completed() && !history.count();
    const auto* move = history.current();
    const auto spell = move ? move->spell : history.selected();
    const auto& rune = runes[size_t(spell)];
    const auto color = history.rewinding() ? mint : rgb(rune.color);
    const auto line = line_of(r);
    const auto cue = history.sample();
    const auto effect = starfall::moves[size_t(cue.kind)].id + 3;
    const auto inset = phone ? 10.f : 17.f;
    const float start = r.x + inset;
    ui.gradient({r.x, r.y, r.w, line.bottom() - r.y}, rgb(0x101d31), rgb(0x0d1627));
    char text[96];
    std::snprintf(text, sizeof text, "%d / 3", task);
    label(ui, atlas::strong, done ? "Done" : text, {start, r.y + 5, 44, 33}, {15, done ? mint : gold});
    const float label_x = start + (phone ? 43 : 52);
    label(ui, atlas::strong, step(history), {label_x, r.y + 5, r.right() - label_x - 6, 33},
          {phone ? 15.f : 18.f, paper});
    if (!compact) {
        for (int i = 0; i < 3; ++i) {
            const Point p{r.right() - inset - 45 + float(i) * 19, r.y + 21};
            diamond(ui, p, 5, i < task ? (done ? mint : gold) : border);
            if (i + 1 == task && !done) {
                diamond(ui, p, 2.5f, ink);
            }
        }
    }
    choices(ui, line, history);
    const Rect code{r.x, line.bottom(), r.w, r.bottom() - line.bottom()};
    ui.fill(code, rgb(0x081320));
    ui.fill({code.x, code.y, code.w, 1}, border);
    const auto copy = control(r, 0);
    const auto copy_state = ui.control(ids[0], copied ? "Copied" : "Copy spell code", copy);
    if (copy_state.hot) {
        ui.fill(copy, border);
    }
    label(ui, atlas::strong, copied ? "Copied" : "Copy", copy,
          {15, copied ? mint : dim, Align::center});
    focus(ui, copy_state, copy);
    // Show the arguments being sampled, including at a user-chosen frame.
    const float font = compact ? 13.5f : r.w < 620 ? 14.f : 16.f;
    float x = start;
    float y = code.y + (compact ? 11.f : 13.f);
    const auto word = [&](std::string_view token, Color c) {
        const Type type{font, c};
        label(ui, atlas::mono, token, {x, y, r.right() - x, 24}, type);
        x += measure(atlas::mono, token, type).width;
    };
    const auto newline = [&] {
        x = start;
        y += 21;
    };
    word("auto ", rgb(0xc4b5fd));
    word("cue = ", paper);
    word("lib::cast(", mint);
    if (compact) {
        newline();
        word("  ", paper);
    }
    word("lib::Kind::", paper);
    word(effect, rgb(rune.color));
    word(", ", dim);
    if (compact) {
        newline();
        word("  ", paper);
    }
    std::snprintf(text, sizeof text, "%u", cue.age_ms);
    word(text, gold);
    word(", ", dim);
    word("42", gold);
    word(");", paper);

    const auto play = control(r, 1);
    const bool running = history.animating();
    const bool replay = history.time() == history.end();
    const auto state = ui.control(ids[1],
                                  running  ? "Pause spell"
                                  : replay ? "Replay spell"
                                           : "Play spell",
                                  play);
    const auto c = state.hot ? paper : mint;
    const auto p = play.center();
    if (state.hot) {
        ui.fill(play, border);
    }
    if (running) {
        ui.fill({p.x - 6, p.y - 8, 4, 16}, c);
        ui.fill({p.x + 2, p.y - 8, 4, 16}, c);
    } else {
        ui.polygon({{{p.x - 5, p.y - 9}, {p.x + 9, p.y}, {p.x - 5, p.y + 9}, {p.x - 5, p.y + 9}}}, c,
                   c);
    }
    focus(ui, state, play);
    const auto track = control(r, 2);
    const auto slider = ui.control(ids[2], "Spell time in milliseconds", track, Role::target);
    const float mid = track.center().y;
    const float head = track.x + history.progress() * track.w;
    for (int i = 0; i <= 40; ++i) {
        const float tick = track.x + float(i) / 40 * track.w;
        const float h = i % 5 == 0 ? 8.f : 3.f;
        ui.fill({tick, mid - h - 4, 1, h}, tick < head ? rgb(rune.color, 154) : rgb(0x415069));
    }
    ui.fill({track.x, mid - 1, track.w, 3}, rgb(0x37445a));
    if (head > track.x) {
        ui.fill({track.x, mid - 1, head - track.x, 3}, color);
    }
    const auto impact = [&](uint32_t t, Spell s) {
        const float at = track.x + float(t + timing(s).impact_ms) / float(history.end()) * track.w;
        diamond(ui, {at, mid}, 5, rgb(runes[size_t(s)].color));
    };
    if (!history.count()) {
        impact(0, spell);
    }
    for (const auto& h : history.strikes()) {
        impact(h.birth, h.spell);
    }
    ui.image(centered({head, mid}, 48, 45), glow, rgb(rune.color, 170));
    diamond(ui, {head, mid}, slider.hot || slider.pressed ? 10.f : 8.f, paper);
    diamond(ui, {head, mid}, 4, color);
    focus(ui, slider, track);
    std::snprintf(text, sizeof text, "%u ms", history.time());
    label(ui, atlas::mono, text, {track.right() + 8, track.y, 72, track.h}, {14, paper, Align::end});
    ui.stroke(r, 1, border);
}

Rect Lesson::face(Rect r) {
    const float d = r.w < 500 ? 92.f : std::min(163.f, r.w * .245f);
    return centered({r.right() - (r.w < 500 ? .72f : .87f) * d, r.y + r.h * (r.w < 500 ? .34f : .48f)},
                    d, d);
}

void Lesson::dial(Ui& ui, Rect r, const Spells& history) {
    using namespace art;
    const bool small = r.w < 500;
    const auto face = Lesson::face(r);
    const auto st =
        ui.control(ids[3], history.count() ? "Turn the clock back" : "Start the clock with Fire", face);
    const Point p = face.center();
    const float radius = face.w * .5f;
    const float z = radius / 80;
    constexpr float tau = 6.28318530718f;
    const float time = float(history.time()) / 1000;
    const auto at = [&](float angle, float distance) {
        const auto a = tau * angle;
        return Point{p.x + std::sin(a) * radius * distance, p.y - std::cos(a) * radius * distance};
    };
    const auto ring = [&](float distance, int count, float width, Color color, float phase = 0) {
        auto a = at(phase, distance);
        for (int i = 1; i <= count; ++i) {
            const auto b = at(phase + float(i) / float(count), distance);
            ui.line(a, b, width, color);
            a = b;
        }
    };
    const Clip clip(ui, r);
    // A quiet horizon behind the real Markdown heading. The night sky fades
    // into the page on the left, leaving space for the flying letters.
    const float sky = r.h / 180;
    const Rect skybox{r.right() - sky * 526, r.y, 526 * sky, 263 * sky};
    ui.image(skybox, tile(0, 0, 526, 263), rgb(0xd5efff, 155));
    const float left = std::max(r.x, skybox.x);
    const float edge = r.right() - r.w * .18f;
    const auto dark = rgb(0x07101c);
    ui.polygon({{{left, r.y}, {left, r.bottom()}, {edge, r.bottom()}, {edge, r.y}}}, dark,
               rgb(0x07101c, 62));
    ui.gradient(r, dark, rgb(0x07101c, 0));
    ui.gradient({r.x, r.center().y, r.w, r.h * .5f}, rgb(0x07101c, 0), rgb(0x07101c, 235));
    ui.image(centered(p, 5 * radius, 4 * radius), glow, rgb(0x2f95e8, 180));
    ui.image(centered(p, 3.2f * radius, 3.2f * radius), glow, rgb(0x05122d, 253));
    for (unsigned i = 0; i < 53; ++i) {
        const auto n = fx::noise(2367, i);
        const float x = float(n % 1024) / 1024;
        const float y = float((n >> 10) % 1024) / 1024;
        const auto a = uint8_t(90 + 134 * x);
        const auto pt = Point{r.x + r.w * x, r.y + r.h * y * .85f};
        star(ui, pt, i % 7 == 0 ? 3.5f : 1.3f, rgb(i % 4 ? 0x7cbffc : 0xffde8d, a));
    }

    // Twelve brass hour markers, a moving star wheel and two hands. All
    // angles are sampled from the article clock, including when scrubbing.
    ring(1.08f, 64, 1, rgb(0x61dfee, 112));
    ring(1, 64, 2, st.hot ? paper : gold);
    ring(.93f, 64, 1, rgb(0x93acab));
    ring(.71f, 48, 1, rgb(0x74dfef, 139));
    ring(.63f, 12, 1.2f, rgb(0x5ed7dd, 143), -time / 12);
    ring(.38f, 6, 1.3f, rgb(0x78eff2, 165), time / 7);
    for (int i = 0; i < 60; ++i) {
        const float a = float(i) / 60;
        if (i % 5) {
            ui.line(at(a, .84f), at(a, .9f), 1, rgb(0x9ad4e1, 164));
        } else {
            const float base = a - time / 12;
            ui.line(at(base, .63f), at(base + 1.f / 3, .63f), 1, rgb(0x5fd4f6, 105));
            diamond(ui, at(base, .63f), 2.4f * z, rgb(0xb7edff));
            const auto q = at(a, 1);
            diamond(ui, q, 5 * z, ink);
            diamond(ui, q, 3.4f * z, gold);
            ui.line(at(a, .76f), at(a, .91f), 2, art::gold);
            if (i % 15 == 0) {
                ui.image(centered(q, 46 * z, 46 * z), glow, rgb(0x4ddff4, 232));
                star(ui, q, 13 * z, mint);
                diamond(ui, q, 4 * z, paper);
            }
        }
    }
    const auto hand = [&](float t, float length, Color c) {
        const auto l = at(t - .25f, .038f), rr = at(t + .25f, .038f);
        ui.line(at(t, -.16f), at(t, length), 6 * z, rgb(0x051427, 210));
        ui.polygon({{at(t, length), l, at(t, -.17f), rr}}, paper, c);
        diamond(ui, at(t, length), 4.5f * z, c);
    };
    const float minute = .11f + float(history.time()) / turn_ms;
    const float hour = -.17f + time / 12;
    ui.image(centered(at(minute, .86f), 56 * z, 56 * z), glow, rgb(0x68fff0, 242));
    hand(hour, .54f, gold);
    hand(minute, .86f, mint);
    ui.image(centered(p, 52 * z, 52 * z), glow, rgb(0x56dfff, 230));
    diamond(ui, p, 9 * z, gold);
    diamond(ui, p, 6 * z, ink);
    diamond(ui, p, 3.5f * z, mint);
    if (st.focused || st.hot) {
        ring(1.12f, 64, 2, paper);
    }
    const float y = r.bottom() - 2;
    ui.fill({r.x, y, r.w, 1}, rgb(0x274559));
    ui.fill({r.x, y, 35, 1}, mint);
    diamond(ui, {r.x + 38, y}, 3.5f, mint);
    if (!small) {
        const float x = r.x + 1;
        star(ui, {x + 7, r.y + 44}, 7, gold);
        label(ui, atlas::strong, "TIME MAGIC", {x + 24, r.y + 32, 190, 24},
              {13, gold, Align::start, 1.6f});
    }
}

void Lesson::rewind(Ui& ui, Rect r, const Spells& history, bool trip, float travel) {
    using namespace art;
    const auto& rune = runes[size_t(Spell::rewind)];
    const auto s = ui.control(rune.id, rune.label, r);
    const bool active = history.count() || trip;
    const float f = history.count() ? history.progress() : travel;
    const auto tint = s.hot || active ? mint : paper;
    if (s.hot || active) {
        ui.gradient(r, rgb(0x194847, 190), rgb(0x0a252e, 184));
        ui.fill({r.x, r.bottom() - 2, r.w * f, 2}, mint);
    }
    const float inset = r.w < 96 ? 15.f : 19.f;
    const Point p{r.x + inset, r.center().y};
    Spells::clock(ui, p, 11, -f * 6.2831853f, tint);
    label(ui, atlas::strong, "Rewind", {p.x + 17, r.y, r.w - inset - 17, r.h}, {16, tint});
    focus(ui, s, r);
}
} // namespace reader
