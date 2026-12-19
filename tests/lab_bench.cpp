// Headless builds require only the core. A second target runs the same poses
// through SDL and forces completion with a one-pixel readback.
#include "project.hpp"
#ifdef RIFT_LAB_RENDERER
#include "../tools/lab/offscreen.hpp"
#else
#include "allocations.hpp"
#endif
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
using namespace project;
using namespace rift;
using Clock = std::chrono::steady_clock;
constexpr uint32_t limit = 100000, warmup = 120;
constexpr int width = 1280, height = 720;
struct Profile {
    std::array<uint64_t, limit> values{};
    void store(uint32_t i, Clock::duration d) {
        if (i >= warmup) {
            values[i - warmup] =
                uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
        }
    }
    uint64_t report(const char* name, uint32_t count) {
        std::sort(values.begin(), values.begin() + count);
        const auto rank = [&](uint32_t p) { return values[(count * p - 1) / 100]; };
        std::printf("\"%s\":{\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f}", name,
                    double(rank(50)) / 1000, double(rank(95)) / 1000, double(rank(99)) / 1000,
                    double(rank(100)) / 1000);
        return rank(99);
    }
};

struct Bench {
    App app;
    Profile cpu;
#ifdef RIFT_LAB_RENDERER
    Profile submit, complete;
    lab::Offscreen output;
    bool draw(Viewport port, uint32_t i, Clock::time_point start, Clock::time_point built) {
        if (!output.submit(app.ui.view(), port.scale)) {
            return false;
        }
        const auto sent = Clock::now();
        constexpr SDL_Rect point{805, 356, 1, 1};
        SDL_Surface* pixel = output.read(&point);
        if (!pixel) {
            return false;
        }
        SDL_DestroySurface(pixel);
        const auto done = Clock::now();
        submit.store(i, sent - built);
        complete.store(i, done - start);
        return true;
    }
#endif

    bool run(uint32_t count, uint32_t budget) {
        const auto port = viewport(width, height);
        bool ok = true;
        std::printf("{\"schema\":1,\"host\":\"%s\",\"compiler\":\"%s\",\"configuration\":\"%s\","
                    "\"width\":%d,\"height\":%d,\"warmup\":%u,\"samples\":%u,"
                    "\"app_bytes\":%zu,\"ui_bytes\":%zu,\"scene_bytes\":%zu,",
                    RIFT_LAB_HOST, RIFT_LAB_COMPILER, RIFT_LAB_CONFIG, width, height, warmup, count,
                    sizeof(App), sizeof(Ui), sizeof(Scene));
#ifdef RIFT_LAB_RENDERER
        std::printf("\"stage\":\"offscreen_readback\",\"renderer\":\"%s\",", output.name());
#else
        std::printf("\"stage\":\"cpu_build_only\",");
#endif
        std::printf("\"frames\":[");
        for (uint32_t scene = 0; scene < std::size(experiments); ++scene) {
            for (uint32_t load = 0; load < 3; ++load) {
                app.model = {};
                app.model.mode = Mode(scene);
                app.model.loads[scene] = load;
                if (app.model.mode == Mode::vault) {
                    app.model.anchor = scroll_units / 2;
                }
                if (app.render(port) != Error::ok) {
                    return false;
                }
                uint32_t min_quads = uint32_t(quad_limit), max_quads = 0;
                uint32_t min_controls = uint32_t(control_limit), max_controls = 0;
#ifndef RIFT_LAB_RENDERER
                const auto before = allocations;
#endif
                for (uint32_t i = 0; i < count + warmup; ++i) {
                    const auto t0 = Clock::now();
                    app.advance(16);
                    const auto error = app.render(port);
                    const auto t1 = Clock::now();
                    if (error != Error::ok) {
                        std::fprintf(stderr, "%s sample %u: %s\n", experiments[scene].name, i,
                                     describe(error));
                        return false;
                    }
#ifdef RIFT_LAB_RENDERER
                    if (!draw(port, i, t0, t1)) {
                        return false;
                    }
#endif
                    cpu.store(i, t1 - t0);
                    if (i >= warmup) {
                        const auto view = app.ui.view();
                        const auto quads = uint32_t(view.quads.size()),
                                   controls = uint32_t(view.controls.size());
                        min_quads = std::min(min_quads, quads);
                        max_quads = std::max(max_quads, quads);
                        min_controls = std::min(min_controls, controls);
                        max_controls = std::max(max_controls, controls);
                    }
                }
#ifndef RIFT_LAB_RENDERER
                const auto calls = allocations - before;
#endif
                const auto view = app.ui.view();
                if (!min_quads || !min_controls || view.batches.empty()) {
                    return false;
                }
                if (scene || load) {
                    std::putchar(',');
                }
                std::printf("{\"scene\":\"%s\",\"%s\":%u,\"quads\":[%u,%u],\"controls\":[%u,%u],"
                            "\"batches\":%zu,",
                            experiments[scene].name, experiments[scene].unit, app.model.workload(),
                            min_quads, max_quads, min_controls, max_controls, view.batches.size());
                const auto p99 = cpu.report("build", count);
                ok &= !budget || p99 <= uint64_t(budget) * 1000;
#ifdef RIFT_LAB_RENDERER
                std::printf(",\"draws\":%u,", output.draws());
                submit.report("submit", count);
                std::putchar(',');
                complete.report("total_including_readback", count);
#else
                std::printf(",\"new_calls\":%zu", calls);
                ok &= calls == 0;
#endif
                std::putchar('}');
            }
        }
        std::printf("],\"p99_budget_us\":%u,\"pass\":%s}\n", budget, ok ? "true" : "false");
        return ok;
    }
};
bool parse(std::string_view s, uint32_t& n) {
    const auto end = s.data() + s.size();
    const auto result = std::from_chars(s.data(), end, n);
    return result.ec == std::errc{} && result.ptr == end;
}
} // namespace

int main(int argc, char** argv) {
    uint32_t count = 0, budget = 0;
    if (argc != 3 || !parse(argv[1], count) || count < 100 || count > limit ||
        !parse(argv[2], budget)) {
        std::fprintf(stderr, "lab benchmark: provide sample count [100..100000] and CPU p99 budget in "
                             "us [0 disables]\n");
        return 2;
    }
    auto bench = std::make_unique<Bench>();
#ifdef RIFT_LAB_RENDERER
    if (!bench->output.open(width, height) || !bench->run(count, budget)) {
        if (*SDL_GetError()) {
            std::fprintf(stderr, "renderer: %s\n", SDL_GetError());
        }
        return 1;
    }
    return 0;
#else
    return bench->run(count, budget) ? 0 : 1;
#endif
}
