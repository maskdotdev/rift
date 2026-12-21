#include "../../hosts/render.hpp"
#include "api.hpp"
#include "project.hpp"
#include <new>
#include <rift/agent.hpp>

namespace {
using namespace rift;
using Game = Client<project::App>;
Game& game(void* p) {
    return *static_cast<Game*>(p);
}
const live::Api table{
    live::protocol,
    sizeof(live::Api),
    sizeof(Ui),
    sizeof(reload::State),
    []() -> void* { return new (std::nothrow) Game{}; },
    [](void* p) { delete static_cast<Game*>(p); },
    [](void* p) -> Ui& { return game(p).app.ui; },
    []() -> std::span<const TexturePage> { return project::pages; },
    []() { return project_shaders<project::App>(); },
    [](int w, int h, Insets edges, float scale) { return project::viewport(w, h, edges, scale); },
    [](void* p, Viewport v, bool measure) { return host::render(game(p).app, v, measure); },
    [](void* p, bool interrupted) { host::presented(game(p).app, interrupted); },
    [](void* p, Event event) { return game(p).input(event); },
    [](void* p, Shortcut k) { return game(p).shortcut(k); },
    [](void* p, char letter) { return game(p).accelerator(letter); },
    [](void* p) { return game(p).animating(); },
    [](void* p, uint32_t ms) { game(p).advance(ms); },
    [](void* p, reload::State& state) { return reload::save(game(p).app, state); },
    [](void* p, const reload::State& state) { return reload::restore(game(p).app, state); },
    [](void* p, std::string_view key) {
        auto& app = game(p).app;
        const auto tap = agent::tap(app.ui, key);
        if (tap.status != agent::Status::activated) {
            return false;
        }
        app.intent(tap.action.target);
        return true;
    },
    [](void* p, float scale) {
        static project::Snapshot snapshot;
        return snapshot.read(game(p).app, scale);
    },
};
} // namespace
#ifdef _WIN32
#define RIFT_EXPORT __declspec(dllexport)
#else
#define RIFT_EXPORT __attribute__((visibility("default")))
#endif
extern "C" RIFT_EXPORT const rift::live::Api* rift_entry() {
    return &table;
}
