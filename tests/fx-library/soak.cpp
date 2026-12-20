#include "../allocations.hpp"
#include "../pixel-fx/check.hpp"
#include <charconv>
#include <cstdio>
#include <rift/fx/library.hpp>

namespace {
namespace fx = rift::fx;
using namespace fx::library;
constexpr fx::Mark guard{790, 870, 4, 4, 4, true, 187};
struct Statistics {
    size_t peak[2]{};
    uint32_t failed = 0;
    uint64_t marks = 0, frames = 0;
    void visit(Cue c, int mode, uint32_t particles) {
        std::array<fx::Mark, full_marks + 1> scratch;
        const auto capacity = mode ? compact_marks : full_marks;
        scratch[capacity] = guard;
        const auto s = sample(scratch, c, {particles, uint32_t(capacity)});
        if (s.omitted) {
            if (failed++ < 2) {
                std::fprintf(stderr, "overflow %s %s t=%u seed=%u from=%d,%d ground=%d\n",
                             lookup(c.kind)->name.data(), mode ? "compact" : "full", c.age_ms, c.seed,
                             c.source_x, c.source_y, int(c.surface));
            }
        }
        CHECK(scratch[capacity] == guard);
        CHECK(s.particles <= particles && s.ground_end <= s.body_end && s.body_end <= s.marks.size());
        CHECK(s.marks.size() <= capacity);
        if (s.marks.size() > peak[mode]) {
            peak[mode] = s.marks.size();
        }
        for (const auto& m : s.marks) {
            CHECK(m.w && m.h && m.alpha && m.rgb <= 0xffffff);
            CHECK(m.x >= -512 && m.y >= -512 && m.x + m.w <= 512 && m.y + m.h <= 512);
        }
        ++frames;
        marks += s.marks.size();
    }
};
} // namespace
int main(int argc, char** argv) {
    unsigned runs = 1;
    if (argc == 2) {
        const std::string_view arg = argv[1];
        const auto end = arg.data() + arg.size();
        const auto r = std::from_chars(arg.data(), end, runs);
        if (r.ec != std::errc{} || r.ptr != end || runs < 1 || runs > 500) {
            return 2;
        }
    } else if (argc != 1) {
        return 2;
    }
    const auto start = allocations;
    uint64_t total = 0, marks = 0;
    unsigned failures = 0;
    std::puts("{\"effects\":[");
    for (const auto& e : catalog) {
        Statistics stats{};
        for (uint32_t run = 0; run < runs; ++run) {
            for (uint32_t t = 0; t < e.time.end_ms; ++t) {
                const auto n = fx::noise(15166 + run * 13, t);
                auto c = cast(e.kind, t, n);
                c.surface = Surface(run % 3 == 0 ? 2 : 1 + (n >> 7) % 4);
                c.mirror = bool(n & 1);
                c.source_x =
                    int16_t((run % 3 == 0 ? source_limit : int((n >> 9) % 193)) * (n & 8 ? 1 : -1));
                c.source_y =
                    int16_t((run % 3 == 0 ? source_limit : int((n >> 16) % 193)) * (n & 16 ? 1 : -1));
                c.intensity = run % 5 == 4 ? uint8_t(n) : 255;
                const auto limit = run % 5 == 3 ? n % 43u : fx::particle_limit;
                for (int mode : {0, 1}) {
                    stats.visit(c, mode, limit);
                }
            }
        }
        std::printf("%s{\"name\":\"%s\",\"peak\":%zu,\"compact\":%zu,\"omitted\":%u}",
                    e.kind == Kind::slash ? "" : ",\n", e.name.data(), stats.peak[0], stats.peak[1],
                    stats.failed);
        total += stats.frames;
        marks += stats.marks;
        failures += stats.failed;
    }
    const auto heap = allocations - start;
    std::printf("],\n\"runs\":%u,\"frames\":%llu,\"marks\":%llu,\"omitted\":%u,\"new\":%zu}\n", runs,
                (unsigned long long)total, (unsigned long long)marks, failures, heap);
    return failures || heap ? 1 : 0;
}
