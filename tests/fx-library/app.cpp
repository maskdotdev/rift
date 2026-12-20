#include "../allocations.hpp"
#include "../pixel-fx/check.hpp"
#include "paint.hpp"
#include <memory>
namespace {
using namespace rift;
using namespace project;
void layout_check(App& a, Viewport port) {
    for (const auto& tab : tabs) {
        a.model = {.selected = uint32_t(tab.first)};
        CHECK(a.render(port) == Error::ok);
        const auto view = a.ui.view();
        CHECK(view.batches.size() == 1 && view.controls.size() == 18 + tab.count);
        for (const auto& c : view.controls) {
            CHECK(view.actionable(c) && intersect(c.bounds, port.safe) == c.bounds);
            for (const auto& other : view.controls) {
                if (&c == &other) {
                    continue;
                }
                const auto both = intersect(c.bounds, other.bounds);
                CHECK(both.w < .01f || both.h < .01f);
            }
        }
        for (size_t i = 0; i < tab.count; ++i) {
            CHECK(a.shortcut(Shortcut(unsigned(Shortcut::slot1) + unsigned(i))));
            CHECK(a.model.selected == size_t(tab.first) + i);
            CHECK(a.render(port) == Error::ok);
        }
        if (tab.count == 7) {
            CHECK(!a.shortcut(Shortcut::slot9));
        }
        const auto last = a.ui.view();
        CHECK(last.find("time.step"));
        (void)a.ui.dispatch({EventKind::down, last.find("time.step")->bounds.center()});
        CHECK(a.ui.pointer_active() && !a.shortcut(Shortcut::slot1));
        const auto prev = a.counts;
        CHECK(a.render({}) == Error::viewport);
        CHECK(!a.ui.pointer_active() && !a.shortcut(Shortcut::slot1));
        CHECK(a.counts == prev && a.ui.view().revision == last.revision);
        CHECK(a.render(port) == Error::ok);
        CHECK(a.shortcut(Shortcut::back) && a.model.cinema);
        CHECK(a.render(port) == Error::ok && a.ui.view().controls.size() == 1);
        CHECK(!a.shortcut(Shortcut::slot2) && a.shortcut(Shortcut::back) && !a.model.cinema);
    }
}
// The silhouette should fit even at an integer zoom boundary. At departure
// the projectile's pool of light and the casting hand also agree on x.
void check_pose(App& a, Viewport v) {
    CHECK(a.render(v) == Error::ok);
    const auto& m = a.model;
    const bool blink = m.kind() == Kind::blink;
    int actors = 0;
    int hand = INT32_MIN, projection = INT32_MAX;
    auto physical = [&](float x) { return int(std::round(x * v.scale)); };
    for (const auto& q : a.ui.view().quads) {
        const int x = physical(std::min(q.xy[0].x, q.xy[1].x));
        const int width = physical(std::abs(q.xy[0].x - q.xy[1].x));
        if (q.uv == paint::glow.uv && width % 59 == 0 &&
            physical(q.xy[3].y - q.xy[0].y) == 11 * width / 59) {
            projection = x + 29 * (width / 59);
        }
        if (q.uv.w != 80.f / 768 || q.uv.h != 74.f / 512) {
            continue;
        }
        ++actors;
        for (auto p : q.xy) {
            CHECK(p.x >= v.safe.x - .01f && p.x <= v.safe.right() + .01f);
        }
        if (q.uv == paint::actor(3, 0).uv) {
            hand = x + (m.mirror ? 8 : 71) * (width / 80);
        }
    }
    CHECK(actors >= (blink ? 1 : 2));
    if (m.pack() == Pack::projectiles && !blink && !m.time_ms) {
        CHECK(projection == hand);
    }
}

void framing(App& a) {
    for (auto v : {viewport(320, 568), viewport(312, 620), viewport(390, 844),
                   viewport(1179, 2556, {0, 177, 0, 102}, 3), viewport(1280, 720)}) {
        for (unsigned mode = 0; mode < 4; ++mode) {
            for (auto k : {Kind::dodge, Kind::inferno, Kind::glacier, Kind::blink, Kind::arrow,
                           Kind::chain, Kind::volley, Kind::fireball, Kind::lance, Kind::meteor}) {
                for (uint32_t age : {0u, moves[uint32_t(k)].peak, lib::lookup(k)->time.impact_ms + 1}) {
                    a.model = {.selected = uint32_t(k),
                               .time_ms = age,
                               .tour = false,
                               .mirror = bool(mode & 1),
                               .cinema = bool(mode & 2)};
                    check_pose(a, v);
                }
            }
        }
    }
}
void timelines(App& a, App& b) {
    for (bool slow : {false, true}) {
        for (bool tour : {false, true}) {
            a.model = {.selected = 13,
                       .time_ms = 1220,
                       .wind = 233,
                       .fraction = slow ? 2u : 0u,
                       .tour = tour,
                       .slow = slow,
                       .mirror = true,
                       .palette = 5,
                       .surface = 3,
                       .intensity = 2};
            b.model = a.model;
            a.advance(UINT32_MAX);
            for (int i = 0; i < 65535; ++i) {
                b.advance(65537);
            }
            CHECK(a.model == b.model);
            auto target = a.model;
            reload::State state;
            CHECK(reload::save(a, state));
            b.model = {};
            CHECK(reload::restore(b, state) && b.model == target);
            for (size_t i = 0; i < state.count; ++i) {
                auto bad = state;
                bad.words[i] = UINT32_MAX;
                b.model = {};
                CHECK(!reload::restore(b, bad) && b.model == Model{});
            }
            if (tour) {
                a.advance(tour_ms * (slow ? 4 : 1));
                CHECK(a.model.selected == target.selected && a.model.time_ms == target.time_ms);
            }
        }
    }
    a.model = {};
    a.record_present(0, true);
    for (uint64_t i = 1; i <= 60; ++i) {
        a.record_present(i * 8333334, false);
    }
    CHECK(a.fps() == 120);
    a.record_present(800000000, true);
    CHECK(!a.fps());
}
void frames(App& a) {
    const auto port = viewport(1280, 720);
    for (uint32_t load = 0; load < std::size(loads); ++load) {
        size_t peak = 0;
        for (uint32_t i = 0; i < std::size(moves); ++i) {
            const auto& e = lib::catalog[i];
            for (uint32_t t = 0; t < e.time.end_ms; t += load == 2 ? 79 : 37) {
                a.model = {.selected = i,
                           .time_ms = t,
                           .wind = t % sky_ms,
                           .load = load,
                           .tour = false,
                           .mirror = bool(t & 1),
                           .surface = t % 4};
                CHECK(a.render(port) == Error::ok && !a.counts.omitted);
                const auto frame = a.ui.view();
                CHECK(frame.batches.size() == 1 && frame.controls.size() == 18 + a.model.tab().count);
                CHECK(frame.quads.size() <= a.counts.marks + 2048);
                if (load != 2) {
                    CHECK(!a.counts.dropped);
                }
                peak = std::max(peak, frame.quads.size());
            }
        }
        std::printf("%u instances, peak %zu / %zu quads\n", loads[load], peak, quad_limit);
    }
}
} // namespace
int main() {
    auto a = std::make_unique<App>(), b = std::make_unique<App>();
    const auto before = allocations;
    for (auto p :
         {viewport(1280, 720), viewport(1920, 1080), viewport(390, 844), viewport(844, 390),
          viewport(240, 960), viewport(960, 240), viewport(812, 762), viewport(320, 568),
          viewport(1179, 2556, {0, 177, 0, 102}, 3), viewport(2556, 1179, {177, 0, 177, 63}, 3)}) {
        layout_check(*a, p);
    }
    framing(*a);
    timelines(*a, *b);
    frames(*a);
    CHECK(allocations == before);
}
