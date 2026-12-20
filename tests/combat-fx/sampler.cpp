// This test must build with an ordinary C++20 compiler, without linking Rift or SDL.
#include "../allocations.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <rift/fx/combat.hpp>

namespace fx = rift::fx;
namespace c = fx::combat;
namespace {
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__);                     \
            std::abort();                                                                              \
        }                                                                                              \
    } while (false)
constexpr auto max_age = std::numeric_limits<uint32_t>::max();
constexpr fx::Mark guard{111, 222, 11, 22, 33, true, 0x102030};
using Storage = std::array<fx::Mark, c::full_marks + 2>;
constexpr c::Kind kinds[]{c::Kind::slash, c::Kind::impact, c::Kind::critical, c::Kind::block,
                          c::Kind::dodge, c::Kind::heal,   c::Kind::miss};
void boundaries() {
    Storage storage;
    storage.fill(guard);
    for (auto kind : kinds) {
        const auto t = c::timing(kind);
        CHECK(0 < t.impact_ms && t.impact_ms < t.decay_ms && t.decay_ms < t.end_ms);
        CHECK(c::phase(kind, t.impact_ms - 1) == fx::Phase::gather);
        CHECK(c::phase(kind, t.impact_ms) == fx::Phase::impact);
        CHECK(c::phase(kind, t.decay_ms) == fx::Phase::decay);
        CHECK(c::phase(kind, t.end_ms) == fx::Phase::done);
        const auto hit = c::contact(kind, 0, 17);
        CHECK(hit.age_ms == t.impact_ms);
        for (auto age : {t.end_ms, max_age}) {
            const auto s = c::sample(storage, c::cast(kind, age, 17));
            CHECK(s.marks.empty() && !s.omitted && !s.dropped);
        }
        CHECK(c::sample(storage, c::contact(kind, max_age, 17)).marks.empty());
        for (size_t n = 0; n < c::compact_marks; ++n) {
            const auto tiny = c::sample(std::span(storage).first(n), hit);
            CHECK(tiny.marks.empty() && tiny.omitted);
            const auto capped = c::sample(storage, hit, {.marks = uint32_t(n)});
            CHECK(capped.marks.empty() && capped.omitted);
        }
    }
    CHECK(c::sample(storage, c::cast(static_cast<c::Kind>(255), 0)).omitted);
    CHECK(std::ranges::all_of(storage, [](auto p) { return p == guard; }));
}
void compare(c::Kind kind, uint32_t ms, uint32_t seed, size_t cap) {
    Storage a, b;
    a.fill(guard);
    b.fill(guard);
    auto cue = c::cast(kind, ms, seed);
    const auto l = c::sample(std::span(a).subspan(1, cap), cue);
    CHECK(!l.omitted && l.marks.size() <= cap);
    if (cap == c::full_marks) {
        CHECK(l.dropped == 0);
    }
    CHECK(l.front().empty() == (l.particles == 0));
    if (ms >= c::timing(kind).impact_ms && !l.marks.empty() && cap == c::compact_marks) {
        CHECK(l.particles == 8);
        CHECK(l.dropped == (kind == c::Kind::critical ? 20 : kind == c::Kind::miss ? 2 : 14));
    }
    CHECK(a.front() == guard && a[cap + 1] == guard);
    CHECK(l.ground_end <= l.body_end && l.body_end <= l.marks.size());
    CHECK(l.ground().size() + l.body().size() + l.front().size() == l.marks.size());
    if (ms == c::timing(kind).impact_ms) {
        CHECK(!l.body().empty());
    }
    (void)c::sample(b, c::cast(c::Kind::slash, 124, seed + 8));
    const auto r = c::sample(b, cue, {.marks = uint32_t(cap)});
    CHECK(std::ranges::equal(l.marks, r.marks));
    cue.mirror = true;
    const auto mirror = c::sample(b, cue, {.marks = uint32_t(cap)});
    CHECK(mirror.marks.size() == l.marks.size());
    for (size_t i = 0; i < l.marks.size(); ++i) {
        auto p = l.marks[i];
        CHECK(p.w && p.h && p.alpha && p.x >= -128 && p.y >= -128 && p.x + p.w <= 129 &&
              p.y + p.h <= 129);
        p.x = int16_t(1 - p.x - p.w);
        CHECK(mirror.marks[i] == p);
    }
    cue.mirror = false;
    const auto bare = c::sample(b, cue, {.particles = 0, .marks = uint32_t(cap)});
    CHECK(!bare.omitted && bare.particles == 0 && bare.dropped == l.dropped + l.particles);
    CHECK(bare.body_end == l.body_end &&
          std::ranges::equal(bare.marks, l.marks.first(bare.marks.size())));
}
// Multiple targets hit on one tick share the exact same ribbon geometry.
// Only their decoration varies. Reordering targets must not change the result.
void groups(c::Kind kind, size_t cap) {
    Storage a, b;
    const auto t = c::timing(kind);
    for (uint32_t age :
         {0u, t.impact_ms - 1, t.impact_ms, t.decay_ms, t.end_ms - 1, t.end_ms, max_age}) {
        auto cue = c::cast(kind, age, 91);
        cue.mirror = true;
        cue.palette = fx::jade;
        for (auto limit : {0u, 3u, UINT32_MAX}) {
            const fx::Budget budget{limit, uint32_t(cap)};
            c::Group targets{a, cue, budget};
            for (uint32_t seed : {91u, 0u, 7u, UINT32_MAX, 91u}) {
                cue.seed = seed;
                const auto one = c::sample(b, cue, budget);
                const auto many = targets.sample(seed);
                CHECK(many.particles == one.particles && many.dropped == one.dropped);
                CHECK(many.ground_end == one.ground_end && many.body_end == one.body_end);
                CHECK(many.omitted == one.omitted && std::ranges::equal(many.marks, one.marks));
            }
        }
    }
}

} // namespace
int main() {
    const auto before = allocations;
    boundaries();
    for (const auto kind : kinds) {
        const auto t = c::timing(kind);
        for (auto n :
             {size_t(0), c::compact_marks - 1, c::compact_marks, c::full_marks - 1, c::full_marks}) {
            groups(kind, n);
        }
        for (auto cap : {c::compact_marks, c::full_marks}) {
            for (uint32_t ms = 0; ms < t.end_ms; ++ms) {
                compare(kind, ms, ms * 3197, cap);
            }
            for (auto ms : {0u, t.impact_ms, t.decay_ms, t.end_ms - 1}) {
                for (auto seed : {0u, 7u, max_age}) {
                    compare(kind, ms, seed, cap);
                }
            }
        }
    }
    CHECK(allocations == before);
    std::puts("Every millisecond, both budgets, mirrors, clipping, replay and zero allocation checks "
              "passed.");
}
