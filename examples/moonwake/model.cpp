#include "project.hpp"
#include <algorithm>
#include <charconv>

namespace project {
using namespace rift;
namespace {
bool number(std::string_view text, uint32_t n) {
    uint32_t value = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end && value == n;
}
} // namespace

void App::advance(uint32_t ms) {
    if (!model.paused) {
        model.ms = (model.ms + ms % cycle_ms) % cycle_ms;
        model.age += std::min(ms, spent_ms - model.age);
    }
}

void App::cast(Point aim) {
    model.compare = false;
    if (!model.light && !model.water) {
        model.light = model.water = true;
    }
    model.x = uint32_t(std::clamp(aim.x, 0.f, 1.f) * 10000 + .5f);
    model.y = uint32_t(std::clamp(aim.y, 0.f, 1.f) * 10000 + .5f);
    model.age = 0;
    ++model.casts;
}

void App::intent(Name name) {
    const auto id = name.view();
    if (id == "cast") {
        // Controller and scripted casts visit the pool, the companion and the lamp.
        constexpr Point marks[]{{.43f, .62f}, {.74f, .49f}, {.26f, .46f}, {.56f, .69f}};
        cast(marks[model.casts % std::size(marks)]);
    } else if (id == "lighting") {
        model.light = model.compare || !model.light;
        model.compare = false;
    } else if (id == "water") {
        model.water = model.compare || !model.water;
        model.compare = false;
    } else if (id == "aura") {
        model.aura = model.compare ? 0u : (model.aura + 1) % std::size(effects);
        model.compare = false;
    } else if (id == "companion") {
        model.companion = (model.companion + 1) % std::size(companions);
    } else if (id == "pause") {
        model.paused = !model.paused;
    } else if (id == "compare") {
        model.compare = !model.compare;
    } else if (id == "reset") {
        model = {};
    } else if (id == "hud") {
        model.hidden = !model.hidden;
    }
}

bool App::intercept(Event e) {
    // A drag has no lasting effect until Ui accepts its release. Loss of
    // capture (including resize, focus loss and failed frames) drops the preview.
    const auto view = ui.view();
    if (e.kind == EventKind::down && !ui.pointer_active()) {
        const auto* hit = view.hit(e.position);
        if (!hit || hit->name.view() != "cast") {
            return false;
        }
        pointer = e.pointer;
        device = e.touch_device;
    } else if ((e.kind != EventKind::move && e.kind != EventKind::up) ||
               ui.captured().view() != "cast" || e.pointer != pointer || e.touch_device != device) {
        return false;
    }
    const auto result = ui.dispatch(e);
    if (valid(e.position)) {
        preview = {std::clamp(e.position.x / view.bounds.w, 0.f, 1.f),
                   std::clamp(e.position.y / view.bounds.h, 0.f, 1.f)};
        if (result.target.view() == "cast") {
            cast(preview);
        }
    }
    return true;
}

bool App::activate(std::string_view id) {
    if (ui.pointer_active() || !ui.focus(id, FocusMode::quiet)) {
        return false;
    }
    const auto action = ui.dispatch({EventKind::accept});
    if (action) {
        intent(action.target);
        ui.focus(id, FocusMode::quiet);
    }
    return bool(action);
}
bool App::shortcut(Shortcut key) {
    constexpr const char* ids[]{"lighting", "water", "aura", "companion"};
    if (key >= Shortcut::slot1 && key <= Shortcut::slot4) {
        return activate(ids[size_t(key) - size_t(Shortcut::slot1)]);
    }
    return key == Shortcut::back ? activate(model.hidden ? "hud" : "reset")
                                 : key == Shortcut::menu && activate("hud");
}
bool App::accelerator(char key) {
    switch (key) {
    case 'P':
        return activate("pause");
    case 'C':
        return activate("compare");
    case 'R':
        return activate("reset");
    case 'H':
        return activate("hud");
    case 'F':
        return activate("cast");
    default:
        return false;
    }
}

bool App::expect(std::string_view key, std::string_view value) const {
    return (key == "companion" && value == companions[model.companion]) ||
           (key == "aura" && value == effects[model.aura]) ||
           (key == "lighting" && value == (model.light ? "on" : "off")) ||
           (key == "water" && value == (model.water ? "on" : "off")) ||
           (key == "casts" && number(value, model.casts)) || (key == "time" && number(value, model.ms));
}
void App::save(reload::Writer& out) const {
    const auto& m = model;
    for (uint32_t word : {m.ms, m.age, m.casts, m.companion, m.aura, m.x, m.y}) {
        out.write(word);
    }
    for (bool b : {m.light, m.water, m.paused, m.compare, m.hidden}) {
        out.write(b);
    }
}
bool App::restore(reload::Reader& in) {
    Model next{
        in.read(cycle_ms - 1), in.read(spent_ms), in.read(),        in.read(2),       in.read(3),
        in.read(10000),        in.read(10000),    bool(in.read(1)), bool(in.read(1)), bool(in.read(1)),
        bool(in.read(1)),      bool(in.read(1))};
    if (!in.done()) {
        return false;
    }
    model = next;
    return true;
}
} // namespace project
