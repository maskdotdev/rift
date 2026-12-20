// Exercise shared-target sampling at every age. The seed affects trajectory
// and appearance only. Dropping decoration must preserve a whole prefix.
#include "../allocations.hpp"
#include "../pixel-fx/check.hpp"
#include <algorithm>
#include <charconv>
#include <rift/fx/combat.hpp>
#include <string_view>
namespace fx = rift::fx;
namespace c = fx::combat;

int main(int argc, char** argv) {
    uint32_t seeds = 128;
    if (argc == 2) {
        const auto arg = std::string_view(argv[1]);
        const auto end = arg.data() + arg.size();
        const auto result = std::from_chars(arg.data(), end, seeds);
        if (result.ec != std::errc{} || result.ptr != end || !seeds || seeds > 4096) {
            return 2;
        }
    } else if (argc > 2) {
        return 2;
    }
    const auto start = allocations;
    constexpr c::Kind kinds[]{c::Kind::slash, c::Kind::impact, c::Kind::critical, c::Kind::block,
                              c::Kind::dodge, c::Kind::heal,   c::Kind::miss};
    std::array<fx::Mark, c::full_marks> a, b;
    uint32_t frames = 0;
    std::printf("{\"seeds\":%u,\"moves\":[", seeds);
    for (auto k : kinds) {
        if (frames) {
            std::putchar(',');
        }
        std::printf("{\"index\":%u", unsigned(k));
        const auto timing = c::timing(k);
        for (auto cap : {c::compact_marks, c::full_marks}) {
            size_t peak = 0;
            uint32_t particles = 0;
            for (uint32_t age = 0; age < timing.end_ms; ++age) {
                auto cue = c::cast(k, age);
                cue.mirror = bool(age & 1);
                const auto limit = age % 29;
                c::Group normal{a, cue, {.marks = uint32_t(cap)}};
                c::Group limited{b, cue, {.particles = limit, .marks = uint32_t(cap)}};
                for (uint32_t i = 0; i < seeds; ++i) {
                    const auto seed = fx::noise(123, i);
                    const auto all = normal.sample(seed);
                    const auto less = limited.sample(seed);
                    CHECK(!all.omitted && !less.omitted && all.marks.size() <= cap);
                    CHECK(all.dropped == 0 || cap == c::compact_marks);
                    CHECK(all.particles + all.dropped == less.particles + less.dropped);
                    CHECK(less.particles == std::min(limit, all.particles));
                    CHECK(all.body_end == less.body_end && all.ground_end == less.ground_end);
                    CHECK(less.marks.size() <= all.marks.size());
                    CHECK(std::ranges::equal(less.marks, all.marks.first(less.marks.size())));
                    for (auto p : all.front()) {
                        CHECK(p.w && p.h && p.alpha && !p.light);
                    }
                    CHECK(all.front().empty() == (all.particles == 0));
                    peak = std::max(peak, all.marks.size());
                    particles = std::max(particles, all.particles);
                    ++frames;
                }
            }
            std::printf(",\"%s\":{\"peak_marks\":%zu,\"peak_particles\":%u}",
                        cap == c::compact_marks ? "compact" : "full", peak, particles);
        }
        std::putchar('}');
    }
    const auto calls = allocations - start;
    CHECK(calls == 0);
    std::printf("],\"pairs\":%u,\"new_calls\":%zu}\n", frames, calls);
}
