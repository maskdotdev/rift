#include "../allocations.hpp"
#include "project.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "Prism:%d: %s\n", __LINE__, #__VA_ARGS__);                            \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
using Game = Client<project::App>;
void layouts(Game& game) {
    const Viewport sizes[]{project::viewport(320, 568),
                           project::viewport(568, 320),
                           project::viewport(390, 844),
                           project::viewport(844, 390),
                           project::viewport(768, 1024),
                           project::viewport(740, 740),
                           project::viewport(716, 620),
                           project::viewport(1280, 720),
                           project::viewport(2560, 720),
                           project::viewport(1206, 2622, {0, 186, 0, 102}, 3),
                           project::viewport(1080, 2400, {90, 138, 90, 78}, 2.625f),
                           project::viewport(2622, 1206, {186, 0, 186, 72}, 3)};
    for (auto v : sizes) {
        CHECK(game.app.render(v) == Error::ok);
        const auto view = game.app.ui.view();
        CHECK(view.controls.size() == 16 && view.materials.size() == 4);
        for (const auto& c : view.controls) {
            CHECK(view.actionable(c) && v.safe.contains(c.bounds.center()));
            CHECK(view.hit(c.bounds.center()) == &c);
        }
        CHECK(view.batches.size() == 6);
        const auto sky = view.batches.front();
        const auto last = sky.first + sky.count - 1;
        CHECK(view.quads[sky.first].xy[0].x <= .01f);
        CHECK(view.quads[last].xy[1].x >= v.screen.w - .01f);
        if (v.safe.w < 520 && v.safe.h > v.safe.w) {
            const auto moon = view.materials[0].params[1];
            const auto shore = project::Layout(v.safe).waterline;
            const float top = moon[1] - (shore - moon[1]) * .296f;
            CHECK(top >= view.find("lights")->bounds.bottom() + 4);
        }
    }
    // Keep controls at least 44 points on both orientations of a 3x display
    // after removing a notch and the home indicator from the available area.
    for (auto port : {project::viewport(1206, 2622, {0, 186, 0, 102}, 3),
                      project::viewport(2622, 1206, {186, 0, 186, 72}, 3)}) {
        CHECK(game.app.render(port) == Error::ok);
        for (const auto& c : game.app.ui.view().controls) {
            CHECK(c.bounds.w * port.scale >= 132 && c.bounds.h * port.scale >= 132);
        }
    }
}

void contacts(Game& game) {
    auto& app = game.app;
    const auto port = project::viewport(1280, 720);
    CHECK(app.render(port) == Error::ok);
    const auto stage = app.ui.view().find("cast")->bounds;
    CHECK(game.input({EventKind::down, {300, 401}, 8, 9}));
    CHECK(game.input({EventKind::move, {640, 360}, 8, 9}));
    CHECK(!game.input({EventKind::up, {640, 360}, 8, 10}));
    CHECK(app.render(port) == Error::ok && app.ui.pointer_active());
    CHECK(app.model.casts == 0 && app.ui.view().materials[0].params[5][0] == 640);
    CHECK(!game.accelerator('F') && !game.shortcut(Shortcut::slot3));
    CHECK(game.input({EventKind::move, {-500, 920}, 8, 9}));
    CHECK(app.render(port) == Error::ok);
    const auto& preview = app.ui.view().materials[0].params[5];
    CHECK(preview[0] == stage.x && preview[1] == stage.bottom());
    (void)game.input({EventKind::cancel});
    CHECK(!app.ui.pointer_active() && app.model.casts == 0);
    CHECK(game.input({EventKind::down, {302, 240}, 1, 4}));
    CHECK(app.render({}) != Error::ok && !app.ui.pointer_active());
    CHECK(!game.accelerator('F') && app.render(port) == Error::ok);
    CHECK(!game.input({EventKind::up, {640, 360}, 1, 4}) && app.model.casts == 0);
    CHECK(game.input({EventKind::down, {302, 240}, 1, 4}));
    CHECK(game.input({EventKind::up, stage.center(), 1, 4}));
    CHECK(app.model.casts == 1 && app.model.x == 5000 && app.model.y == 5000);
}

void controls(Game& game) {
    auto& app = game.app;
    const auto port = project::viewport(1280, 720);
    CHECK(game.accelerator('L') && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials.size() == 3);
    CHECK(game.accelerator('L') && game.accelerator('W') && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials.size() == 2);
    CHECK(game.accelerator('L'));
    CHECK(!app.model.lights && !app.model.water && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials.size() == 1);
    for (const auto& b : app.ui.view().batches) {
        CHECK(!b.material || b.material == 1);
    }
    CHECK(game.accelerator('F') && app.model.water && app.model.lights);
    CHECK(game.accelerator('C') && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials.empty());
    for (const auto& b : app.ui.view().batches) {
        CHECK(!b.material);
    }
    game.advance(810);
    CHECK(game.accelerator('P') && !game.animating());
    game.advance(3000);
    CHECK(app.model.age == 810 && app.model.ms == 810);
    // Newly selected effects must be visible even if the clock is paused at
    // the end of a sweep. Returning to a selection restarts that effect only.
    CHECK(game.shortcut(Shortcut::slot3) && !app.model.original && app.render(port) == Error::ok);
    const auto shine = app.ui.view().materials[3];
    CHECK(shine.shader == project::Kit::index<shader_fx::Shine>());
    CHECK(shine.params[2][0] > .35f && shine.params[2][0] < .56f);
    CHECK(game.accelerator('P'));
    game.advance(638);
    CHECK(app.render(port) == Error::ok && app.ui.view().materials[3].params != shine.params);
    CHECK(game.shortcut(Shortcut::slot3) && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials[3].params == shine.params);
    CHECK(app.model.age == 1448 && app.model.ms == 1448);
    reload::State state;
    CHECK(reload::save(app, state));
    CHECK(game.shortcut(Shortcut::slot1));
    auto corrupt = state;
    corrupt.words[0] = uint32_t(std::size(project::effects));
    CHECK(!reload::restore(app, corrupt) && app.model.effect == project::Effect::aura);
    corrupt = state;
    --corrupt.count;
    CHECK(!reload::restore(app, corrupt) && app.model.effect == project::Effect::aura);
    CHECK(reload::restore(app, state) && app.render(port) == Error::ok);
    CHECK(app.ui.view().materials[3].params == shine.params);
}

void animate(Game& game) {
    const auto port = project::viewport(1280, 720);
    game.app.model = {};
    for (size_t n = 0; n < 5000; ++n) {
        if (n % 17 == 0) {
            CHECK(game.accelerator('F'));
        }
        if (n % 29 == 0) {
            CHECK(game.accelerator('D'));
        }
        if (n % 41 == 0) {
            CHECK(game.accelerator('T'));
        }
        if (n % 10 == 0) {
            CHECK(game.shortcut(Shortcut(size_t(Shortcut::slot1) + (n / 10) % 6)));
        }
        game.advance(137);
        CHECK(game.app.render(port) == Error::ok);
        const auto view = game.app.ui.view();
        CHECK(view.quads.size() < 1024 && view.batches.size() == 6);
        CHECK(view.materials.size() == 4 && view.materials[1].shader == view.materials[2].shader);
    }
    CHECK(game.app.model.ms == 85000 && game.app.model.casts == 295);
    game.advance(UINT32_MAX);
    CHECK(game.app.model.age == shader_fx::Ripple::duration_ms && game.app.render(port) == Error::ok);
}
} // namespace

int main() {
    auto game = std::make_unique<Game>();
    const auto before = allocations;
    layouts(*game);
    contacts(*game);
    controls(*game);
    animate(*game);
    CHECK(before == allocations);
}
