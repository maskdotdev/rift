#include "allocations.hpp"
#include "paint.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "failure at %d: %s\n", __LINE__, #__VA_ARGS__);                       \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
using namespace project;
void activate(App& app, std::string_view id) {
    const auto tap = agent::tap(app.ui, id);
    CHECK(tap.status == agent::Status::activated);
    app.intent(tap.action.target);
}

void sizes(App& app) {
    constexpr Viewport invalid{};
    const Viewport ports[] = {viewport(1280, 720),
                              viewport(390, 844),
                              viewport(844, 390),
                              viewport(1170, 2532, {0, 150, 0, 102}, 3),
                              viewport(2532, 1170, {140, 0, 140, 52}, 3),
                              viewport(240, 240),
                              viewport(960, 240),
                              viewport(240, 960),
                              viewport(1024, 768),
                              viewport(4096, 4096)};
    const auto before = allocations;
    for (const auto& port : ports) {
        CHECK(port.scale > 0);
        CHECK(app.render(port) == Error::ok);
        for (const auto& experiment : experiments) {
            const auto id = experiment.id;
            activate(app, id);
            CHECK(app.render(port) == Error::ok);
            for (auto load : {"load.low", "load.medium", "load.high"}) {
                activate(app, load);
                for (uint32_t ms : {0u, 17u, 1337u, 60000u, UINT32_MAX}) {
                    app.advance(ms);
                    app.record_build(166666);
                    CHECK(app.render(port) == Error::ok);
                    const auto v = app.ui.view();
                    CHECK(v.find(load)->selected && v.find(id)->selected);
                    CHECK(v.controls.size() < 200 && v.quads.size() < 11000);
                    const auto load_count = app.model.workload();
                    const auto cells = app.visible();
                    switch (app.model.mode) {
                    case Mode::orbit:
                        CHECK(app.scene.size() == load_count && v.quads.size() >= load_count);
                        CHECK(cells.end == 0);
                        break;
                    case Mode::vault:
                        CHECK(cells.first < cells.end && cells.end <= load_count);
                        CHECK(cells.end - cells.first <= 12 * 9);
                        CHECK(v.controls.size() <=
                              std::size(experiments) + 8 + cells.end - cells.first);
                        break;
                    case Mode::loom:
                        CHECK(v.quads.size() >= 8192 && v.batches.size() == load_count + 3);
                        CHECK(cells.end == 0);
                        break;
                    case Mode::pond:
                    case Mode::city:
                    case Mode::flare:
                        CHECK(cells.end == 0 && v.quads.size() > load_count);
                        CHECK(v.find(experiment.styles[0].id) && v.find(experiment.styles[1].id));
                        break;
                    }
                    for (const auto& c : v.controls) {
                        CHECK(!c.enabled || v.actionable(c));
                        CHECK(intersect(c.bounds, port.safe) == c.bounds);
                    }
                }
                if (experiment.styles[0].id) {
                    for (auto style : {1u, 0u}) {
                        const auto* choice = experiment.styles[style].id;
                        activate(app, choice);
                        for (auto elapsed : {160u, 1024u, 5500u}) {
                            app.advance(elapsed);
                            CHECK(app.render(port) == Error::ok);
                            CHECK(app.ui.view().find(choice)->selected);
                            CHECK(app.ui.view().quads.size() < 11000);
                        }
                    }
                }
            }
        }
        const auto frame = app.ui.view();
        CHECK(app.render(invalid) == Error::viewport);
        CHECK(app.ui.view().revision == frame.revision);
    }
    CHECK(allocations == before);
}
void state_roundtrip(App& app) {
    const auto port = viewport(1280, 720);
    CHECK(app.render(port) == Error::ok);
    activate(app, "scene.vault");
    CHECK(app.render(port) == Error::ok);
    activate(app, "vault.last");
    CHECK(app.render(port) == Error::ok);
    activate(app, "slot.1000000");
    reload::State state;
    CHECK(reload::save(app, state));
    auto other = std::make_unique<App>();
    CHECK(reload::restore(*other, state));
    CHECK(other->render(port) == Error::ok);
    CHECK(other->ui.view().find("slot.1000000")->selected);
    reload::State copy;
    CHECK(reload::save(*other, copy) && state == copy);
    for (uint32_t i = 0; i < state.count; ++i) {
        auto broken = state;
        broken.count = i;
        CHECK(!reload::restore(*other, broken));
        broken = state;
        broken.words[i] = UINT32_MAX;
        CHECK(!reload::restore(*other, broken));
        CHECK(reload::save(*other, copy) && state == copy);
    }
}
void migration_and_motion() {
    auto app = std::make_unique<App>();
    const auto phone = viewport(390, 844);
    // The three-scene lab saved mode, three loads, time, pause, anchor and slot.
    reload::State legacy{2, 8, {1, 2, 2, 0, 0, 1, scroll_units, 1000000}};
    CHECK(reload::restore(*app, legacy));
    CHECK(app->render(phone) == Error::ok);
    CHECK(app->ui.view().find("slot.1000000")->selected);
    reload::State current, copy;
    CHECK(reload::save(*app, current));
    auto bad = legacy;
    bad.words[0] = 3;
    CHECK(!reload::restore(*app, bad));
    bad = legacy;
    ++bad.count;
    CHECK(!reload::restore(*app, bad));
    CHECK(reload::save(*app, copy) && current == copy);

    activate(*app, "scene.city");
    CHECK(app->render(phone) == Error::ok);
    CHECK(app->model.workload() == 100 && !app->model.alternate());
    activate(*app, "city.dawn");
    CHECK(app->model.paused && app->model.blend() == 1.f);
    activate(*app, "motion.pause");
    CHECK(app->render(phone) == Error::ok);
    activate(*app, "city.night");
    app->advance(600);
    CHECK(app->model.blend() == .5f);
    CHECK(app->render(viewport(844, 390)) == Error::ok && app->model.blend() == .5f);
    app->record_build(123);
    app->record_present(0, false);
    app->record_present(500000000, false);
    CHECK(app->fps() == 2.);
    CHECK(reload::save(*app, current));
    bad = current;
    bad.words[bad.count - 1] = transition_ms + 1;
    CHECK(!reload::restore(*app, bad) && app->fps() == 2.);
    CHECK(reload::save(*app, copy) && current == copy);
    auto other = std::make_unique<App>();
    CHECK(reload::restore(*other, current));
    CHECK(other->model.blend() == .5f && !other->model.alternate());
    CHECK(other->fps() == 0. && other->history.size() == 0);
    app->advance(407);
    other->advance(182);
    other->advance(225);
    CHECK(reload::save(*app, current) && reload::save(*other, copy) && current == copy);
    other->advance(UINT32_MAX);
    CHECK(other->model.blend() == 0.f && other->model.time_ms < cycle_ms);
}
void interaction() {
    auto client = std::make_unique<Client<App>>();
    auto& app = client->app;
    const auto port = viewport(1280, 720);
    const auto redraw = [&]() { CHECK(app.render(port) == Error::ok); };
    redraw();
    activate(app, "scene.vault");
    redraw();
    activate(app, "vault.first");
    redraw();
    const auto at = app.ui.view().find("slot.31")->bounds.center();
    CHECK(!client->input({EventKind::down, at, 4, 91}));
    CHECK(client->input({EventKind::move, {at.x, at.y - 125}, 4, 91}));
    redraw();
    CHECK(client->input({EventKind::up, {at.x, at.y - 150}, 4, 91}));
    redraw();
    CHECK(app.model.paused && !app.ui.pointer_active() && !app.model.selected);
    CHECK(!app.ui.view().find("slot.1"));
    CHECK(client->input({EventKind::wheel, at, 0, 0, -100}));
    redraw();
    CHECK(app.ui.view().find("slot.1"));
    CHECK(app.ui.focus("slot.1"));
    for (uint32_t i = 1; i <= 10; ++i) {
        CHECK(client->input({EventKind::below}));
        redraw();
        char id[24];
        std::snprintf(id, sizeof id, "slot.%u", i * 10 + 1);
        CHECK(app.ui.focused().view() == id);
    }
    CHECK(client->input({EventKind::accept}));
    redraw();
    CHECK(app.model.selected == 101);
    CHECK(client->input({EventKind::above}));
    redraw();
    CHECK(app.ui.focused().view() == "slot.91");
    activate(app, "vault.last");
    redraw();
    CHECK(app.ui.focus("slot.1000000"));
    CHECK(client->input({EventKind::above}));
    redraw();
    CHECK(app.ui.focused().view() == "slot.999990");
    CHECK(client->input({EventKind::below}));
    redraw();
    CHECK(app.ui.focused().view() == "slot.1000000");
    CHECK(!app.model.selected);
}

void stopped_rows() {
    Model m;
    m.mode = Mode::vault;
    for (uint32_t anchor : {0u, scroll_units}) {
        m.anchor = anchor;
        for (Rect r : {Rect{0, 0, 831, 464}, Rect{0, 0, 362, 445}, Rect{0, 0, 533, 183}}) {
            const auto grid = paint::table(r, m);
            const auto items = grid.visible();
            CHECK(items.end > items.first);
            CHECK(std::abs(grid.cell(items.first).y - r.y) < .001f);
            CHECK(std::abs(grid.cell(items.end - 1).bottom() - r.bottom()) < .001f);
        }
    }
}
void resets() {
    auto app = std::make_unique<App>();
    const auto initial = viewport(1280, 720);
    const auto retina = viewport(2560, 1440);
    CHECK(initial.screen == retina.screen && initial.scale != retina.scale);
    CHECK(app->render(initial) == Error::ok);
    app->record_build(11);
    CHECK(app->render({}) == Error::viewport);
    CHECK(app->history.size() == 1);
    CHECK(app->render(initial) == Error::ok && app->history.size() == 1);
    CHECK(app->render(retina) == Error::ok && app->history.size() == 0);
    app->record_build(12);
    auto inset = retina;
    inset.safe = inset.safe.inset(8);
    CHECK(app->render(inset) == Error::ok && app->history.size() == 0);
    app->record_build(13);
    activate(*app, "motion.pause");
    app->record_build(400);
    CHECK(app->history.p95_ns() == 13 && app->history.size() == 1);
    activate(*app, "load.medium");
    CHECK(app->history.size() == 0);
}
void timing() {
    History data{};
    for (uint64_t i = 1; i <= 120; ++i) {
        data.add(i * 1000);
    }
    CHECK(data.p95_ns() == 114000);
    for (int i = 0; i < 120; ++i) {
        data.add(500);
    }
    CHECK(data.p95_ns() == 500);
    data.clear();
    CHECK(data.size() == 0 && data.p95_ns() == 0);
    // Stress eviction of duplicate values and wraparound against a sorted copy.
    std::array<uint64_t, History::capacity> samples{};
    for (size_t i = 0; i < History::capacity * 6; ++i) {
        const auto value = (i * 719u) % 73u;
        samples[i % samples.size()] = value;
        data.add(value);
        auto sorted = samples;
        const auto count = std::min(i + 1, samples.size());
        std::sort(sorted.begin(), sorted.begin() + std::ptrdiff_t(count));
        CHECK(data.size() == count && data.p95_ns() == sorted[(count * 95 - 1) / 100]);
        CHECK(data.at(count - 1) == value);
        CHECK(data.at(0) == samples[(i + 1 - count) % samples.size()]);
    }
}
void presentation() {
    auto app = std::make_unique<App>();
    auto state = std::make_unique<Snapshot>();
    const auto port = viewport(1280, 720);
    CHECK(app->render(port) == Error::ok);
    for (unsigned i = 0; i < 40; ++i) {
        app->advance(16);
        app->record_build(125);
    }
    auto json = [&]() { return std::string_view(state->read(*app, port.scale)); };
    CHECK(json().find("\"fps\":null") != std::string_view::npos);
    // Count intervals, excluding the first present and every intermediate layout.
    for (uint64_t i = 0; i <= 30; ++i) {
        app->record_present(i * 500000000 / 30, i == 0);
        CHECK(app->render(port) == Error::ok);
        CHECK(app->fps() == (i == 30 ? 60. : 0.));
    }
    CHECK(json().find("\"fps\":60.0") != std::string_view::npos);
    CHECK(app->render({}) == Error::viewport && app->fps() == 60.);
    CHECK(agent::tap(app->ui, "motion.pause").status != agent::Status::activated);
    CHECK(app->render(port) == Error::ok && app->fps() == 60.);
    // Long stalls affect measured cadence, even though gameplay steps are capped.
    app->record_present(1000000000, false);
    CHECK(app->fps() == 2.);
    app->record_present(2000000000, true);
    CHECK(app->fps() == 0.);
    app->record_present(2500000000, false);
    CHECK(app->fps() == 2.);
    app->record_present(500, false);
    CHECK(app->fps() == 0.);
    app->record_present(500000500, false);
    activate(*app, "motion.pause");
    CHECK(app->fps() == 0. && json().find("\"fps\":null") != std::string_view::npos);
    app->record_present(5000000500, false);
    activate(*app, "motion.pause");
    app->record_present(6000000500, false);
    CHECK(app->fps() == 0.);
    app->record_present(6500000500, false);
    CHECK(app->fps() == 2.);
    activate(*app, "load.medium");
    CHECK(app->fps() == 0.);
    app->record_present(0, false);
    app->record_present(500000000, false);
    CHECK(app->fps() == 2.);
    CHECK(app->render(viewport(390, 844)) == Error::ok && app->fps() == 0.);
    app->record_present(0, false);
    app->record_present(500000000, false);
    activate(*app, "scene.city");
    CHECK(app->fps() == 0.);
}
} // namespace
int main() {
    auto app = std::make_unique<project::App>();
    timing();
    presentation();
    resets();
    stopped_rows();
    interaction();
    migration_and_motion();
    sizes(*app);
    state_roundtrip(*app);
}
