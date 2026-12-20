#include "../allocations.hpp"
#include "../pixel-fx/check.hpp"
#include <cstdio>
#include <rift/fx/library.hpp>

namespace {
namespace fx = rift::fx;
using namespace fx::library;
using fx::Mark;
constexpr Mark sentinel{1111, 1111, 1, 1, 1, false, 1};
using Storage = std::array<Mark, full_marks + 1>;
void failures() {
    Storage dst;
    dst.fill(sentinel);
    auto rejected = [&](Cue c, fx::Budget budget = {}) {
        const auto s = sample(dst, c, budget);
        CHECK(s.omitted && s.marks.empty() && !s.ground_end && !s.body_end);
        for (auto mark : dst) {
            CHECK(mark == sentinel);
        }
    };
    auto c = cast(Kind::inferno, 380);
    rejected(c, {.marks = compact_marks - 1});
    CHECK(sample(std::span(dst).first(compact_marks - 1), c).omitted);
    c.kind = static_cast<Kind>(255);
    rejected(c);
    c = cast(Kind::fireball, 200);
    c.source_x = 32767;
    rejected(c);
    c.source_y = -32768;
    rejected(c);
    c = cast(Kind::stun, 25);
    c.surface = static_cast<Surface>(255);
    rejected(c);
    for (auto k : {Kind::slash, Kind::glacier, Kind::arrow, Kind::storm, Kind::burning, Kind::revive}) {
        auto color = cast(k, 65);
        color.palette.pale = 0x10ffffff;
        rejected(color);
        CHECK(!response(color).light && !projectiles::position(color).active);
    }
    CHECK(elemental::sample(dst, cast(Kind::ward, 10)).omitted);
    for (auto mark : dst) {
        CHECK(mark == sentinel);
    }
    for (const auto& entry : catalog) {
        const auto k = entry.kind;
        auto cue = cast(k, 0);
        cue.intensity = 0;
        CHECK(!sample({}, cue).omitted && sample({}, cue).marks.empty());
        if (entry.loop) {
            continue;
        }
        for (auto late : {cast(k, entry.time.end_ms), contact(k, UINT32_MAX)}) {
            const auto s = sample({}, late);
            CHECK(!s.omitted && s.marks.empty() && phase(late) == fx::Phase::done);
        }
    }
}
} // namespace
namespace {
bool equal(const fx::Sample& a, const fx::Sample& b) {
    return a.particles == b.particles && a.dropped == b.dropped && a.omitted == b.omitted &&
           a.ground_end == b.ground_end && a.body_end == b.body_end &&
           std::ranges::equal(a.marks, b.marks);
}
void consistency() {
    Storage one, two;
    for (const auto& e : catalog) {
        CHECK(lookup(e.kind) == &e);
        const auto t = e.time;
        if (!e.loop) {
            CHECK(phase(cast(e.kind, 0)) == fx::Phase::gather);
            CHECK(phase(contact(e.kind, 0)) == fx::Phase::impact);
            CHECK(phase(cast(e.kind, t.decay_ms)) == fx::Phase::decay);
        } else {
            CHECK(phase(cast(e.kind, UINT32_MAX)) == fx::Phase::sustain);
        }
        for (auto size : {compact_marks, full_marks}) {
            for (uint32_t age = 0; age < t.end_ms; age += 23) {
                auto c = cast(e.kind, age, 7221);
                const auto a = sample(one, c, {.marks = uint32_t(size)});
                CHECK(!a.omitted);
                CHECK(equal(a, sample(std::span(two).first(size), c)));
                if (e.loop) {
                    c.age_ms += t.end_ms;
                    CHECK(equal(a, sample(std::span(two).first(size), c)));
                    c.age_ms = age;
                }
                if (e.pack == Pack::combat) {
                    const auto cc =
                        fx::combat::cast(static_cast<fx::combat::Kind>(e.kind), age, c.seed);
                    CHECK(equal(a, fx::combat::sample(std::span(two).first(size), cc)));
                    CHECK(equal(a, combat::sample(std::span(two).first(size), c)));
                }
                const auto none = sample(two, c, {0, uint32_t(size)});
                CHECK(!none.omitted && !none.particles && none.dropped == a.dropped + a.particles);
                c.mirror = true;
                const auto b = sample(two, c, {.marks = uint32_t(size)});
                CHECK(a.marks.size() == b.marks.size() && !b.omitted);
                for (size_t i = 0; i < a.marks.size(); ++i) {
                    auto p = a.marks[i];
                    p.x = int16_t(1 - p.x - p.w);
                    CHECK(p == b.marks[i]);
                }
            }
        }
        if (e.pack == Pack::projectiles) {
            auto c = cast(e.kind, 0);
            c.source_x = 143;
            c.source_y = -99;
            auto tip = projectiles::position(c);
            CHECK(tip.active && tip.x == 143 && tip.y == -99);
            c.mirror = true;
            CHECK(projectiles::position(c).x == -143);
            c.age_ms = t.impact_ms;
            tip = projectiles::position(c);
            CHECK(tip.active && tip.x == 0 && tip.y == -22);
            c.age_ms = t.end_ms;
            CHECK(!projectiles::position(c).active);
        }
    }
    for (uint32_t strike : {1030u, 1510u}) {
        const auto storm = cast(Kind::storm, strike);
        CHECK(response(storm).light == 255);
        CHECK(response(cast(Kind::storm, strike + 4800)).light == 255);
        CHECK(response(cast(Kind::storm, strike + 300)).light < 90);
    }
    auto hit = contact(Kind::inferno, 73);
    hit.surface = Surface::snow;
    const auto snow = sample(one, hit);
    hit.surface = Surface::water;
    const auto water = sample(two, hit);
    CHECK(!snow.ground().empty() && !water.ground().empty() && !equal(snow, water));
    CHECK(std::ranges::equal(snow.body(), water.body()));
    const auto flash = response(hit);
    hit.mirror = true;
    CHECK(response(hit).gust == -flash.gust && flash.light > 0);
    hit.age_ms = UINT32_MAX;
    CHECK(!response(hit).light);
}
} // namespace

int main() {
    auto before = allocations;
    failures();
    consistency();
    CHECK(before == allocations);
    std::puts("Invalid and expired cues withheld. No heap allocations.");
}
