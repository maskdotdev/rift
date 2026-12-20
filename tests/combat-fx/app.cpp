#include "../allocations.hpp"
#include "../pixel-fx/check.hpp"
#include "paint.hpp"
#include <algorithm>
#include <memory>

namespace {
using namespace rift;
using namespace project;
// Compare the actual atlas destinations, including phone layouts. A stress
// test should still let the viewer distinguish one target from the next.
void separated_targets(const App& app, Viewport v) {
    std::array<Rect, 64> boxes;
    size_t count = 0;
    const auto arena = paint::layout(v).arena;
    for (const auto& q : app.ui.view().quads) {
        if (q.uv != paint::crowd_guard.uv) {
            continue;
        }
        const Rect box{q.xy[0].x, q.xy[0].y, q.xy[2].x - q.xy[0].x, q.xy[2].y - q.xy[0].y};
        CHECK(count < boxes.size() && box.y >= arena.y && box.bottom() <= arena.bottom());
        for (size_t i = 0; i < count; ++i) {
            const auto overlap = intersect(boxes[i], box);
            CHECK(overlap.w * v.scale <= .25f || overlap.h * v.scale <= .25f);
        }
        boxes[count++] = box;
    }
    CHECK(count == loads[app.model.load]);
}
void layout_check(App& app, Viewport v) {
    for (uint32_t load : {0u, 1u, 2u}) {
        app.model = {.load = load};
        CHECK(app.render(v) == Error::ok);
        const auto view = app.ui.view();
        CHECK(view.batches.size() == 1 && view.controls.size() == 17);
        if (load) {
            separated_targets(app, v);
        }
        for (const auto& c : view.controls) {
            CHECK(view.actionable(c));
            CHECK(intersect(c.bounds, v.safe) == c.bounds);
            for (const auto& other : view.controls) {
                if (&c == &other) {
                    continue;
                }
                const auto overlap = intersect(c.bounds, other.bounds);
                CHECK(overlap.w < .01f || overlap.h < .01f);
            }
        }
    }
    app.model.cinema = true;
    CHECK(app.render(v) == Error::ok && app.ui.view().controls.size() == 1);
    CHECK(!app.shortcut(Shortcut::slot1));
    CHECK(app.shortcut(Shortcut::back) && !app.model.cinema);
}
void equal(App& a, App& b, Viewport port) {
    CHECK(a.model == b.model);
    CHECK(a.render(port) == Error::ok && b.render(port) == Error::ok);
    CHECK(a.counts == b.counts);
    const auto left = a.ui.view().quads, right = b.ui.view().quads;
    CHECK(left.size() == right.size());
    for (size_t i = 0; i < left.size(); ++i) {
        CHECK(left[i].xy == right[i].xy && left[i].uv == right[i].uv);
        CHECK(left[i].top == right[i].top && left[i].bottom == right[i].bottom);
    }
}
void replay(App& a, App& b) {
    const auto port = viewport(1280, 720);
    for (bool slow : {false, true}) {
        for (bool mirror : {false, true}) {
            for (bool tour : {false, true}) {
                a.model = b.model = {
                    .selected = 3, .time_ms = 1401, .tour = tour, .slow = slow, .mirror = mirror};
                a.advance(19759);
                for (int i = 0; i < 1162; ++i) {
                    b.advance(17);
                }
                b.advance(5);
                equal(a, b, port);
                const auto counts = a.counts;
                const auto revision = a.ui.view().revision;
                CHECK(a.render({}) == Error::viewport);
                CHECK(a.ui.view().revision == revision && a.counts == counts &&
                      !a.shortcut(Shortcut::slot3));
                equal(a, b, port);
                a.advance(UINT32_MAX);
                b.advance(UINT32_MAX - 14423);
                b.advance(14423);
                equal(a, b, port);
            }
        }
    }
}
void persistence(App& a, App& b) {
    a.model = {4, 380, 4733, 2, 3, true, false, true, true, false, 4};
    reload::State packet;
    CHECK(reload::save(a, packet) && packet.count == 11);
    CHECK(reload::restore(b, packet));
    equal(a, b, viewport(390, 844));
    for (size_t i = 0; i < 15; ++i) {
        auto bad = packet;
        if (i < 11) {
            bad.words[i] = UINT32_MAX;
        } else if (i == 11) {
            ++bad.count;
        } else if (i == 12) {
            --bad.count;
        } else if (i == 13) {
            ++bad.schema;
        } else {
            bad.words[7] = 0;
        }
        b.model = {};
        CHECK(!reload::restore(b, bad) && b.model == Model{});
    }
}
void workload(App& a) {
    const auto port = viewport(1280, 720);
    for (uint32_t load = 0; load < 3; ++load) {
        size_t peak = 0;
        for (uint32_t effect = 0; effect < std::size(moves); ++effect) {
            for (uint32_t ms = 0; ms < cycle_ms; ms += 7) {
                a.model = {effect, ms, (13 * ms) % wind_ms, load, 0, false, false, false, bool(ms % 2)};
                CHECK(a.render(port) == Error::ok);
                const auto v = a.ui.view();
                CHECK(v.batches.size() == 1 && v.controls.size() == 17);
                const auto bound = load == 2 ? combat::compact_marks : combat::full_marks;
                CHECK(!a.counts.omitted && a.counts.marks <= loads[load] * bound);
                if (load != 2) {
                    CHECK(!a.counts.dropped);
                }
                CHECK(v.quads.size() <= a.counts.marks + 2048);
                peak = std::max(peak, v.quads.size());
            }
        }
        std::printf("%u simultaneous effects, peak %zu / %zu quads\n", loads[load], peak, quad_limit);
    }
}
void present(App& a) {
    a.model = {};
    a.record_present(0, true);
    CHECK(a.fps() == 0);
    for (uint64_t i = 1; i <= 60; i++) {
        a.record_present(i * 8'333'334, false);
    }
    CHECK(a.fps() == 120);
    a.record_present(800'000'000, true);
    CHECK(a.fps() == 0);
    a.model.paused = true;
    a.record_present(2'000'000'000, false);
    CHECK(!a.fps());
}
void overflow(App& a) {
    const auto port = viewport(1280, 720);
    a.model = {};
    CHECK(a.render(port) == Error::ok);
    auto& ui = a.ui;
    const auto prior = ui.view();
    const auto* strike = prior.find("fx.slash");
    CHECK(strike);
    (void)ui.dispatch({EventKind::down, strike->bounds.center()});
    CHECK(ui.pointer_active());
    const auto s = combat::sample(a.scratch, combat::contact(Kind::critical, 25));
    CHECK(s.marks.size() > 8);
    CHECK(ui.begin(port.screen) == Error::ok);
    ui.control("unpublished", "Never published", port.screen);
    for (size_t i = 0; i < quad_limit - 8; ++i) {
        ui.fill({10, 20, 1, 1}, {});
    }
    fx::draw(ui, s.marks, {{480, 320}, 2, 1});
    CHECK(ui.finish() == Error::quad_overflow);
    CHECK(!ui.pointer_active() && !ui.view().find("unpublished"));
    CHECK(ui.view().revision == prior.revision && ui.view().quads.data() == prior.quads.data());
    CHECK(!a.shortcut(Shortcut::slot3));
    CHECK(a.render(port) == Error::ok);
}
} // namespace
int main() {
    auto a = std::make_unique<App>();
    auto b = std::make_unique<App>();
    const auto before = allocations;
    for (auto v :
         {viewport(1280, 720), viewport(1920, 1080), viewport(390, 844), viewport(844, 390),
          viewport(240, 960), viewport(960, 240), viewport(812, 762), viewport(320, 568),
          viewport(1179, 2556, {0, 177, 0, 102}, 3), viewport(2556, 1179, {177, 0, 177, 63}, 3)}) {
        layout_check(*a, v);
    }
    // Leave keyboard focus rings before comparing frame geometry with a fresh app.
    (void)a->ui.dispatch({EventKind::move, {-1, -1}});
    CHECK(!a->ui.navigation());
    replay(*a, *b);
    persistence(*a, *b);
    overflow(*a);
    workload(*a);
    present(*a);
    CHECK(allocations == before);
    std::puts("timing, input, layout, reload, bounds, rejection and allocation checks passed");
}
