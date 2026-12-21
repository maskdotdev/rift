#include "project.hpp"
#include <algorithm>
#include <charconv>

namespace project {
using namespace rift;
void App::advance(uint32_t ms) {
    if (!model.paused) {
        model.ms = (model.ms + ms % cycle_ms) % cycle_ms;
        model.effect_ms = (model.effect_ms + ms % cycle_ms) % cycle_ms;
        model.age += std::min(ms, fx::Ripple::duration_ms - model.age);
    }
}
void App::cast(Point aim) {
    if (!model.water && !model.lights) {
        model.water = model.lights = true;
    }
    model.x = uint32_t(std::clamp(aim.x, 0.f, 1.f) * 10000 + .5f);
    model.y = uint32_t(std::clamp(aim.y, 0.f, 1.f) * 10000 + .5f);
    model.age = 0;
    ++model.casts;
    model.original = false;
}
void App::intent(Name target) {
    const auto id = target.view();
    auto& m = model;
    if (id == "pause") {
        m.paused = !m.paused;
    } else if (id == "compare") {
        m.original = !m.original;
    } else if (id == "previous" || id == "next") {
        const uint32_t n = std::size(subjects);
        m.subject = (m.subject + (id == "next" ? 1 : n - 1)) % n;
    } else if (id == "cast") {
        constexpr Point points[]{{.62f, .78f}, {.32f, .72f}, {.5f, .54f}};
        cast(points[m.casts % std::size(points)]);
    } else if (id == "lights" || id == "water") {
        bool& enabled = id == "lights" ? m.lights : m.water;
        enabled = m.original || !enabled;
        m.original = false;
    } else {
        for (uint32_t i = 0; i < std::size(effects); ++i) {
            if (id == effects[i].id) {
                m.effect = Effect(i);
                m.effect_ms = 0;
                m.original = false;
                return;
            }
        }
        for (uint32_t i = 0; i < std::size(colors); ++i) {
            if (id == colors[i].id) {
                m.color = i;
                m.original = false;
                return;
            }
        }
    }
}

bool App::intercept(Event e) {
    // Only a released, accepted contact commits a light. Drawing consults the
    // preview solely while Ui owns the contact, so input loss drops it.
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
    const auto* field = view.find("cast");
    const auto action = ui.dispatch(e);
    if (field && valid(e.position)) {
        const Rect r = field->bounds;
        preview = {std::clamp((e.position.x - r.x) / r.w, 0.f, 1.f),
                   std::clamp((e.position.y - r.y) / r.h, 0.f, 1.f)};
        if (action.target.view() == "cast") {
            cast(preview);
        }
    }
    return true;
}
bool App::activate(std::string_view id) {
    if (ui.pointer_active() || !ui.focus(id, FocusMode::quiet)) {
        return false;
    }
    const auto a = ui.dispatch({EventKind::accept});
    if (a) {
        intent(a.target);
    }
    return bool(a);
}
bool App::shortcut(Shortcut key) {
    if (key >= Shortcut::slot1 && key <= Shortcut::slot6) {
        return activate(effects[size_t(key) - size_t(Shortcut::slot1)].id);
    }
    return key == Shortcut::back && model.original && activate("compare");
}
bool App::accelerator(char c) {
    switch (c) {
    case 'A':
        return activate("previous");
    case 'D':
        return activate("next");
    case 'F':
        return activate("cast");
    case 'C':
        return activate("compare");
    case 'P':
        return activate("pause");
    case 'L':
        return activate("lights");
    case 'W':
        return activate("water");
    case 'T':
        return activate(colors[(model.color + 1) % std::size(colors)].id);
    default:
        return false;
    }
}
bool App::expect(std::string_view key, std::string_view value) const {
    const auto& m = model;
    if (key == "effect") {
        return effects[size_t(m.effect)].id == value;
    }
    if (key == "subject") {
        return subjects[m.subject].id == value;
    }
    if (key == "color") {
        return colors[m.color].id == value;
    }
    if (key == "water" || key == "lights") {
        return value == ((key == "water" ? m.water : m.lights) ? "on" : "off");
    }
    if (key != "time" && key != "casts") {
        return false;
    }
    uint32_t n = 0;
    const auto end = value.data() + value.size();
    const auto r = std::from_chars(value.data(), end, n);
    return r.ec == std::errc{} && r.ptr == end && n == (key == "time" ? m.ms : m.casts);
}
void App::save(reload::Writer& out) const {
    const auto& m = model;
    for (uint32_t v :
         {uint32_t(m.effect), m.subject, m.color, m.ms, m.age, m.casts, m.x, m.y, m.effect_ms}) {
        out.write(v);
    }
    for (bool v : {m.lights, m.water, m.original, m.paused}) {
        out.write(v);
    }
}
bool App::restore(reload::Reader& in) {
    Model next{Effect(in.read(std::size(effects) - 1)),
               in.read(std::size(subjects) - 1),
               in.read(std::size(colors) - 1),
               in.read(cycle_ms - 1),
               in.read(fx::Ripple::duration_ms),
               in.read(),
               in.read(10000),
               in.read(10000),
               in.read(cycle_ms - 1),
               bool(in.read(1)),
               bool(in.read(1)),
               bool(in.read(1)),
               bool(in.read(1))};
    if (!in.done()) {
        return false;
    }
    model = next;
    return true;
}
} // namespace project
