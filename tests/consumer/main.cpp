// This file sees only the installed SDK, no Rift source paths or SDL.
#include <array>
#include <cstdio>
#include <memory>
#include <rift/agent.hpp>
#include <rift/client.hpp>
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
    const auto tap = agent::tap(*ui, "health");
    if (tap.status != agent::Status::activated || tap.action.target.view() != "health") {
        return 2;
    }
    std::array<char, 2048> memory{};
    if (agent::inspect(*ui, port.scale, memory).empty()) {
        return 3;
    }
    std::puts(memory.data());
}
