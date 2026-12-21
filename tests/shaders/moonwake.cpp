#include "../allocations.hpp"
#include "project.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "Moonwake:%d: %s\n", __LINE__, #__VA_ARGS__);                         \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
using Game = Client<project::App>;
void layouts(Game& game) {
    const Viewport sizes[]{project::viewport(390, 844),
                           project::viewport(375, 667),
                           project::viewport(320, 568),
                           project::viewport(768, 1024),
                           project::viewport(844, 390),
                           project::viewport(1280, 720),
                           project::viewport(2560, 720),
                           project::viewport(560, 560),
                           project::viewport(1206, 2622, {0, 186, 0, 102}, 3),
                           project::viewport(1080, 2400, {90, 138, 90, 78}, 2.625f),
                           project::viewport(2622, 1206, {186, 0, 186, 72}, 3)};
    for (auto v : sizes) {
        CHECK(v.scale > 0 && game.app.render(v) == Error::ok);
        const auto view = game.app.ui.view();
        CHECK(view.controls.size() == 9 && view.materials.size() == 6);
        for (const auto& target : view.controls) {
            CHECK(view.actionable(target));
            if (target.name.view() != "cast") {
                CHECK(v.safe.contains(target.bounds.center()));
            }
        }
        const auto& rig = view.materials.front().params;
        const auto& moon = rig[7];
        const float top = (moon[2] - moon[3] * .46f) * rig[1][0];
        CHECK(top > 0);
        if (v.safe.w < 480 && v.safe.h > v.safe.w) {
            CHECK(top >= v.safe.y + 60);
        }
    }
}

void input(Game& game) {
    auto& app = game.app;
    const auto v = project::viewport(1280, 720);
    CHECK(app.render(v) == Error::ok);
    CHECK(game.input({EventKind::down, {499, 401}, 8, 9}));
    CHECK(game.input({EventKind::move, {640, 360}, 8, 9}));
    CHECK(!game.input({EventKind::up, {640, 360}, 8, 10}));
    CHECK(app.render(v) == Error::ok && app.ui.pointer_active());
    CHECK(app.model.casts == 0 && app.ui.view().materials[0].params[3][0] == 640);
    (void)game.input({EventKind::cancel});
    CHECK(!app.ui.pointer_active() && app.model.casts == 0);
    CHECK(game.input({EventKind::down, {490, 380}, 9, 1}));
    CHECK(app.render({}) != Error::ok);
    CHECK(!app.ui.pointer_active() && !game.accelerator('F'));
    CHECK(app.render(v) == Error::ok);
    CHECK(!game.input({EventKind::up, {640, 360}, 9, 1}) && app.model.casts == 0);
    CHECK(game.input({EventKind::down, {499, 401}, 8, 9}));
    CHECK(game.input({EventKind::up, {640, 360}, 8, 9}));
    CHECK(app.model.casts == 1 && app.model.x == 5000 && app.model.y == 5000);
    CHECK(game.accelerator('P') && !game.animating());
    game.advance(1234);
    CHECK(app.model.age == 0 && app.model.ms == 0);
    CHECK(game.accelerator('C') && app.render(v) == Error::ok);
    CHECK(app.ui.view().materials.empty());
    for (const auto& batch : app.ui.view().batches) {
        CHECK(batch.material == 0);
    }
    CHECK(game.accelerator('F') && !app.model.compare);
    CHECK(app.render(v) == Error::ok);
    CHECK(game.shortcut(Shortcut::slot3) && game.shortcut(Shortcut::slot4));
    reload::State state{};
    CHECK(reload::save(app, state));
    CHECK(game.accelerator('R') && app.model.casts == 0);
    auto corrupt = state;
    corrupt.words[3] = 3;
    CHECK(!reload::restore(app, corrupt) && app.model.casts == 0);
    CHECK(reload::restore(app, state));
    CHECK(app.model.casts == 2 && app.model.aura == 1 && app.model.companion == 1 && app.model.paused);
    CHECK(game.accelerator('R'));
}

void disabled(Game& game) {
    auto& app = game.app;
    const auto v = project::viewport(1280, 720);
    CHECK(app.render(v) == Error::ok && game.shortcut(Shortcut::slot1));
    CHECK(app.render(v) == Error::ok);
    const auto unlit = app.ui.view();
    for (const auto& batch : unlit.batches) {
        CHECK(!batch.material || unlit.materials[batch.material - 1].shader != 1);
    }
    CHECK(game.shortcut(Shortcut::slot2));
    CHECK(app.render(v) == Error::ok);
    for (const auto& batch : app.ui.view().batches) {
        CHECK(!batch.material || batch.page == 9); // Only Moonfrost's aura remains.
    }
    for (int i = 0; i < 3; ++i) {
        CHECK(game.shortcut(Shortcut::slot3));
    }
    CHECK(app.render(v) == Error::ok && app.ui.view().materials.empty());
    CHECK(!app.model.compare && game.accelerator('R'));
}

void animate(Game& game) {
    const auto v = project::viewport(1280, 720);
    for (int i = 0; i < 5000; ++i) {
        if (i % 17 == 0) {
            CHECK(game.accelerator('F'));
        }
        if (i % 29 == 0) {
            CHECK(game.shortcut(Shortcut::slot3));
        }
        if (i % 31 == 0) {
            CHECK(game.shortcut(Shortcut::slot4));
        }
        game.advance(137);
        CHECK(game.app.render(v) == Error::ok);
        const auto view = game.app.ui.view();
        CHECK(view.quads.size() <= 800 && view.batches.size() <= 48);
    }
    CHECK(game.app.model.ms == 85'000 && game.app.model.casts == 295);
}
} // namespace

int main() {
    auto game = std::make_unique<Game>();
    const auto before = allocations;
    layouts(*game);
    input(*game);
    disabled(*game);
    animate(*game);
    CHECK(before == allocations);
}
