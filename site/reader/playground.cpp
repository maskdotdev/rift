#include "playground.hpp"
#include "../../examples/starfall/catalog.hpp"
#include "art.hpp"
#include "beacon.hpp"
#include "island.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <rift/fx/draw.hpp>
#include <rift/fx/library.hpp>

namespace reader {
namespace {
using namespace rift;
using namespace art;
using Effect = lib::Kind;
constexpr const char* stage_ids[]{"demo.prev", "demo.next", "demo.pause", "demo.peak",
                                  "demo.code", "demo.pack", "demo.copy"};
constexpr const char* way_ids[]{"demo.harbor", "demo.grove", "demo.reef", "demo.travel"};
constexpr const char* action_ids[]{"demo.cast", "demo.disable"};
constexpr const char* stops[]{"Harbor", "Grove", "Reef"};

constexpr bool narrow(float w) {
    return w < 510;
}
constexpr float strip(float w) {
    return narrow(w) ? 106.f : 62.f;
}
void button(Ui& ui, Rect r, const char* id, std::string_view title, std::string_view purpose,
            bool enabled = true, bool selected = false, Role role = Role::button,
            bool primary = false) {
    const auto s = ui.control(id, purpose, r, role, enabled, selected);
    const auto color = !enabled ? dim : s.hot || selected || primary ? mint : paper;
    ui.fill(r, rgb(s.pressed ? 0x255052 : s.hot || primary || selected ? 0x173540 : 0x111c30));
    ui.stroke(r, 1, primary || s.hot || selected ? mint : border);
    if (selected) {
        diamond(ui, {r.x + 9, r.center().y}, 3, mint);
    }
    rift::label(ui, atlas::strong, title, r.inset(4), {15, color, Align::center});
    focus(ui, s, r);
}
void arrow_button(Ui& ui, Rect r, int direction) {
    const bool prev = direction < 0;
    button(ui, r, prev ? "demo.prev" : "demo.next", "", prev ? "Previous effect" : "Next effect");
    const auto p = r.center();
    const float dx = float(direction) * 3;
    ui.line({p.x - dx, p.y - 6}, {p.x + dx, p.y}, 2, paper);
    ui.line({p.x + dx, p.y}, {p.x - dx, p.y + 6}, 2, paper);
}
void scenery(Ui& ui, Rect r, Point floor, float cell, uint32_t wind) {
    ui.fill(r, ink);
    const float w = std::max(576 * cell, r.w);
    const float z = w / 576;
    const Rect back{std::clamp(floor.x - 288 * z, r.right() - w, r.x), floor.y - 178 * z, w, 288 * z};
    ui.image(back, tile(0, 0, 576, 288));
    for (int i = 0; i < 64; ++i) {
        const auto n = fx::noise(845, uint32_t(i));
        const float a = fx::wave(int(wind) * (i % 3 + 1) / 6 + int(n % 1024));
        if (a < 0) {
            continue;
        }
        const Point p{r.x + r.w * float(n % 1024) / 1024, r.y + r.h * float((n >> 10) % 524) / 1024};
        star(ui, p, 1 + (i % 5 ? 1 : 3) * a, rgb(0xdafaff, uint8_t(210 * a)));
    }
    ui.image({floor.x - 176 * cell, floor.y - 20 * cell, 352 * cell, 46 * cell}, tile(0, 288, 352, 46));
}
void player(Ui& ui, Point foot, float cell, int pose, int row) {
    ui.image(centered(foot, 50 * cell, 11 * cell), glow, rgb(0x00081a, 200));
    ui.sprite({foot.x - (row ? 41 : 38) * cell, foot.y - 64 * cell, 80 * cell, 74 * cell},
              actor(pose, row), {.flip_x = row != 0});
}
} // namespace

float Playground::height(Demo kind, float w) {
    if (kind == Demo::intro) {
        return narrow(w) ? 196.f : 265.f;
    }
    if (kind == Demo::waystone) {
        return narrow(w) ? 356.f : 276.f;
    }
    if (kind == Demo::controls) {
        return narrow(w) ? 208.f : 176.f;
    }
    return (narrow(w) ? 230.f : 266.f) + strip(w);
}
void Playground::open(Demo kind, bool reduced) {
    *this = {};
    kind_ = kind;
    choose(kind == Demo::combat ? Effect::slash : Effect::inferno, reduced);
    if (theatre() && !reduced) {
        hold_ = 900;
    }
}
void Playground::reduce_motion() {
    if (theatre()) {
        paused_ = true;
    }
    if (returning_) {
        rewind_trip(true);
    } else if (remaining_ && !paused_) {
        remaining_ = 0;
        origin_ = destination_;
    }
}
void Playground::choose(Effect effect, bool reduced) {
    if (!theatre() || (kind_ == Demo::combat && effect >= Effect::inferno)) {
        return;
    }
    choice_ = uint32_t(effect);
    age_ = starfall::moves[choice_].peak;
    hold_ = 0;
    paused_ = paused_ || reduced;
}
bool Playground::animating() const {
    return (theatre() || traveling()) && !paused_;
}
void Playground::advance(uint32_t ms) {
    if (paused_) {
        return;
    }
    if (returning_) {
        remaining_ += std::min(ms, trip_ms_ - remaining_);
        if (remaining_ == trip_ms_) {
            rewind_trip(true);
        }
    } else if (remaining_) {
        remaining_ -= std::min(ms, remaining_);
        if (!remaining_) {
            origin_ = destination_;
        }
    } else if (theatre()) {
        const auto& entry = lib::catalog[choice_];
        const auto cycle = entry.time.end_ms + (entry.loop ? 0u : 540u);
        const auto held = std::min(hold_, ms);
        hold_ -= held;
        age_ = uint32_t((uint64_t(age_) + ms - held) % cycle);
        wind_ = uint32_t((uint64_t(wind_) + ms) % 6144);
    }
}
std::string_view Playground::target(uint32_t i) const {
    const auto ids = theatre()                 ? std::span<const char* const>(stage_ids)
                     : kind_ == Demo::waystone ? std::span<const char* const>(way_ids)
                     : kind_ == Demo::controls ? std::span<const char* const>(action_ids)
                                               : std::span<const char* const>{};
    if (i >= ids.size()) {
        return {};
    }
    const std::string_view id = ids[i];
    if ((id == "demo.pack" && kind_ == Demo::combat) || (id == "demo.copy" && !code_)) {
        return {};
    }
    return id;
}
std::string_view Playground::effect_id() const {
    return starfall::moves[choice_].id + 3;
}
std::string_view Playground::status() const {
    if (kind_ == Demo::waystone) {
        if (paused_) {
            return halfway_status_;
        }
        return returning_ ? "Rewinding trip" : remaining_ ? "Traveling" : stops[origin_];
    }
    if (kind_ == Demo::controls) {
        return disabled_ ? "Disabled" : age_ ? "Shield raised" : "Ready";
    }
    return theatre() ? lib::catalog[choice_].name : "";
}
bool Playground::intent(std::string_view id, bool reduced) {
    if (theatre()) {
        const auto count = kind_ == Demo::combat ? uint32_t(Effect::inferno) : uint32_t(Effect::count);
        if (id == "demo.next" || id == "demo.prev") {
            choose(Effect((choice_ + (id == "demo.next" ? 1 : count - 1)) % count), false);
        } else if (id == "demo.pack" && kind_ != Demo::combat) {
            const auto pack = size_t(lib::catalog[choice_].pack);
            choose(starfall::tabs[(pack + 1) % std::size(starfall::tabs)].first, false);
        } else if (id == "demo.pause") {
            paused_ = !paused_;
            hold_ = 0;
            if (!paused_) {
                code_ = false;
            }
        } else if (id == "demo.peak") {
            paused_ = true;
            age_ = starfall::moves[choice_].peak;
        } else if (id == "demo.code") {
            code_ = !code_;
            if (code_) {
                paused_ = true;
            }
        } else {
            return false;
        }
        return true;
    }
    if (kind_ == Demo::waystone && id.starts_with("trace.")) {
        if (id == check_ids[0]) {
            duration_ = duration_ == 750 ? 400 : 750;
        } else if (id == check_ids[1]) {
            wait_ = wait_ == 749 ? 399 : 749;
        } else if (id != check_ids[2]) {
            return false;
        }
        result_ = id == check_ids[2] ? run_check() : Result::ready;
        return true;
    }
    if (kind_ == Demo::waystone && paused_ && id == "demo.travel") {
        paused_ = false;
        if (reduced) {
            reduce_motion();
        }
        return true;
    }
    if (kind_ == Demo::waystone && !traveling()) {
        if (id == "demo.travel" && origin_ != destination_) {
            previous_ = origin_;
            can_return_ = true;
            trip_ms_ = duration_;
            remaining_ = trip_ms_;
            if (reduced) {
                reduce_motion();
            }
            return true;
        }
        for (uint32_t i = 0; i < std::size(stops); ++i) {
            if (id == way_ids[i]) {
                destination_ = i;
                return true;
            }
        }
    }
    if (kind_ == Demo::controls) {
        if (id == "demo.cast" && !disabled_) {
            age_ ^= 1;
        } else if (id == "demo.disable") {
            disabled_ = !disabled_;
        } else {
            return false;
        }
        return true;
    }
    return false;
}

void Playground::paint(Ui& ui, Rect r, float scale, bool copied) const {
    const Clip clip(ui, r);
    ui.gradient(r, rgb(0x14213a), rgb(0x0b1322));
    if (theatre()) {
        scene(ui, r, scale, copied);
    } else if (kind_ == Demo::waystone) {
        island(ui, r, scale);
    } else if (kind_ == Demo::controls) {
        controls(ui, r);
    }
    ui.stroke(r, 1, border);
}

namespace {
int art_pixel(float width, float scale) {
    const float h = narrow(width) ? 230.f : 266.f;
    return std::clamp(int(std::round(std::min(width / 243, h / 126) * scale)), 1, 256);
}
} // namespace

int Playground::source_x(float width, float scale) const {
    const float z = float(art_pixel(width, scale)) / scale;
    const bool melee = lib::catalog[choice_].pack == lib::Pack::combat;
    const float gap = std::min(z * (melee ? 29 : 49), width * .225f);
    return 33 - int(std::round(2 * gap / z));
}

namespace {
struct Mage {
    float z;
    Point foot;
    explicit Mage(Rect r, float scale) {
        const float em = narrow(r.w) ? 2.35f : 3.05f;
        z = std::max(1.f, std::round(em * scale)) / scale;
        foot = {std::round((r.x + r.w * (narrow(r.w) ? .738f : .755f)) * scale) / scale,
                std::round((r.bottom() - (narrow(r.w) ? 25 : 38)) * scale) / scale};
    }
    Point gem(int pose) const {
        const float x = pose == 3 ? 33.f : 18.f;
        const float y = pose == 3 ? 32.f : pose == 2 ? 53.f : 44.f;
        return {foot.x - x * z, foot.y - y * z};
    }
};
} // namespace
Point Playground::wand(Rect r, float scale) {
    return Mage(r, scale).gem(3);
}
void Playground::cover(Ui& ui, Rect r, float scale, const Spells& history) {
    const Clip clip(ui, r);
    const bool phone = narrow(r.w);
    const Mage mage(r, scale);
    const float z = mage.z;
    const auto p = mage.foot;
    const auto* hit = history.current();
    const bool cast = hit && hit->source == Spells::Source::wand && !hit->reduced;
    const auto cue = history.sample();
    const uint32_t ms = cast ? cue.age_ms : 0;
    const auto color = ms ? runes[size_t(hit->spell)].color : 0x58e9ffu;
    const auto impact = lib::catalog[size_t(cue.kind)].time.impact_ms;
    const float power =
        ms ? std::clamp(std::min(float(ms) / 92, (float(impact + 370) - float(ms)) / 370), 0.f, 1.f)
           : 0;
    const int pose = ms == 0 || ms > impact + 370 ? 0 : ms < 80 ? 2 : ms <= impact ? 3 : 4;
    // The hero and the flying spell share one clock. Idle scenery is still
    // so the page sleeps when the last spark is gone.
    const float cell = phone ? 1.55f : 2;
    scenery(ui, r, {r.x + r.w * (phone ? .84f : .70f), p.y}, cell, cast ? history.time() : 0);
    const auto dark = rgb(0x070e1d, 248);
    const auto end = r.x + r.w * (phone ? .68f : .59f);
    ui.polygon({{{r.x, r.y}, {r.x, r.bottom()}, {end, r.bottom()}, {end, r.y}}}, dark,
               rgb(0x070e1d, 0));
    ui.gradient({r.x, r.bottom() - 44, r.w, 44}, rgb(0x101d31, 0), rgb(0x101d31, 238));
    const auto gem = mage.gem(pose);
    ui.image(centered(p, 80 * z, 16 * z), glow, rgb(0x010820, 242));
    ui.image(centered({p.x, p.y - 26 * z}, 111 * z, 96 * z), glow,
             rgb(color, uint8_t(84 + 130 * power)));
    ui.sprite({p.x - 42 * z, p.y - 64 * z, 80 * z, 74 * z}, actor(pose, 0), {.flip_x = true});
    ui.image(centered(gem, 42 * z, 42 * z), glow, rgb(color, uint8_t(120 + 120 * power)));
    star(ui, gem, 6 + 13 * power, paper);
    const auto x = r.x + (phone ? 19 : 35);
    // Leave the sky clear while letters from the title arc through it.
    auto caption = gold;
    for (const auto& strike : history.strikes()) {
        if (strike.source != Spells::Source::wand || strike.reduced || strike.at.y > r.h) {
            continue;
        }
        const float age = float(history.time()) - float(strike.birth + timing(strike.spell).impact_ms);
        const float visibility = std::clamp((std::abs(age - 319) - 278) / 110, 0.f, 1.f);
        caption.a = std::min(caption.a, uint8_t(255 * visibility));
    }
    label(ui, atlas::strong, "GAME UI IN C++20", {x, r.y + (phone ? 10.f : 28.f), 210, 26},
          {phone ? 11.f : 14.f, caption, Align::start, phone ? .9f : 1.9f});
    ui.stroke(r, 1, border);
}

void Playground::scene(Ui& ui, Rect r, float scale, bool copied) const {
    const bool small = narrow(r.w);
    const Rect stage{r.x, r.y, r.w, r.h - strip(r.w)};
    const auto& entry = lib::catalog[choice_];
    const auto kind = entry.kind;
    auto cue = lib::cast(kind, age_, 42);
    cue.surface = lib::Surface::water;
    const int px = art_pixel(r.w, scale);
    const float z = float(px) / scale;
    const Point floor{stage.center().x, stage.bottom() - 32 * z};
    const float gap = float(33 - source_x(r.w, scale)) * z * .5f;
    const bool duel = entry.pack <= lib::Pack::projectiles;
    const Point foe{floor.x + (duel ? gap : 0), floor.y};
    const Point mage{floor.x - (duel ? gap : 0), floor.y};
    cue.source_x = int16_t(source_x(r.w, scale));
    cue.source_y = -32;
    std::array<fx::Mark, lib::full_marks> marks;
    const auto sample = lib::sample(marks, cue);
    {
        const Clip clip(ui, stage);
        scenery(ui, stage, floor, z, wind_);
        const auto aura = lib::response(cue);
        const auto t = int(age_) - int(entry.time.impact_ms);
        const fx::Grid grid{foe, px, scale};
        ui.image(centered({foe.x, foe.y - 27 * z}, 180 * z, 132 * z), glow,
                 rgb(entry.palette.mid, uint8_t(aura.light / 2)));
        fx::draw(ui, sample.ground(), grid, glow);
        const int idle = int(wind_ / 768 % 2);
        player(ui, {mage.x, mage.y - float(duel ? 0 : aura.lift) * z}, z,
               duel ? (t < 0     ? 2
                       : t < 255 ? 3
                       : t < 470 ? 4
                                 : idle)
                    : idle,
               0);
        if (duel) {
            player(ui, {foe.x, foe.y - float(aura.lift) * z}, z, t >= 0 && t < 240 ? 3 : idle, 1);
        }
        fx::draw(ui, sample.body(), grid, glow);
        fx::draw(ui, sample.front(), grid, glow);
        if (code_) {
            const float top = stage.y + 8;
            const float x = stage.x + 8;
            const Rect pane{x, top, stage.right() - x - 8, stage.bottom() - top - 8};
            ui.fill(pane, rgb(0x070e1d, 244));
            ui.stroke(pane, 1, border);
            char line[94];
            const float dy = pane.h < 190 ? 18.f : 23.f;
            const auto row = [&](int i, std::string_view s, Color c) {
                rift::label(ui, atlas::mono, s, {x + 10, top + 8 + float(i) * dy, pane.w - 20, dy},
                            {pane.w < 320   ? 11.5f
                             : pane.w < 365 ? 13.f
                                            : 15.f,
                             c});
            };
            row(0, "auto cue = lib::cast(", paper);
            std::snprintf(line, sizeof line, "  lib::Kind::%s, %u, 42);", effect_id().data(), age_);
            row(1, line, gold);
            row(2, "cue.surface = lib::Surface::water;", paper);
            std::snprintf(line, sizeof line, "cue.source_x = %d;", int(cue.source_x));
            row(3, line, paper);
            row(4, "cue.source_y = -32;", paper);
            row(5, "return lib::sample(marks, cue);", mint);
            std::snprintf(line, sizeof line, "%u marks at %u ms", unsigned(sample.marks.size()), age_);
            const auto foot = pane.bottom() - 41;
            rift::label(ui, atlas::body, line, {x + 10, foot, pane.w - 116, 34}, {14, dim});
            button(ui, {pane.right() - 99, foot, 91, 34}, "demo.copy", copied ? "Copied" : "Copy C++",
                   copied ? "Copied" : "Copy C++ sample");
        }
    }
    const float t = std::min(1.f, float(age_) / float(entry.time.end_ms));
    const Rect bar{r.x, stage.bottom(), r.w, strip(r.w)};
    ui.fill(bar, rgb(0x0d1728));
    ui.fill({bar.x, bar.y - 2, bar.w * t, 2}, paused_ ? mint : gold);
    const float margin = small ? 8.f : 12.f, y = bar.y + (small ? 6 : 10);
    const float right = bar.right() - margin;
    const float group = small ? bar.w - 2 * margin : std::min(290.f, bar.w * .48f);
    const float next = (small ? right : right - group - 10) - 40;
    arrow_button(ui, {bar.x + margin, y, 40, 42}, -1);
    arrow_button(ui, {next, y, 40, 42}, 1);
    const Rect title{bar.x + margin + 47, y, next - bar.x - margin - 54, 42};
    const size_t pack = size_t(entry.pack);
    const bool can_switch = kind_ != Demo::combat;
    char caption[96];
    State state{};
    if (can_switch) {
        const auto& to = starfall::tabs[(pack + 1) % std::size(starfall::tabs)];
        std::snprintf(caption, sizeof caption, "%.*s. Next pack: %s", int(entry.name.size()),
                      entry.name.data(), to.title);
        state = ui.control("demo.pack", caption, title);
        if (state.hot) {
            ui.fill(title, rgb(0x173540));
        }
        const auto p = Point{title.right() - 10, title.center().y};
        for (const float dx : {-3.f, 3.f}) {
            ui.line({p.x + dx - 2, p.y - 4}, {p.x + dx + 2, p.y}, 1.5f, mint);
            ui.line({p.x + dx + 2, p.y}, {p.x + dx - 2, p.y + 4}, 1.5f, mint);
        }
    }
    const float text_x = title.w < 160 ? 4.f : 39.f;
    if (text_x > 4) {
        ui.image(centered({title.x + 16, title.center().y}, 32, 32), icon(kind));
    }
    const auto text = title.inset({text_x, 0, can_switch ? 21.f : 0.f, 0});
    rift::label(ui, atlas::strong, entry.name, {text.x, y, text.w, 23}, {17, paper});
    const char* pack_title = starfall::tabs[pack].title;
    const unsigned count = can_switch ? unsigned(Effect::count) : unsigned(Effect::inferno);
    if (text.w >= 114) {
        std::snprintf(caption, sizeof caption, "%s  %u / %u", pack_title, choice_ + 1, count);
    } else {
        std::snprintf(caption, sizeof caption, "%s", pack_title);
    }
    rift::label(ui, atlas::body, caption, {text.x, y + 22, text.w, 19}, {13, state.hot ? mint : dim});
    focus(ui, state, title);
    const float w = (group - 12) / 3;
    const float line = small ? bar.y + 55 : y;
    button(ui, {right - group, line, w, 42}, "demo.pause", paused_ ? "Play" : "Pause",
           paused_ ? "Play effect" : "Pause effect");
    button(ui, {right - group + w + 6, line, w, 42}, "demo.peak", "Peak", "Freeze at peak");
    button(ui, {right - w, line, w, 42}, "demo.code", code_ ? "Scene" : "Code",
           code_ ? "Show scene" : "Show sample code", true, code_, Role::toggle);
}

namespace {
Rect sea(Rect panel) {
    if (narrow(panel.w)) {
        panel.h = 220;
    } else {
        panel.w *= .60f;
    }
    return panel;
}
Rect journey(Rect panel) {
    const bool small = narrow(panel.w);
    const float margin = small ? 16.f : 22.f;
    const float x = (small ? panel.x : sea(panel).right()) + margin;
    const float y = small ? panel.bottom() - 60 : panel.center().y + 28;
    return {x, y, panel.right() - x - margin, 44};
}
} // namespace

Rect Playground::focus_area(Rect r, uint32_t i) const {
    if (kind_ == Demo::waystone) {
        return i < 3 ? Island(sea(r)).tag(i) : journey(r);
    }
    // Reveal the actual row, including on a short landscape screen.
    if (kind_ == Demo::controls) {
        return {r.x, r.bottom() - (narrow(r.w) ? 83 : 64), r.w, 44};
    }
    const auto top = r.bottom() - strip(r.w);
    if (i == 6) {
        return {r.x, top - 49, r.w, 34};
    }
    const auto y = !narrow(r.w) ? 10 : (i <= 1 || i == 5) ? 6 : 55;
    return {r.x, top + float(y), r.w, 42};
}

float Playground::trip() const {
    if (traveling()) {
        return 1 - float(remaining_) / float(trip_ms_);
    }
    return can_return_ ? 1.f : 0.f;
}
Playground::Route Playground::route() const {
    Route state;
    if (kind_ != Demo::waystone) {
        return state;
    }
    state.selected = way_ids[destination_];
    state.traveling = traveling();
    state.enabled = (!state.traveling || paused_) && origin_ != destination_;
    std::snprintf(state.label, sizeof state.label, "%s %s",
                  paused_                   ? "Continue to"
                  : returning_              ? "Returning to"
                  : state.traveling         ? "Traveling to"
                  : origin_ == destination_ ? "Arrived at"
                                            : "Travel to",
                  stops[returning_ ? origin_ : destination_]);
    return state;
}
void Playground::halfway() {
    if (kind_ != Demo::waystone) {
        return;
    }
    // With no trip to revisit, show the tutorial route even if the reader
    // selected the stop they are standing on.
    if (!traveling() && !can_return_ && origin_ == destination_) {
        destination_ = origin_ == 2 ? 0 : 2;
    }
    // Inspect the current route, or recall the last one after arrival.
    if (!traveling() && origin_ != destination_) {
        previous_ = origin_;
        trip_ms_ = duration_;
    }
    origin_ = previous_;
    remaining_ = trip_ms_ / 2;
    can_return_ = paused_ = true;
    returning_ = false;
    std::snprintf(halfway_status_, sizeof halfway_status_, "Halfway. Trip at %u ms. Fire at %u ms.",
                  trip_ms_ / 2, timing(Spell::fire).end_ms / 2);
}
void Playground::rewind_trip(bool reduced) {
    if (!can_return_) {
        return;
    }
    paused_ = false;
    if (!returning_) {
        const auto arrival = traveling() ? destination_ : origin_;
        origin_ = previous_;
        destination_ = arrival;
        returning_ = true;
        if (!reduced && remaining_ != trip_ms_) {
            return;
        }
    }
    remaining_ = 0;
    can_return_ = returning_ = false;
}

Playground::Result Playground::run_check() const {
    // Replay the timing assertions on a fresh copy of the island above.
    // A check shouldn't interrupt a trip or change the user's selection.
    Playground run;
    run.open(Demo::waystone, false);
    run.duration_ = duration_;
    run.intent("demo.reef", false);
    run.intent("demo.travel", false);
    run.advance(wait_);
    if (!run.traveling()) {
        return Result::arrived;
    }
    run.advance(1);
    return run.traveling() ? Result::moving : Result::passed;
}

const char* Playground::check_result() const {
    switch (result_) {
    case Result::arrived:
        return "Failed at 749 ms. Harbor is already enabled.";
    case Result::moving:
        return "Failed at 400 ms. Harbor is still disabled.";
    case Result::passed:
        return "Passed. Harbor unlocks one millisecond later.";
    case Result::ready:
        return "Try a shorter trip, then run the check.";
    }
    return "";
}

void Playground::check(Ui& ui, Rect r) const {
    const bool phone = narrow(r.w);
    ui.fill(r, rgb(0x0c1726));
    ui.stroke(r, 1, border);
    const float x = r.x + 14, width = r.w - 28;
    const auto area = [&](int i) {
        if (phone) {
            return Rect{x, r.y + 44 + 48 * float(i), width, 42};
        }
        const float w = (width - 16) / 3;
        return Rect{x + float(i) * (w + 8), r.y + 44, w, 44};
    };
    label(ui, atlas::strong, "Test the travel rule", {x, r.y + 8, width, 29}, {18, paper});
    char text[64];
    std::snprintf(text, sizeof text, "duration = %u", duration_);
    button(ui, area(0), check_ids[0], text,
           duration_ == 750 ? "Duration 750 ms. Set to 400 ms" : "Duration 400 ms. Set to 750 ms");
    std::snprintf(text, sizeof text, "wait %u", wait_);
    button(ui, area(1), check_ids[1], text,
           wait_ == 749 ? "Wait 749 ms. Set to 399 ms" : "Wait 399 ms. Set to 749 ms");
    button(ui, area(2), check_ids[2], "Run check", "Run travel check", true, false, Role::button, true);
    const float y = area(2).bottom() + 22;
    const auto at = [&](uint32_t ms) { return x + width * float(ms) / 800; };
    ui.fill({x, y - 2, width, 4}, border);
    ui.fill({x, y - 2, at(duration_) - x, 4}, mint);
    const bool pass = result_ == Result::passed;
    const auto result = result_ == Result::ready ? dim : pass ? mint : rgb(0xffb487);
    const float checkpoint = at(result_ == Result::arrived ? wait_ : wait_ + 1);
    ui.fill({checkpoint - 1, y - 9, 2, 18}, gold);
    diamond(ui, {at(duration_), y}, 7, mint);
    diamond(ui, {checkpoint, y}, 4, gold);
    const auto command =
        result_ == Result::moving || pass ? "expect enabled waypoint.1" : "expect disabled waypoint.1";
    label(ui, atlas::mono, command, {x, y + 11, width, 25}, {phone ? 13.f : 15.f, gold});
    const auto h = Rect{x, y + 39, width, r.bottom() - y - 41};
    (void)paragraph(ui, atlas::body, check_result(), h, {16, result}, 21);
}

void Playground::island(Ui& ui, Rect r, float scale) const {
    const bool small = narrow(r.w);
    const float t = traveling() ? trip() : 0;
    const Island map(sea(r));
    map.paint(ui, origin_, destination_, t * t * (3 - 2 * t));
    if (traveling()) {
        const Clip clip(ui, sea(r));
        waystone::beacon(ui, map.stop(destination_), t, scale);
    }
    for (uint32_t i = 0; i < std::size(stops); ++i) {
        button(ui, map.tag(i), way_ids[i], stops[i], stops[i], !traveling(), destination_ == i,
               Role::item);
    }
    const auto travel = journey(r);
    const auto x = travel.x, w = travel.w;
    const float y = travel.y - (small ? 72 : 111);
    if (!small) {
        rift::label(ui, atlas::strong,
                    paused_       ? "HALFWAY"
                    : can_return_ ? "TRY REWIND"
                                  : "SELECT A STOP",
                    {x, y, w, 24}, {12, gold, Align::center, 1.4f});
    }
    rift::label(ui, atlas::display, "Waystone", {x, y + (small ? 3 : 24), w, 36},
                {small ? 29.f : 34.f, paper, Align::center});
    char title[64];
    if (paused_) {
        std::snprintf(title, sizeof title, "%u ms  /  Fire at %u ms", trip_ms_ / 2,
                      timing(Spell::fire).end_ms / 2);
    } else if (traveling()) {
        std::snprintf(title, sizeof title, "%u ms to go",
                      returning_ ? trip_ms_ - remaining_ : remaining_);
    } else {
        std::snprintf(title, sizeof title, "You are at %s", stops[origin_]);
    }
    rift::label(ui, atlas::body, title, {x, travel.y - (small ? 33 : 43), w, 26},
                {16, dim, Align::center});
    const auto state = route();
    button(ui, travel, "demo.travel", state.label, state.label, state.enabled, false, Role::button,
           true);
    if (traveling()) {
        ui.fill({x, travel.bottom() - 3, w * t, 3}, mint);
    }
}
void Playground::controls(Ui& ui, Rect r) const {
    const bool small = narrow(r.w);
    const float x = r.x + (small ? 12 : 140), y = r.y + (small ? 24 : 30);
    const float w = r.right() - x - 14;
    const Point p{small ? r.x + 43 : r.x + 72, small ? y + 30 : r.center().y};
    ui.image(centered(p, 108, 108), glow, rgb(age_ ? 0x6cdbff : 0x567abc, 163));
    ui.image(centered(p, small ? 52.f : 72.f, small ? 52.f : 72.f), icon(Effect::ward),
             rgb(0xffffff, uint8_t(disabled_ ? 104 : 255)));
    const float inset = small ? 70.f : 0.f;
    rift::label(ui, atlas::mono, "demo.cast", {x + inset, y, w - inset, 24}, {14, mint});
    rift::label(ui, atlas::strong, status(), {x + inset, y + 25, w - inset, 34}, {23, paper});
    const float at = r.bottom() - (small ? 83 : 64);
    button(ui, {x, at, (w - 8) / 2, 44}, "demo.cast", "Shield", "Shield", !disabled_, bool(age_),
           Role::toggle);
    button(ui, {x + (w + 8) / 2, at, (w - 8) / 2, 44}, "demo.disable", disabled_ ? "Enable" : "Disable",
           disabled_ ? "Enable Shield" : "Disable Shield");
}
} // namespace reader
