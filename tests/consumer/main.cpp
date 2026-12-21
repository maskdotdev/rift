// This file sees only the installed SDK, no Rift source paths or SDL.
#include <array>
#include <cstdio>
#include <memory>
#include <rift/agent.hpp>
#include <rift/collection.hpp>
#include <rift/panel.hpp>
#include <rift/shader_fx.hpp>
#include <rift/shortcuts.hpp>
#include <rift/widgets.hpp>

int main() {
    using namespace rift;
    auto ui = std::make_unique<Ui>();
    const auto port = Viewport::fit(640, 360, {}, 1);
    const auto err = compose(*ui, port, 0, {}, [&] {
        const Rect rect{10, 20, 104, 12};
        ui->control("health", "Health", rect, Role::target);
        widgets::meter(*ui, rect, 60, 100, {rgb(0x76cc88), rgb(0x2c9855)});
    });
    if (err != Error::ok || ui->view().batches.size() != 1) {
        return 1;
    }
    constexpr Shortcuts keys{.menu = "health"};
    const Grid grid{port.safe, 2, 1, 48, 2};
    if (!ui->focus(keys.target(Shortcut::menu), FocusMode::quiet) || ui->navigation() ||
        grid_neighbor(grid, 0, EventKind::below) != 1) {
        return 4;
    }
    const auto tap = agent::tap(*ui, "health");
    if (tap.status != agent::Status::activated || tap.action.target.view() != "health") {
        return 2;
    }
    std::array<char, 2048> memory{};
    if (agent::inspect(*ui, port.scale, memory).empty()) {
        return 3;
    }
    panel::Program panel;
    constexpr std::uint8_t card[]{'R', 'P', 'N', 'L', 1, 1, 0, 0,
                                   0, 0, 0, panel::field_target, 1, 0, 0};
    if (!panel.load(card, {.fields = 1, .required = 1})) return 5;
    const auto layout = panel.layout(port.safe, 0, 0, [](panel::Item, float) { return 28.f; });
    if (!layout || layout->size() != 1 || (*layout)[0].box.w != port.safe.w) return 6;
    using Effects = shader_fx::Library<shader_fx::Flash, shader_fx::Water>;
    static_assert(Effects::programs.size() == 2);
    const auto painted = compose(*ui, port, 1, {}, [&] {
        Effects::bind(*ui, shader_fx::Water{.time_ms = 125});
        MaterialScope wave(*ui, 1);
        ui->image(port.safe, {1});
    });
    if (painted != Error::ok || ui->view().materials.size() != 1 ||
        ui->view().materials.front().shader != 2) {
        return 7;
    }
    std::puts(memory.data());
}
