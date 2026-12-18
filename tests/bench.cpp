#include "allocations.hpp"
#include "app.hpp"
#include "skin.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <memory>

namespace {
using namespace rift;
using namespace ruins;
using Clock = std::chrono::steady_clock;
constexpr uint32_t sample_limit = 100000;
struct Data {
    App app;
    std::array<uint64_t, sample_limit> ns{};
    uint32_t n = 0;
    uint64_t worst_p99 = 0;
};
bool number(const char* word, uint32_t& n) {
    std::string_view text(word);
    auto result = std::from_chars(text.data(), text.data() + text.size(), n);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}
template <typename Fn> bool measure_scene(Data& d, const char* name, Fn render) {
    constexpr uint32_t warmup = 256;
    uint64_t guard = 0;
    const auto before = allocations;
    for (uint32_t i = 0; i < d.n + warmup; ++i) {
        const auto start = Clock::now();
        const Error error = render(i);
        const auto stop = Clock::now();
        if (error != Error::ok) {
            std::fprintf(stderr, "frame %s %u: %s\n", name, i, describe(error));
            return false;
        }
        if (i >= warmup) {
            d.ns[i - warmup] =
                uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
        }
        const auto v = d.app.ui.view();
        if (v.quads.empty() || v.batches.empty()) {
            return false;
        }
        guard += v.quads[(i * 3571u) % v.quads.size()].top.a;
    }
    const size_t calls = allocations - before;
    std::sort(d.ns.begin(), d.ns.begin() + d.n);
    const auto percentile = [&](uint32_t p) { return d.ns[(d.n * p + 99) / 100 - 1]; };
    const auto view = d.app.ui.view();
    d.worst_p99 = std::max(d.worst_p99, percentile(99));
    std::printf("{\"name\":\"%s\",\"samples\":%u,\"quads\":%zu,\"batches\":%zu,"
                "\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f,"
                "\"new_calls\":%zu,\"guard\":%llu}",
                name, d.n, view.quads.size(), view.batches.size(), double(percentile(50)) / 1000,
                double(percentile(95)) / 1000, double(percentile(99)) / 1000,
                double(d.ns[d.n - 1]) / 1000, calls, static_cast<unsigned long long>(guard));
    return calls == 0;
}

template <bool rotated> Error crowd(App& app, uint32_t tick) {
    auto& scene = app.scene;
    auto& ui = app.ui;
    scene.reset();
    if (ui.begin({0, 0, 1280, 720}, 1) != Error::ok) {
        return ui.finish();
    }
    for (uint32_t i = 0; i < sprite_limit; ++i) {
        const float x = float((i * 47 + tick * 3) % 1248);
        const float y = float((i * 107 + tick * 5) % 688);
        const Sprite sprite{{x, y, 32, 32}, skin::icon(int(i % 16)), y, int8_t(i % 3)};
        if constexpr (rotated) {
            const float angle = float((tick + i) % 1024) * .006135923f;
            scene.add(sprite, {angle, {.5f, .75f}, bool(i % 2)});
        } else {
            scene.add(sprite);
        }
    }
    scene.paint(ui);
    return ui.finish();
}
Error inventory(Ui& ui, uint32_t tick) {
    if (ui.begin({0, 0, 1280, 720}, 1) != Error::ok) {
        return ui.finish();
    }
    Grid grid{{0, 0, 1280, 720}, 1'000'000, 16, 76, 4, float((tick * 37) % 4'900'000)};
    const auto visible = grid.visible();
    if (visible.end - visible.first > 160) {
        return Error::layout;
    }
    for (uint32_t i = visible.first; i < visible.end; ++i) {
        const auto cell = grid.cell(i);
        char name[24];
        std::snprintf(name, sizeof name, "loot.%u", i);
        ui.control(name, "Satchel", cell, Role::item);
        ui.image(cell, skin::icon(int(i % 16)));
        label(ui, atlas::body, "100", {cell.x, cell.y + 48, cell.w - 4, 18}, {16, {}, Align::end});
    }
    return ui.finish();
}
} // namespace

int main(int argc, char** argv) {
    auto data = std::make_unique<Data>();
    auto& d = *data;
    auto& app = d.app;
    d.n = 5000;
    uint32_t budget_us = 0;
    if (argc > 3 || (argc > 1 && !number(argv[1], d.n)) || (argc > 2 && !number(argv[2], budget_us)) ||
        d.n < 100 || d.n > sample_limit) {
        std::fprintf(stderr, "rift_bench [samples 100..100000] [p99_budget_us]\n");
        return 2;
    }
    const auto desktop = viewport(1280, 720);
    const auto phone = viewport(1170, 2532, {0, 150, 0, 102}, 3);
    std::printf("{\"schema\":1,\"stage\":\"cpu_build_only\",\"ui_bytes\":%zu,"
                "\"scene_bytes\":%zu,\"frames\":[",
                sizeof(Ui), sizeof(Scene));
    if (!measure_scene(d, "encounter", [&](uint32_t i) {
            app.model.last_skill = Skill::ember;
            app.model.last_damage = 42;
            app.model.effect_ms = i % effect_duration;
            return app.render(desktop);
        })) {
        return 1;
    }
    std::putchar(',');
    app.model = {};
    app.model.page = Page::pack;
    if (!measure_scene(d, "inventory_phone", [&](uint32_t i) {
            app.model.selected = uint16_t(i % std::size(items));
            return app.render(phone);
        })) {
        return 1;
    }
    std::putchar(',');
    if (!measure_scene(d, "virtual_grid_1m", [&](uint32_t i) { return inventory(app.ui, i); })) {
        return 1;
    }
    std::putchar(',');
    if (!measure_scene(d, "depth_sort_4096", [&](uint32_t i) { return crowd<false>(app, i); })) {
        return 1;
    }
    std::putchar(',');
    if (!measure_scene(d, "rotate_4096", [&](uint32_t i) { return crowd<true>(app, i); })) {
        return 1;
    }
    const bool within = !budget_us || d.worst_p99 <= uint64_t(budget_us) * 1000;
    std::printf("],\"p99_budget_us\":%u,\"pass\":%s}\n", budget_us, within ? "true" : "false");
    return within ? 0 : 1;
}
