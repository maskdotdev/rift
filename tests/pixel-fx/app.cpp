#include "../allocations.hpp"
#include "check.hpp"
#include "paint.hpp"

#include <algorithm>
#include <memory>

namespace {
using namespace rift;
using namespace project;

void same_geometry(View a, View b) {
    CHECK(a.quads.size() == b.quads.size() && a.batches.size() == b.batches.size());
    CHECK(a.controls.size() == b.controls.size() && a.culled == b.culled);
    for (size_t i = 0; i < a.quads.size(); ++i) {
        const auto& x = a.quads[i];
        const auto& y = b.quads[i];
        CHECK(x.xy == y.xy && x.uv == y.uv && x.top == y.top && x.bottom == y.bottom);
    }
}
void layout(App& app, Viewport port) {
    CHECK(app.render(port) == Error::ok);
    const auto view = app.ui.view();
    CHECK(view.controls.size() == 13 && view.batches.size() == 1);
    for (const auto& c : view.controls) {
        CHECK(view.actionable(c));
        CHECK(intersect(c.bounds, port.safe) == c.bounds);
        for (const auto& other : view.controls) {
            if (&c != &other) {
                CHECK(intersect(c.bounds, other.bounds).w < .01f ||
                      intersect(c.bounds, other.bounds).h < .01f);
            }
        }
    }
}
void reload_state(App& app, App& next) {
    const auto port = viewport(390, 844);
    app.model = {2, 914, 902, 1, 2, true, false};
    CHECK(app.render(port) == Error::ok);
    reload::State packet;
    CHECK(reload::save(app, packet) && packet.count == 7);
    CHECK(reload::restore(next, packet));
    CHECK(next.model == app.model && next.render(port) == Error::ok);
    same_geometry(app.ui.view(), next.ui.view());
    for (size_t i = 0; i < 10; ++i) {
        auto corrupt = packet;
        if (i < 7) {
            corrupt.words[i] = UINT32_MAX;
        } else if (i == 7) {
            ++corrupt.schema;
        } else if (i == 8) {
            --corrupt.count;
        } else {
            ++corrupt.count;
        }
        next.model = {};
        CHECK(!reload::restore(next, corrupt));
        CHECK(next.model == Model{});
    }
}
void replay(App& app, App& next) {
    const auto v = viewport(1280, 720);
    for (uint32_t spell = 0; spell < 3; ++spell) {
        app.model = next.model = {spell, 0, 159, 1, 2};
        app.advance(4800 + 921);
        for (int i = 0; i < 357; ++i) {
            next.advance(16);
        }
        next.advance(9);
        CHECK(app.model == next.model);
        CHECK(app.render(v) == Error::ok && next.render(v) == Error::ok);
        same_geometry(app.ui.view(), next.ui.view());
        const auto before = app.model;
        const auto counts = app.counts;
        const auto revision = app.ui.view().revision;
        CHECK(app.render({}) == Error::viewport);
        CHECK(app.model == before && app.counts == counts && app.ui.view().revision == revision);
        CHECK(!app.shortcut(Shortcut::slot1));
        CHECK(app.render(v) == Error::ok);
        same_geometry(app.ui.view(), next.ui.view());
        CHECK(app.counts.dropped == 12288 && !app.counts.omitted);
    }
    app.model.time_ms = 2399;
    app.advance(UINT32_MAX);
    CHECK(app.model.time_ms == (2399ULL + UINT32_MAX) % cycle_ms);
}
void capacity(App& app) {
    const auto v = viewport(1280, 720);
    uint32_t maximum = 0;
    for (uint32_t spell = 0; spell < 3; ++spell) {
        for (uint32_t ms = 0; ms < cycle_ms; ms += 8) {
            app.model = {spell, ms, (ms * 631) % 1000, ms % 3, 2};
            CHECK(app.render(v) == Error::ok);
            const auto view = app.ui.view();
            CHECK(view.controls.size() == 13 && view.batches.size() == 1);
            CHECK(view.quads.size() <= app.counts.marks + 2048);
            CHECK(app.counts.marks <= spell_marks + cloud_marks);
            CHECK(app.counts.particles >= cloud_limit);
            CHECK(app.counts.dropped == 12288 && !app.counts.omitted);
            maximum = std::max(maximum, uint32_t(view.quads.size()));
        }
    }
    CHECK(maximum >= cloud_limit && maximum < quad_limit);
    std::printf("900 overload frames, peak %u / %zu quads\n", maximum, quad_limit);
}
void adapter(Ui& ui) {
    fx::Buffer<256> buffer;
    auto cue = fx::cast(fx::Kind::embers, 917, 32);
    const auto s = buffer.sample(cue);
    CHECK(s.particles == 64 && s.dropped == 0);
    constexpr Rect screen{0, 0, 1200, 900};
    CHECK(ui.begin(screen) == Error::ok);
    fx::draw(ui, s.marks, {{450.31f, 504.12f}, 3, 1.25f});
    CHECK(ui.finish() == Error::ok);
    const auto view = ui.view();
    CHECK(!view.quads.empty() && view.batches.size() == 1 && view.batches[0].page == 0);
    for (const auto& q : view.quads) {
        for (const auto& point : q.xy) {
            CHECK(std::abs(point.x * 1.25f - std::round(point.x * 1.25f)) < .001f);
            CHECK(std::abs(point.y * 1.25f - std::round(point.y * 1.25f)) < .001f);
        }
    }
    for (const auto grid : {fx::Grid{{10, 10}, 0, 1}, fx::Grid{{10, 10}, 1, 0},
                            fx::Grid{{NAN, 10}, 1, 1}, fx::Grid{{0, 0}, 1, NAN}}) {
        CHECK(ui.begin(screen) == Error::ok);
        fx::draw(ui, s.marks, grid);
        CHECK(ui.finish() == Error::geometry && ui.view().revision == view.revision);
    }
    // The caller owns the whole-frame budget. Even accidental overcommit
    // cannot publish a partial cue or a control from a rejected bank.
    CHECK(ui.begin(screen) == Error::ok);
    ui.control("invalid", "Never published", screen);
    for (size_t i = 0; i < quad_limit; ++i) {
        ui.fill({10, 10, 1, 1}, {});
    }
    fx::draw(ui, s.marks, {{450, 504}, 3, 1});
    CHECK(ui.finish() == Error::quad_overflow);
    CHECK(ui.view().revision == view.revision && !ui.view().find("invalid"));
}
} // namespace

int main() {
    auto app = std::make_unique<App>();
    auto next = std::make_unique<App>();
    const auto before = allocations;
    for (auto v : {viewport(1280, 720), viewport(390, 844), viewport(390, 720), viewport(844, 390),
                   viewport(760, 560), viewport(320, 620), viewport(960, 240), viewport(240, 960),
                   viewport(400, 400), viewport(1179, 2556, {0, 177, 0, 102}, 3),
                   viewport(2556, 1179, {177, 0, 177, 63}, 3)}) {
        layout(*app, v);
    }
    replay(*app, *next);
    reload_state(*app, *next);
    capacity(*app);
    adapter(app->ui);
    CHECK(allocations == before);
    std::puts("layout, inputs, time partition, reload, bounds, transaction and pixel alignment passed");
}
