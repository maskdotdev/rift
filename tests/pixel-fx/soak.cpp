// Sweep all selectable Spellwell seeds at game cadence. This check samples
// effects, including the HUD pulse. The app and pixel suites cover the adapter.
#include "../allocations.hpp"
#include "check.hpp"
#include "project.hpp"
#include <algorithm>
#include <charconv>

namespace {
using namespace project;
fx::Buffer<spell_marks> storage;

struct Peak {
    uint32_t marks = 0, particles = 0, seed = 0, time = 0;
    void add(const fx::Sample& s, const Model& model) {
        CHECK(!s.omitted && s.ground_end <= s.body_end && s.body_end <= s.marks.size());
        particles = std::max(s.particles, particles);
        if (s.marks.size() > marks) {
            marks = uint32_t(s.marks.size());
            seed = model.seed;
            time = model.time_ms;
        }
    }
    void report(const char* id) const {
        std::printf("{\"cue\":\"%s\",\"max_marks\":%u,\"at_seed\":%u,\"at_ms\":%u,"
                    "\"max_particles\":%u}",
                    id, marks, seed, time, particles);
    }
};
} // namespace

int main(int argc, char** argv) {
    uint32_t seeds = 1000;
    if (argc == 2) {
        const auto arg = std::string_view(argv[1]);
        const auto end = arg.data() + arg.size();
        const auto r = std::from_chars(arg.data(), end, seeds);
        if (r.ec != std::errc{} || r.ptr != end || !seeds || seeds > 1000) {
            return 2;
        }
    } else if (argc != 1) {
        return 2;
    }
    constexpr uint32_t step = 16;
    static_assert(cycle_ms % step == 0);
    Peak spell[std::size(spells)], cloud, accent;
    uint32_t max_combined = 0;
    const auto before = allocations;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        for (uint32_t t = 0; t < cycle_ms; t += step) {
            Model model{0, t, seed, 0, 2};
            const auto motes =
                storage.sample(model.cloud(), {.particles = cloud_limit, .marks = cloud_marks});
            CHECK(motes.particles == cloud_limit && motes.dropped == loads[2] - cloud_limit);
            cloud.add(motes, model);
            const auto ambient_marks = uint32_t(motes.marks.size());
            for (uint32_t i = 0; i < std::size(spells); ++i) {
                model.spell = i;
                const auto effect = storage.sample(model.cue());
                CHECK(effect.dropped == 0);
                spell[i].add(effect, model);
                std::array<fx::Mark, 32> small;
                const auto icon = fx::pulse(small, model.flash());
                CHECK(!icon.dropped);
                accent.add(icon, model);
                const auto combined = ambient_marks + uint32_t(effect.marks.size() + icon.marks.size());
                CHECK(combined + 2000 <= rift::quad_limit);
                max_combined = std::max(max_combined, combined);
            }
        }
    }
    const auto calls = allocations - before;
    CHECK(!calls);
    std::printf("{\"schema\":1,\"seeds\":%u,\"step_ms\":%u,\"spell_frames\":%u,"
                "\"ember_request\":%u,\"ember_limit\":%u,\"dropped_per_frame\":%u,"
                "\"max_combined_marks\":%u,\"omissions\":0,\"new_calls\":%zu,\"peaks\":[",
                seeds, step, (cycle_ms / step) * seeds * unsigned(std::size(spells)), loads[2],
                cloud_limit, loads[2] - cloud_limit, max_combined, calls);
    for (size_t i = 0; i < std::size(spells); ++i) {
        spell[i].report(spells[i].id);
        std::putchar(',');
    }
    accent.report("pulse");
    std::putchar(',');
    cloud.report("embers");
    std::puts("]}");
}
