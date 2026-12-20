// Exercise only the first 160 ms after contact, including all seven moves.
// There are no quiet frames padding the distributions.
#include "project.hpp"
#ifdef FX_RENDERER
#include "../pixel-fx/offscreen.hpp"
#else
#include "../allocations.hpp"
#endif
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif

namespace {
using namespace rift;
using namespace project;
using Clock = std::chrono::steady_clock;
constexpr uint32_t warmup = 160, maximum = 100000;
constexpr int width = 1280, height = 720;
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
#ifdef FX_RENDERER
    measure::Offscreen output;
    Distribution submit, total;
#else
    Distribution sample, independent;
    uint64_t digest = 0;
    void consume(const fx::Sample& s) {
        if (s.omitted || s.marks.empty()) {
            std::abort();
        }
        const auto& m = s.marks[s.marks.size() / 2];
        const auto& tail = s.marks.back();
        digest += (uint64_t(s.marks.size()) << 24) + uint64_t(m.rgb) + uint16_t(m.x) + uint16_t(tail.y);
    }
    void sample_only(uint32_t n, bool share) {
        const uint32_t cap = n == 64 ? combat::compact_marks : combat::full_marks;
        if (share && n > 1) {
            combat::Group group{app.scratch, app.model.cue(), {.marks = cap}};
            for (uint32_t i = 0; i < n; ++i) {
                consume(group.sample(fx::noise(41, i)));
            }
        } else {
            for (uint32_t i = 0; i < n; ++i) {
                consume(combat::sample(app.scratch, app.model.cue(i), {.marks = cap}));
            }
        }
    }
#endif
    void prepare(uint32_t which, uint32_t load, uint32_t i) {
        auto& m = app.model;
        m.selected = which;
        m.load = load;
        m.time_ms = contact_ms + (i * 17) % 160;
        m.wind = (i * 17) % wind_ms;
        m.mirror = (i / 160) % 2 != 0;
    }
    bool workload(uint32_t which, uint32_t load, uint32_t frames) {
        const auto port = viewport(width, height);
        const uint32_t n = loads[load];
        Bounds quads, marks, batches;
#ifdef FX_RENDERER
        Bounds draws;
        uint64_t submit_allocations = 0, read_allocations = 0;
#else
        const auto before = allocations;
        for (uint32_t i = 0; i < frames + warmup; ++i) {
            prepare(which, load, i);
            const auto start = Clock::now();
            sample_only(n, true);
            const auto stop = Clock::now();
            if (i >= warmup) {
                sample.push(stop - start);
            }
            if (n > 1) {
                const auto a = Clock::now();
                sample_only(n, false);
                const auto b = Clock::now();
                if (i >= warmup) {
                    independent.push(b - a);
                }
            }
        }
#endif
        for (uint32_t i = 0; i < frames + warmup; ++i) {
            prepare(which, load, i);
            const auto start = Clock::now();
            const auto status = app.render(port);
            const auto built = Clock::now();
            const auto view = app.ui.view();
            if (status != Error::ok || app.counts.omitted || !app.counts.marks ||
                view.batches.size() != 1 || (load != 2 && app.counts.dropped) ||
                view.controls.size() != 17) {
                std::fprintf(stderr, "Workload %s x%u, iteration %u rejected or degraded\n",
                             moves[which].id, n, i);
                return false;
            }
#ifdef FX_RENDERER
            const auto entry = measure::requests.load(std::memory_order_relaxed);
            const auto send = Clock::now();
            if (!output.submit(view, port.scale)) {
                return false;
            }
            const auto sent = Clock::now();
            const auto during = measure::requests.load(std::memory_order_relaxed);
            constexpr SDL_Rect spot{width / 2, height / 2, 1, 1};
            if (!output.read(&spot)) {
                return false;
            }
            const auto sync = Clock::now();
            const auto end = measure::requests.load(std::memory_order_relaxed);
#endif
            if (i < warmup) {
                continue;
            }
            build.push(built - start);
            quads.add(uint32_t(view.quads.size()));
            batches.add(uint32_t(view.batches.size()));
            marks.add(app.counts.marks);
#ifdef FX_RENDERER
            submit.push(sent - send);
            total.push(sync - start);
            draws.add(output.draws());
            submit_allocations += during - entry;
            read_allocations += end - during;
#endif
        }
        std::printf("{\"effect\":\"%s\",\"instances\":%u,", moves[which].id, n);
        marks.report("marks");
        quads.report("quads");
        batches.report("batches");
#ifdef FX_RENDERER
        draws.report("draws");
        std::printf("\"sdl_submit_requests\":%llu,\"sdl_read_requests\":%llu,",
                    (unsigned long long)submit_allocations, (unsigned long long)read_allocations);
        submit.report("submit");
        std::printf(",");
        total.report("build_submit_read");
        std::printf(",");
#else
        const auto requests = allocations - before;
        if (requests) {
            return false;
        }
        std::printf("\"cpp_new_requests\":%zu,", requests);
        sample.report("sample");
        std::printf(",");
        if (n > 1) {
            independent.report("independent");
            std::printf(",");
        }
#endif
        build.report("build");
        std::puts("}");
        return true;
    }
    bool run(uint32_t count) {
#ifdef FX_RENDERER
        if (!output.open(width, height)) {
            return false;
        }
        std::printf("{\"renderer\":\"%s\",\"sdl\":%d,\n", output.name(), SDL_GetVersion());
#else
        std::puts("{\"renderer\":null,");
#endif
        std::printf("\"host\":\"%s\",\"config\":\"%s\",\"compiler\":\"%s\","
                    "\"size\":[%d,%d],\"app_bytes\":%zu,\"mark_bytes\":%zu,\"scratch_bytes\":%zu,"
                    "\"warmup\":%u,\"window_ms\":160,\"workloads\":[\n",
                    COMBAT_HOST, COMBAT_CONFIG, COMBAT_COMPILER, width, height, sizeof(app),
                    sizeof(fx::Mark), sizeof(app.scratch), warmup);
        for (uint32_t load = 0; load < std::size(loads); ++load) {
            for (uint32_t which = 0; which < std::size(moves); ++which) {
                if (load || which) {
                    std::printf(",");
                }
                if (!workload(which, load, count)) {
                    return false;
                }
            }
        }
        std::printf("],\"peak_rss_bytes\":%llu", (unsigned long long)rss());
#ifndef FX_RENDERER
        std::printf(",\"digest\":%llu", (unsigned long long)digest);
#endif
        std::puts("}");
        return true;
    }
};
} // namespace
int main(int argc, char** argv) {
    uint32_t n = 1600;
    if (argc > 2) {
        return 2;
    }
    if (argc == 2) {
        const std::string_view s = argv[1];
        const auto end = s.data() + s.size();
        const auto r = std::from_chars(s.data(), end, n);
        if (r.ec != std::errc{} || r.ptr != end || n < 1 || n > maximum) {
            return 2;
        }
    }
    auto run = std::make_unique<Run>();
    if (!run->run(n)) {
#ifdef FX_RENDERER
        std::fprintf(stderr, "%s\n", SDL_GetError());
#endif
        return 1;
    }
    return 0;
}
