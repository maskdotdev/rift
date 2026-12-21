// Release CPU benchmark. No renderer, sleep, asset I/O or platform calls in
// the interval. A complete crossing and return exercise both kinds of ground.
#include "../../examples/shore/project.hpp"
#include "../allocations.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
using namespace rift;
using Clock = std::chrono::steady_clock;
struct Mode {
    const char* name;
    bool lit, water, night, reduced;
};
constexpr Mode modes[]{{"off", false, false, false, false},  {"light", true, false, false, false},
                       {"water", false, true, false, false}, {"day", true, true, false, false},
                       {"night", true, true, true, false},   {"economy", true, true, false, true}};
struct Size {
    int w, h;
};
constexpr Size sizes[]{{390, 844}, {1280, 720}, {1170, 2532}};
bool measure(Size size, Mode mode, int run) {
    auto game = std::make_unique<project::App>();
    auto& scene = game->scene;
    scene.night = mode.night;
    scene.day_shade = scene.night_shade = mode.lit;
    scene.water = mode.water;
    scene.reduced = mode.reduced;
    const auto port = project::viewport(size.w, size.h);
    constexpr size_t count = 8192, warm = 256;
    std::array<uint64_t, count> elapsed{};
    size_t quads = 0, batches = 0, wet = 0;
    uint32_t probes = 0, waves = 0;
    const auto startNew = allocations;
    for (size_t i = 0; i < count + warm; ++i) {
        if (!scene.walk.moving) {
            game->intent(Name{"walk.cross"});
        }
        const auto start = Clock::now();
        game->advance(i % 3 ? 17u : 16u);
        const auto error = game->render(port);
        const auto end = Clock::now();
        if (error != Error::ok) {
            std::fprintf(stderr, "frame rejected: %s\n", describe(error));
            return false;
        }
        if (i < warm) {
            continue;
        }
        elapsed[i - warm] =
            uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
        const auto v = game->ui.view();
        quads = std::max(quads, v.quads.size());
        batches = std::max(batches, v.batches.size());
        probes = std::max(probes, game->stats.probes);
        waves = std::max(waves, game->stats.quads);
        wet += scene.wet() ? 1u : 0u;
    }
    const auto calls = allocations - startNew;
    std::sort(elapsed.begin(), elapsed.end());
    const auto p = [&](size_t pct) { return double(elapsed[(pct * count + 99) / 100 - 1]) / 1000.; };
    std::printf("%d,%d,%d,%s,%zu,%.3f,%.3f,%.3f,%.3f,%zu,%zu,%zu,%u,%u,%zu\n", run, size.w, size.h,
                mode.name, count, p(50), p(95), p(99), p(100), calls, quads, batches, probes, waves,
                wet);
    return !calls && wet > 0 && wet < count && waves <= water::surface_limit &&
           probes <= water::surface_limit && bool(waves) == mode.water && quads && batches <= 3;
}
} // namespace
int main() {
    std::fprintf(stderr, "sizeof(App)=%zu including Ui=%zu and depth=%zu, wake=%zu\n",
                 sizeof(project::App), sizeof(rift::Ui), sizeof(ford::Map), sizeof(rift::water::Wake));
    std::puts("run,width,height,mode,n,p50_us,p95_us,p99_us,worst_us,new,quads,batches,probes,surface_"
              "quads,wet_frames");
    for (int run = 0; run < 3; ++run) {
        for (auto size : sizes) {
            for (size_t i = 0; i < std::size(modes); ++i) {
                if (!measure(size, modes[(i + 2 * size_t(run)) % std::size(modes)], run + 1)) {
                    return 1;
                }
            }
        }
    }
}
