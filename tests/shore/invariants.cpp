#include "../../hosts/render.hpp"
#include "../allocations.hpp"
#include <rift/lighting.hpp>
#include <rift/water.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

namespace {
using namespace rift;
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "shore:%d: %s\n", __LINE__, #__VA_ARGS__);                            \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)
constexpr Rect screen{0, 0, 320, 160};
constexpr Image art{1, {.25f, .25f, .5f, .5f}};
constexpr float bad = std::numeric_limits<float>::quiet_NaN();

void transaction(Ui& ui) {
    CHECK(ui.begin(screen, 1, art) == Error::ok);
    ui.control("safe", "Return to shore", screen);
    ui.image(screen, art, rgb(0xffcc99), rgb(0x27406a));
    CHECK(ui.finish() == Error::ok);
    const auto saved = ui.view();
    CHECK(saved.quads.size() == 1 && saved.quads.front().bottom == rgb(0x27406a));
    CHECK(!ui.dispatch({EventKind::down, {44, 44}, 1}));
    CHECK(ui.captured());
    CHECK(ui.begin(screen, 1, art) == Error::ok);
    ui.control("new", "Never publish", screen);
    ui.image(screen, art);
    ui.image_quad({{{1, 1}, {2, 1}, {2, bad}, {1, 2}}}, art, {}, {});
    CHECK(ui.finish() == Error::geometry);
    CHECK(ui.view().revision == saved.revision && ui.view().find("safe") && !ui.view().find("new"));
    CHECK(!ui.pointer_active() && !ui.captured());
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.image({440, 0, 10, 20}, {2}, {}, {});
    CHECK(ui.finish() == Error::texture);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.image_quad({}, {1, {0, .6f, 1, .7f}}, {}, {});
    CHECK(ui.finish() == Error::texture && ui.view().revision == saved.revision);
}

void coastline() {
    std::array<uint8_t, 32> pixels{};
    pixels.fill(255);
    for (size_t y = 0; y < 4; ++y) {
        pixels[8 * y + 2] = 0;
    }
    const auto original = pixels;
    CHECK(!water::distance(pixels, 9, 4) && pixels == original);
    CHECK(water::distance(pixels, 8, 4));
    CHECK(pixels[0] == 2 && pixels[1] == 1 && pixels[2] == 0 && pixels[3] == 1 && pixels[7] == 5);
    // The edge of a cropped map is not a beach.
    CHECK(pixels[31] == 5);
    water::Field field{pixels, 8, 4, {-10, 0}, 10};
    CHECK(field.wet({-10, 0}) && !field.wet({10, 0}) && field.wet({20, 0}));
    CHECK(!field.wet({70, 10}) && !field.wet({0, 40}) && !field.wet({bad, 3}));
    field.cell = bad;
    CHECK(!field.wet({20, 0}));
}

constexpr water::Brushes brushes{art, art, art, art};
void sky(Ui& ui) {
    constexpr auto white = rgb(0xffffff), blue = rgb(0x104080), ember = rgb(0xffbd52, 237);
    lighting::Rig flat;
    const auto original = rgb(0xe4dacf, 97);
    CHECK(flat.sample({}, original) == lighting::Shade{original, original});
    lighting::Rig rig({{white, blue}, {blue, blue}, {40, 30}, 60});
    CHECK(rig.sample({40, 30}) == lighting::Shade{white, blue});
    CHECK(rig.sample({110, 30}) == lighting::Shade{blue, blue});
    CHECK(rig.sample({110, 30}, original, false) == lighting::Shade{original, original});
    CHECK(rig.add({{110, 30}, 30, ember}));
    const auto near = rig.sample({110, 30}, original);
    CHECK(near.top.a == original.a && near.bottom.a == original.a && near.top.r > near.bottom.r);
    CHECK(ui.begin(screen, 1) == Error::ok);
    rig.pools(ui, art);
    rig.image(ui, screen, art, {110, 30}, original);
    lighting::cast(ui, {12, 23, 10, 20}, art, {10, 8}, blue);
    CHECK(ui.finish() == Error::ok);
    const auto frame = ui.view();
    CHECK(frame.batches.size() == 1 && frame.quads.size() == 3);
    CHECK(frame.quads[1].top == near.top && frame.quads[1].bottom == near.bottom);
    CHECK(frame.quads[2].xy[0] == Point{22, 51} && frame.quads[2].xy[3] == Point{12, 43});
    CHECK(ui.begin(screen, 1) == Error::ok);
    for (size_t i = 1; i < lighting::light_limit; ++i) {
        CHECK(rig.add({{}, 2, ember}));
    }
    CHECK(!rig.add({{}, 1, {}}) && !rig.valid());
    rig.pools(ui, art);
    CHECK(ui.finish() == Error::geometry && ui.view().revision == frame.revision);
    CHECK(!lighting::Rig({{}, {}, {}, bad}).valid());
}

void ripple(Ui& ui) {
    std::array<uint8_t, 64 * 32> depth{};
    for (size_t y = 0; y < 32; ++y) {
        for (size_t x = 11; x < 53; ++x) {
            depth[y * 64 + x] = 1;
        }
    }
    CHECK(water::distance(depth, 64, 32));
    water::Field field{depth, 64, 32, {}, 5};
    for (auto budget : {0u, 1u, 8u, 32u, 256u, 768u}) {
        CHECK(ui.begin(screen, 1) == Error::ok);
        auto a = water::paint(ui, field, brushes, {318, 13, 5, uint16_t(budget)});
        CHECK(ui.finish() == Error::ok && a.probes <= budget && a.quads <= budget);
        CHECK(a.quads == ui.view().quads.size());
        if (budget > 100) {
            CHECK(a.quads > 26);
        }
        for (const auto& q : ui.view().quads) {
            for (auto xy : q.xy) {
                CHECK(xy.x >= 55 && xy.x <= 265 && xy.y >= 0 && xy.y <= 160);
            }
        }
    }
    CHECK(ui.begin(screen, 1) == Error::ok);
    const auto still = water::paint(ui, field, brushes, {1500, 1, 32, 128, water::Detail::still});
    water::reflect(ui, field, {0, 0, 40, 50}, art, 200);
    CHECK(ui.finish() == Error::ok && ui.view().quads.empty() && !still.quads && !still.probes);
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::reflect(ui, field, {100, 10, 50, 90}, art, 700);
    CHECK(ui.finish() == Error::ok && ui.view().quads.size() == 5);
    const auto first = ui.view().quads.front();
    CHECK(first.xy[0].y > first.xy[3].y && first.xy[3].y == 100 && first.bottom.a > first.top.a);
    CHECK(first.uv.bottom() == art.uv.bottom() && ui.view().quads.back().uv.y == art.uv.y);
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::reflect(ui, field, {35, 10, 50, 90}, art, 700, {}, true);
    CHECK(ui.finish() == Error::ok && !ui.view().quads.empty());
    for (const auto& q : ui.view().quads) {
        CHECK(q.xy[0].x > q.xy[1].x && q.xy[1].x >= 55);
        CHECK(q.uv.y >= art.uv.y && q.uv.bottom() <= art.uv.bottom());
    }
    const auto rev = ui.view().revision;
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::paint(ui, field, brushes, {50, 3, 32, 769});
    CHECK(ui.finish() == Error::geometry);
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::reflect(ui, field, {0, 0, 10, 10}, {9}, 100);
    CHECK(ui.finish() == Error::texture && ui.view().revision == rev);
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::paint(ui, field, {{1}, {2}, {1}, {1}}, {0, 0, 32, 0});
    CHECK(ui.finish() == Error::texture);
    CHECK(ui.begin(screen, 1) == Error::ok);
    water::paint(ui, {}, brushes, {});
    CHECK(ui.finish() == Error::geometry);
}

void coverage(Ui& ui) {
    // Sun glints may spend spare capacity only. Even a completely wet
    // viewport with a tight budget must reach the final row of water.
    std::array<uint8_t, 64 * 32> a{};
    a.fill(255);
    water::Field field{a, 64, 32, {0, 0}, 5};
    for (uint64_t tick : {0u, 555u, 1900u, 4127u}) {
        CHECK(ui.begin(screen, 1) == Error::ok);
        auto full = water::paint(ui, field, brushes, {tick, 93, 4, 128});
        CHECK(ui.finish() == Error::ok && full.probes == 128 && full.quads == 128);
        const auto image = ui.view();
        CHECK(image.quads.back().xy[0].y > 133);
        CHECK(ui.begin(screen.shifted(40, -24), 1) == Error::ok);
        auto next = field;
        next.origin = {40, -24};
        auto moved = water::paint(ui, next, brushes, {tick, 93, 4, 128});
        CHECK(ui.finish() == Error::ok && moved.quads == full.quads);
        for (size_t i = 0; i < full.quads; ++i) {
            auto q = ui.view().quads[i], prior = image.quads[i];
            CHECK(prior.top == q.top && prior.uv == q.uv);
            for (int k = 0; k < 4; ++k) {
                const auto d = q.xy[size_t(k)], p = prior.xy[size_t(k)];
                CHECK(std::abs((d.x - p.x) - 40) < .001f && std::abs((d.y - p.y) + 24) < .001f);
            }
        }
    }
    // Clip caps don't depend on the pattern of wet cells or sensor time.
    for (unsigned budget = 1; budget <= water::surface_limit; ++budget) {
        CHECK(ui.begin(screen, 1) == Error::ok);
        auto stats = water::paint(ui, field, brushes, {UINT64_MAX, budget, 1, uint16_t(budget)});
        CHECK(ui.finish() == Error::ok && stats.probes <= budget && stats.quads <= budget);
    }
}
void pressure() {
    struct Host {
        uint32_t hz;
        uint32_t idle_hz() const { return hz; }
    };
    CHECK(host::idle_hz(Host{0}) == 0 && host::idle_hz(Host{20}) == 20 &&
          host::idle_hz(Host{500}) == 120);
    CHECK(host::idle_hz(42) == 0);
    host::Cadence cadence;
    struct Scene {
        uint32_t hz;
        uint32_t animation_hz() const { return hz; }
    };
    // A real 60 Hz callback quantized to integer milliseconds repeats
    // 16,17,17 in any of three phases. It must never turn into 40 Hz.
    for (unsigned rate : {10u, 12u, 20u, 24u, 30u, 60u}) {
        for (unsigned hostHz : {60u, 90u, 120u}) {
            for (unsigned phase = 0; phase < hostHz; ++phase) {
                host::Cadence clock;
                uint32_t draws = 0, advanced = 0;
                for (unsigned i = phase; i < phase + hostHz; ++i) {
                    uint32_t delta = (i + 1) * 1000 / hostHz - i * 1000 / hostHz;
                    if (clock.due(Scene{rate}, delta, false)) {
                        advanced += delta;
                        ++draws;
                    }
                }
                CHECK(draws == rate && advanced == 1000);
            }
        }
    }
    {
        host::Cadence clock;
        uint32_t stall = 300, immediate = 1;
        CHECK(clock.due(Scene{60}, stall, false) && stall == 100);
        CHECK(!clock.due(Scene{60}, immediate, false));
    }
    unsigned count = 0, elapsed = 0;
    for (unsigned i = 0; i < 125; i++) {
        uint32_t dt = 8;
        if (cadence.due(Scene{24}, dt, false)) {
            ++count;
            elapsed += dt;
        }
    }
    CHECK(count == 24 && elapsed == 1000);
    uint32_t dt = 4;
    CHECK(!cadence.due(Scene{10}, dt, false));
    CHECK(cadence.due(Scene{10}, dt, true) && dt == 8);
    CHECK(!cadence.due(Scene{10}, dt, false));
    cadence.reset();
    CHECK(cadence.due(Scene{0}, dt, false) && dt == 8);
    CHECK(cadence.due(42, dt, false) && dt == 8);
    water::Pressure budget;
    for (int i = 0; i < 60; i++) {
        budget.record(i % 10 ? 300 : 8800, 4000);
    }
    CHECK(!budget.low());
    for (int i = 0; i < 8; i++) {
        budget.record(4400, 4000);
    }
    CHECK(budget.low());
    for (int i = 0; i < 50; i++) {
        budget.record(850, 4000);
    }
    CHECK(budget.low());
    budget.record(11000, 4000);
    for (int i = 0; i < 89; i++) {
        budget.record(350, 4000);
    }
    CHECK(budget.low());
    budget.record(350, 4000);
    CHECK(!budget.low());
    for (int i = 0; i < 8; i++) {
        budget.record(UINT32_MAX, 4000);
    }
    CHECK(budget.low());
    budget.reset();
    CHECK(!budget.low());
}

void trails(Ui& ui) {
    std::array<uint8_t, 64 * 32> depth{};
    depth.fill(255);
    const water::Field field{depth, 64, 32, {}, 5};
    for (auto velocity : {Point{10, 0}, Point{-10, 0}, Point{0, 10}, Point{0, -10}, Point{5, 5}}) {
        water::Wake wake;
        wake.track(0, {0, 0}, true);
        wake.track(100, velocity, true);
        CHECK(ui.begin(screen, 1) == Error::ok);
        wake.draw(ui, field, art, 400, {120, 70}, 1, 48);
        CHECK(ui.finish() == Error::ok && ui.view().quads.size() == 1);
        const auto crest = ui.view().quads.front();
        CHECK(crest.uv.h == art.uv.h * .5f);
        const auto along = [&](Point p) { return (p.x - 120) * velocity.x + (p.y - 70) * velocity.y; };
        CHECK(along(crest.xy[0]) + along(crest.xy[1]) > 0);
        CHECK(along(crest.xy[2]) + along(crest.xy[3]) < 0);
        CHECK(crest.top.a > crest.bottom.a && crest.bottom.a > 0);
    }
}
void crossing() {
    water::Wake wake;
    wake.track(100, {0, 0}, true);
    CHECK(!wake.active(100));
    wake.track(300, {6, 0}, true);
    CHECK(wake.active(300));
    // A long pause, clock reversal, teleport or dry bank must not join unrelated points.
    wake.track(450, {800, 0}, true);
    CHECK(!wake.active(450));
    wake.track(550, {815, 0}, true);
    CHECK(wake.active(550));
    wake.track(600, {820, 0}, false);
    CHECK(!wake.active(600));
    wake.track(700, {823, 0}, true);
    wake.track(900, {830, 0}, true);
    CHECK(wake.active(900) && !wake.active(3000));
    wake.track(20, {826, 0}, true);
    CHECK(!wake.active(20));
}
} // namespace

int main() {
    const auto ui = std::make_unique<rift::Ui>();
    const auto start = allocations;
    transaction(*ui);
    coastline();
    sky(*ui);
    ripple(*ui);
    coverage(*ui);
    pressure();
    crossing();
    trails(*ui);
    CHECK(allocations == start);
}
