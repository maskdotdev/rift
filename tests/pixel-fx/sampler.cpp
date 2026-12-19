// A downstream game can sample the library with no UI, SDL, project or atlas.
#include "../allocations.hpp"
#include "check.hpp"
#include <algorithm>
#include <rift/fx.hpp>

namespace {
using namespace rift::fx;
Buffer<6144> a, b;
Buffer<1> tiny;
Buffer<0> empty;
Buffer<10000> large;
static_assert(wave(0) == 0 && wave(256) == 1 && wave(768) == -1);
static_assert(cosine(-1024) == 1 && wave(1007) == wave(-17));

// Confirm that row compaction reproduces the original indexed tile without
// overlaps. Translucent pixels would be darker if painted twice.
void merged_runs() {
    using namespace rift::fx::detail;
    Tile tile;
    tile.span(-140, 132, Tile::top, bright);
    tile.span(-140, 132, Tile::top + 1, bright);
    tile.span(-140, 132, Tile::top + 3, bright);
    tile.disc(-4, -45, 42, 42, smoke);
    tile.disc(12, -50, 27, 17, ash);
    tile.line({-88, -109}, {99, 29}, shade, 3);
    tile.star(0, -41, 35, 60, pale, core);
    std::array<Mark, 1536> marks;
    Writer writer{marks, 0};
    writer.flush(tile, solar);
    CHECK(!writer.stats.omitted && marks[0].h == 2 && marks[0].w == Tile::width);
    const auto colors = inks(solar);
    for (const auto& mark : writer.out.first(writer.size)) {
        CHECK(!mark.light && mark.w && mark.h);
        for (int y = mark.y; y < mark.y + mark.h; ++y) {
            for (int x = mark.x; x < mark.x + mark.w; ++x) {
                CHECK(y >= Tile::top && y < Tile::bottom && x >= Tile::left && x < Tile::right);
                auto& ink = tile.rows[size_t(y - Tile::top)].pixels[size_t(x - Tile::left)];
                CHECK(ink != clear && mark.rgb == colors[ink]);
                CHECK(mark.alpha == (ink == smoke ? 166 : ink == ash ? 132 : 255));
                ink = clear;
            }
        }
    }
    for (const auto& row : tile.rows) {
        for (const auto pixel : row.pixels) {
            CHECK(pixel == clear);
        }
    }
}

void check_cue(Kind kind) {
    const auto hit = timing(kind).impact_ms;
    CHECK(phase(kind, hit - 1) == Phase::gather);
    CHECK(phase(kind, hit) == Phase::impact);
    CHECK(phase(kind, timing(kind).end_ms) == Phase::done);
    CHECK(a.sample(cast(kind, UINT32_MAX)).marks.empty());
    const auto cue = cast(kind, hit + 84, 123);
    const auto ref = a.sample(cue);
    CHECK(!ref.omitted && ref.marks.size() > 100 && ref.dropped == 0);
    for (uint32_t ms = 0; ms < timing(kind).end_ms; ms += 17) {
        const auto s = b.sample(cast(kind, ms, 123));
        CHECK(!s.omitted && s.dropped == 0);
        for (const auto& p : s.marks) {
            CHECK(p.w && p.h && p.alpha);
        }
    }
    const auto equal = [&](const Sample& s) { return std::ranges::equal(ref.marks, s.marks); };
    CHECK(!equal(b.sample(cast(kind, hit + 84, 124))));
    CHECK(equal(b.sample(cue)));
    auto recolored = cue;
    recolored.palette = jade;
    CHECK(!equal(b.sample(recolored)));
    CHECK(equal(b.sample(cue)));
    CHECK(ref.ground_end <= ref.body_end && ref.body_end < ref.marks.size());
    CHECK(!ref.ground().empty() && !ref.body().empty() && !ref.front().empty());
    const auto exact = b.sample(cue, {.marks = uint32_t(ref.body_end)});
    CHECK(!exact.omitted && exact.front().empty() && exact.dropped == ref.particles);
    CHECK(std::ranges::equal(exact.marks, ref.marks.first(ref.body_end)));
    const auto short_body = b.sample(cue, {.marks = uint32_t(ref.body_end - 1)});
    CHECK(short_body.omitted && short_body.marks.empty() && short_body.ground().empty());
    const auto cheap = b.sample(cue, {.particles = 1});
    CHECK(cheap.particles == 1 && cheap.dropped + 1 == ref.particles);
    CHECK(std::ranges::equal(cheap.marks, ref.marks.first(cheap.marks.size())));
    CHECK(empty.sample(cue).omitted);
    const auto skipped = tiny.sample(cue);
    CHECK(skipped.omitted && skipped.marks.empty());
    CHECK(equal(b.sample(cue)));
}
} // namespace

int main() {
    const auto before = allocations;
    merged_runs();
    auto storm = cast(Kind::storm, 493, UINT32_MAX);
    for (int x : {INT16_MIN, INT16_MAX}) {
        for (int y : {INT16_MIN, INT16_MAX}) {
            storm.source_x = int16_t(x);
            storm.source_y = int16_t(y);
            const auto s = a.sample(storm);
            CHECK(!s.omitted && s.marks.size() > 100);
        }
    }
    for (const auto kind : {Kind::fire, Kind::storm, Kind::gate}) {
        check_cue(kind);
    }
    auto cloud = cast(Kind::embers, UINT32_MAX, 7);
    cloud.count = UINT32_MAX;
    const auto capped = large.sample(cloud);
    CHECK(capped.particles == particle_limit && capped.dropped == UINT32_MAX - particle_limit);
    CHECK(empty.sample(cloud).dropped == UINT32_MAX);
    const auto limited = a.sample(cloud, {.particles = 31});
    CHECK(limited.particles == 31 && limited.dropped == UINT32_MAX - 31);
    cloud.count = 31;
    CHECK(std::ranges::equal(limited.marks, b.sample(cloud).marks));
    cloud.age_ms %= 2400;
    CHECK(std::ranges::equal(limited.marks, b.sample(cloud).marks));
    CHECK(a.sample(cloud, {.particles = 0}).marks.empty());
    CHECK(a.sample(cloud, {.marks = 0}).marks.empty());
    cloud.count = 100;
    const auto full = a.sample(cloud);
    for (uint32_t budget = 0; budget <= full.marks.size(); ++budget) {
        const auto prefix = b.sample(cloud, {.marks = budget});
        CHECK(prefix.particles + prefix.dropped == cloud.count);
        CHECK(std::ranges::equal(prefix.marks, full.marks.first(prefix.marks.size())));
    }
    std::array<Mark, 32> small;
    for (uint32_t time = 0; time < pulse_ms; ++time) {
        const auto s = pulse(small, {.age_ms = time, .seed = time});
        CHECK(s.particles == 16 && !s.dropped && !s.omitted && !s.front().empty());
    }
    CHECK(pulse(small, {.age_ms = pulse_ms}).marks.empty());
    CHECK(pulse(small, {.age_ms = UINT32_MAX}).marks.empty());
    CHECK(pulse(small, {.age_ms = 1, .radius = UINT32_MAX}, {.particles = 2}).dropped == 14);
    CHECK(pulse({}, {}).dropped == 16);
    CHECK(allocations == before);
    std::puts("sampling, bounds, determinism, degradation and allocation checks passed");
}
