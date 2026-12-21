#pragma once
#include "../render.hpp"
#include "project.hpp"
#include <rift/client.hpp>

namespace rift::sdl {
// The production build resolves these calls statically. The developer build
// supplies the same operations from a replaceable game module.
struct Game {
    Client<project::App> client;
    Ui& ui() { return client.app.ui; }
    std::span<const TexturePage> pages() const { return project::pages; }
    std::span<const FragmentShader> shaders() const { return project_shaders<project::App>(); }
    Viewport viewport(int width, int height, Insets insets, float density) {
        return project::viewport(width, height, insets, density);
    }
    Error render(Viewport v, bool measure = false) { return host::render(client.app, v, measure); }
    void presented(bool interrupted) { host::presented(client.app, interrupted); }
    bool input(Event e) { return client.input(e); }
    bool shortcut(Shortcut key) { return client.shortcut(key); }
    bool accelerator(char letter) { return client.accelerator(letter); }
    bool animating() const { return client.animating(); }
    void advance(uint32_t ms) { client.advance(ms); }
};
} // namespace rift::sdl
