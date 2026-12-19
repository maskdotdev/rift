// Two Release binaries. CPU measures a complete application build and a
// separate sampler pass. The renderer measures submission and a synchronous
// readback, keeping that artificial sync cost visible.
#include "project.hpp"
#ifdef FX_RENDERER
#include "offscreen.hpp"
#else
#include "../allocations.hpp"
#endif
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <memory>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif

namespace {
using namespace rift;
using namespace project;
using Clock = std::chrono::steady_clock;
constexpr uint32_t warmup = 150, maximum = 100000;
constexpr int width = 1280, height = 720;
constexpr uint32_t segment_count = 4;
constexpr const char* segments[]{"gather", "impact", "decay", "rest"};

uint64_t rss() {
#if defined(__APPLE__) || defined(__linux__)
    rusage data{};
    if (getrusage(RUSAGE_SELF, &data) == 0) {
#ifdef __APPLE__
        return uint64_t(data.ru_maxrss);
#else
        return uint64_t(data.ru_maxrss) * 1024;
#endif
    }
#endif
    return 0;
}
struct Distribution {
    std::array<uint64_t, maximum> ns{};
    uint32_t count = 0;
    void push(Clock::duration d) {
        ns[count++] = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
    }
    uint64_t report(const char* label) {
        if (!count) {
            std::printf("\"%s\":null", label);
            return 0;
        }
        std::sort(ns.begin(), ns.begin() + count);
        const auto rank = [&](uint32_t pct) { return ns[(count * pct - 1) / 100]; };
        std::printf("\"%s\":{\"n\":%u,\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f}",
                    label, count, double(rank(50)) / 1000, double(rank(95)) / 1000,
                    double(rank(99)) / 1000, double(rank(100)) / 1000);
        const auto p99 = rank(99);
        count = 0;
        return p99;
    }
};
struct Bounds {
    uint32_t low = UINT32_MAX, high = 0;
    void add(uint32_t n) {
        low = std::min(low, n);
        high = std::max(high, n);
    }
    void report(const char* label) const { std::printf("\"%s\":[%u,%u],", label, low, high); }
};
struct Run {
    App app;
    Distribution build;
    std::array<Distribution, segment_count> phase;
#ifdef FX_RENDERER
    measure::Offscreen output;
    Distribution submit, render, total;

    // Keep full-frame downloads and PNG encoding out of the measured run.
    bool capture(const char* directory) {
        struct Pose {
            const char* name;
            Model model;
        };
        const Pose frames[]{
            {"fire", {0, 654, 41}},
            {"storm", {1, 536, 41}},
            {"gate", {2, 1150, 41}},
            {"overload", {2, 1030, 44, 0, 2}},
        };
        const auto port = viewport(width, height);
        for (const auto& frame : frames) {
            app.model = frame.model;
            char path[4096];
            const int n = std::snprintf(path, sizeof path, "%s/%s.png", directory, frame.name);
            if (n <= 0 || size_t(n) >= sizeof path || app.render(port) != Error::ok ||
                app.counts.omitted || !output.submit(app.ui.view(), port.scale) ||
                !output.read(nullptr, path)) {
                return false;
            }
            std::printf("%s %s %u ms, %u particles, %u draws\n", output.name(), frame.name,
                        frame.model.time_ms, app.counts.particles, output.draws());
        }
        return true;
    }
#else
    Distribution sample;
    uint64_t digest = 0;
    void consume(const fx::Sample& s) {
        if (!s.marks.empty()) {
            const auto& m = s.marks[s.marks.size() / 2];
            digest += (uint64_t(s.marks.size()) << 24) + uint64_t(m.rgb) + uint16_t(m.x);
        }
    }
    void sample_only(uint32_t count) {
        app.model.time_ms = 0;
        for (uint32_t i = 0; i < count + warmup; ++i) {
            app.advance(16);
            const auto start = Clock::now();
            consume(
                app.buffer.sample(app.model.cloud(), {.particles = cloud_limit, .marks = cloud_marks}));
            consume(app.buffer.sample(app.model.cue()));
            std::array<fx::Mark, 32> pulse;
            consume(fx::pulse(pulse, app.model.flash()));
            const auto end = Clock::now();
            if (i >= warmup) {
                sample.push(end - start);
            }
        }
    }
#endif
    bool workload(uint32_t spell, uint32_t load, uint32_t count, uint32_t budget) {
        const auto port = viewport(width, height);
        app.model = {spell, 0, 41, 0, load};
        if (app.render(port) != Error::ok) {
            return false;
        }
        Bounds quads, batches, particles, dropped, marks;
#ifdef FX_RENDERER
        Bounds draws;
        uint64_t sdl_submit = 0, sdl_read = 0;
#else
        const auto before = allocations;
        sample_only(count);
        app.model.time_ms = 0;
#endif
        for (uint32_t i = 0; i < count + warmup; ++i) {
            const auto start = Clock::now();
            app.advance(16);
            const auto result = app.render(port);
            const auto built = Clock::now();
            const auto v = app.ui.view();
            if (result != Error::ok || app.counts.omitted || v.controls.size() != 13 ||
                v.quads.empty() || v.batches.size() != 1 ||
                app.counts.dropped != (load == 2 ? loads[2] - cloud_limit : 0)) {
                std::fprintf(stderr, "%s %u sample %u rejected or degraded: %s\n", spells[spell].id,
                             loads[load], i, describe(result));
                return false;
            }
#ifdef FX_RENDERER
            const auto alloc0 = measure::requests.load(std::memory_order_relaxed);
            const auto draw_start = Clock::now();
            if (!output.submit(v, port.scale)) {
                return false;
            }
            const auto sent = Clock::now();
            const auto alloc1 = measure::requests.load(std::memory_order_relaxed);
            constexpr SDL_Rect spot{width / 2, height / 2, 1, 1};
            if (!output.read(&spot)) {
                return false;
            }
            const auto done = Clock::now();
            const auto alloc2 = measure::requests.load(std::memory_order_relaxed);
#endif
            if (i >= warmup) {
                build.push(built - start);
                const auto part = fx::phase(app.model.kind(), app.model.time_ms);
                const auto index = part == fx::Phase::done ? 3u : uint32_t(part);
                phase[index].push(built - start);
                quads.add(uint32_t(v.quads.size()));
                batches.add(uint32_t(v.batches.size()));
                particles.add(app.counts.particles);
                dropped.add(app.counts.dropped);
                marks.add(app.counts.marks);
#ifdef FX_RENDERER
                draws.add(output.draws());
                sdl_submit += alloc1 - alloc0;
                sdl_read += alloc2 - alloc1;
                submit.push(sent - draw_start);
                render.push(done - draw_start);
                total.push(done - start);
#endif
            }
        }
        std::printf("{\"spell\":\"%s\",\"ember_request\":%u,", spells[spell].id, loads[load]);
        particles.report("particles");
        dropped.report("dropped");
        marks.report("fx_marks");
        quads.report("quads");
        batches.report("batches");
#ifdef FX_RENDERER
        draws.report("sdl_draws");
        std::printf("\"sdl_submit_alloc_requests\":%llu,\"sdl_readback_alloc_requests\":%llu,",
                    static_cast<unsigned long long>(sdl_submit),
                    static_cast<unsigned long long>(sdl_read));
        submit.report("submit");
        std::putchar(',');
        render.report("renderer_including_readback");
        std::putchar(',');
        total.report("total_including_readback");
#else
        const auto calls = allocations - before;
        std::printf("\"new_calls\":%zu,", calls);
        sample.report("sample_only");
#endif
        std::putchar(',');
        const auto p99 = build.report("build");
        std::printf(",\"build_by_phase\":{");
        for (size_t i = 0; i < phase.size(); ++i) {
            if (i) {
                std::putchar(',');
            }
            phase[i].report(segments[i]);
        }
        std::printf("}}");
#ifndef FX_RENDERER
        if (calls || !digest) {
            return false;
        }
#endif
        return !budget || p99 <= uint64_t(budget) * 1000;
    }
    bool run(uint32_t count, uint32_t budget) {
        std::printf(
            "{\"schema\":1,\"host\":\"%s\",\"compiler\":\"%s\",\"configuration\":\"%s\","
            "\"width\":%d,\"height\":%d,\"step_ms\":16,\"warmup\":%u,\"samples\":%u,\"seed\":41,"
            "\"app_bytes\":%zu,\"ui_bytes\":%zu,\"fx_buffer_bytes\":%zu,\"mark_bytes\":%zu,"
            "\"texture_rgba_bytes\":%d,\"harness_bytes_including_app\":%zu,",
            FX_HOST, FX_COMPILER, FX_CONFIG, width, height, warmup, count, sizeof(App), sizeof(Ui),
            sizeof(app.buffer), sizeof(fx::Mark), pages[0].width * pages[0].height * 4, sizeof(Run));
#ifdef FX_RENDERER
        std::printf("\"stage\":\"offscreen\",\"renderer\":\"%s\",\"sdl_version\":%d,"
                    "\"presenter_bytes\":%zu,\"target_rgba_bytes\":%d,",
                    output.name(), SDL_GetVersion(), sizeof(sdl::Presenter), width * height * 4);
#else
        std::printf("\"stage\":\"cpu\",");
#endif
        std::printf("\"workloads\":[");
        bool pass = true;
        for (uint32_t spell = 0; spell < std::size(spells); ++spell) {
            for (uint32_t load = 0; load < std::size(loads); ++load) {
                if (spell || load) {
                    std::putchar(',');
                }
                pass &= workload(spell, load, count, budget);
            }
        }
        std::printf("],\"process_peak_rss_bytes\":%llu,\"build_p99_budget_us\":%u,\"pass\":%s}\n",
                    static_cast<unsigned long long>(rss()), budget, pass ? "true" : "false");
        return pass;
    }
};

bool number(std::string_view s, uint32_t& value) {
    const auto end = s.data() + s.size();
    const auto result = std::from_chars(s.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}
} // namespace

int main(int argc, char** argv) {
#ifdef FX_RENDERER
    if (argc == 3 && std::string_view(argv[1]) == "--capture") {
        auto run = std::make_unique<Run>();
        if (!run->output.open(width, height) || !run->capture(argv[2])) {
            std::fprintf(stderr, "capture failed: %s\n", SDL_GetError());
            return 1;
        }
        return 0;
    }
#endif
    uint32_t count = 0, budget = 0;
    if (argc < 2 || argc > 3 || !number(argv[1], count) || count < 150 || count > maximum ||
        (argc == 3 && !number(argv[2], budget))) {
        std::fprintf(stderr, "usage: benchmark samples[150..100000] [build-p99-limit-us]\n");
        return 2;
    }
    auto bench = std::make_unique<Run>();
#ifdef FX_RENDERER
    if (!bench->output.open(width, height) || !bench->run(count, budget)) {
        std::fprintf(stderr, "offscreen check failed: %s\n", SDL_GetError());
        return 1;
    }
    return 0;
#else
    return bench->run(count, budget) ? 0 : 1;
#endif
}
