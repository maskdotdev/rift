#include "project.hpp"
#include <rift/shortcuts.hpp>

namespace project {
using namespace rift;
Point Walk::at() const {
    const auto u = float(position) / duration;
    return {256 + 180 * u, 198 + 10 * u - 76 * u * (1 - u)};
}
void App::advance(uint32_t ms) {
    if (scene.paused || !ms) {
        return;
    }
    auto& walk = scene.walk;
    auto move = [&](uint32_t dt) {
        if (!walk.moving) {
            return;
        }
        const auto delta = std::min(dt, walk.right ? Walk::duration - walk.position : walk.position);
        if (walk.right) {
            walk.position += delta;
        } else {
            walk.position -= delta;
        }
        if (walk.position == 0 || walk.position == Walk::duration) {
            walk.moving = false;
        }
    };
    // A scripted jump or a resumed host only needs the most recent wake.
    const uint64_t end = scene.time + ms;
    if (ms > 1400) {
        move(ms - 1400);
        scene.time = end - 1400;
        wake.clear();
    }
    if (scene.water && !scene.reduced && !pressure.low() && walk.moving) {
        uint64_t next = scene.time - scene.time % 100 + 100;
        for (int i = 0; i < 14 && next <= end && walk.moving; i++, next += 100) {
            move(uint32_t(next - scene.time));
            scene.time = next;
            wake.track(next, walk.at(), scene.wet());
        }
    }
    move(uint32_t(end - scene.time));
    scene.time = end;
    if (!scene.wet()) {
        wake.clear();
    }
}
void App::intent(Name target) {
    auto key = target.view();
    if (key == "look.day" || key == "look.night") {
        scene.night = key == "look.night";
    } else if (key == "look.shade") {
        auto& enabled = scene.night ? scene.night_shade : scene.day_shade;
        enabled = !enabled;
    } else if (key == "look.water") {
        scene.water = !scene.water;
        wake.clear();
        pressure.reset();
    } else if (key == "look.detail") {
        scene.reduced = !scene.reduced;
        wake.clear();
    } else if (key == "walk.cross") {
        auto& w = scene.walk;
        w.right = w.position == 0 || (w.position != Walk::duration && !w.right);
        w.moving = true;
        scene.paused = false;
    } else if (key == "view.pause") {
        scene.paused = !scene.paused;
    } else if (key == "view.hide") {
        scene.hidden = !scene.hidden;
    }
}
bool App::shortcut(Shortcut key) {
    return route_shortcut(*this, key,
                          {"view.hide",
                           "view.hide",
                           {"look.day", "look.night", "look.shade", "look.water", "look.detail",
                            "walk.cross", "view.pause", "view.hide"}});
}
bool App::expect(std::string_view key, std::string_view value) const {
    const auto is = [&](bool b) { return value == (b ? "1" : "0"); };
    if (key == "wet") {
        return is(scene.wet());
    }
    if (key == "waking") {
        return is(wake.active(scene.time));
    }
    if (key == "unlit") {
        return is(!scene.shaded());
    }
    if (key == "surface") {
        return is(stats.quads > 0);
    }
    return false;
}
void App::save(reload::Writer& out) const {
    out.write(scene.walk.position);
    for (bool b : {scene.walk.moving, scene.walk.right, scene.night, scene.day_shade, scene.night_shade,
                   scene.water, scene.reduced, scene.paused, scene.hidden}) {
        out.write(b);
    }
    out.write(uint32_t(scene.time));
    out.write(uint32_t(scene.time >> 32));
}
bool App::restore(reload::Reader& in) {
    Model a;
    a.walk.position = in.read(Walk::duration);
    for (bool* b : {&a.walk.moving, &a.walk.right, &a.night, &a.day_shade, &a.night_shade, &a.water,
                    &a.reduced, &a.paused, &a.hidden}) {
        *b = bool(in.read(1));
    }
    const auto low = in.read();
    a.time = uint64_t(low) + (uint64_t(in.read()) << 32);
    if (!in.done() || (!a.walk.moving && a.walk.position && a.walk.position < Walk::duration) ||
        (a.walk.moving && a.walk.position == (a.walk.right ? Walk::duration : 0))) {
        return false;
    }
    scene = a;
    wake.clear();
    return true;
}
} // namespace project
