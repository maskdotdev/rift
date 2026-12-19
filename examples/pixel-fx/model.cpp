#include "project.hpp"

#include <charconv>

namespace project {
using namespace rift;

const char* Model::phase_name() const {
    switch (fx::phase(kind(), time_ms)) {
    case fx::Phase::gather:
        return "gather";
    case fx::Phase::impact:
        return "impact";
    case fx::Phase::decay:
        return "decay";
    default:
        return "rest";
    }
}
void App::advance(uint32_t ms) {
    if (!model.paused) {
        model.time_ms = (model.time_ms + ms % cycle_ms) % cycle_ms;
    }
}
void App::intent(Name name) {
    const auto id = name.view();
    if (id == "time.pause") {
        model.paused = !model.paused;
    } else if (id == "time.step") {
        model.paused = true;
        model.time_ms = (model.time_ms + 16) % cycle_ms;
    } else if (id == "jump.gather" || id == "jump.impact" || id == "jump.decay") {
        const auto t = fx::timing(model.kind());
        model.paused = true;
        model.time_ms = id == "jump.gather" ? 0 : id == "jump.impact" ? t.impact_ms : t.decay_ms;
    } else if (id == "altar.cast") {
        model.time_ms = 0;
    } else if (id == "palette.next") {
        model.palette = (model.palette + 1) % std::size(palettes);
    } else if (id == "seed.next") {
        model.seed = (model.seed + 1) % 1000;
    } else if (id == "load.next") {
        model.load = (model.load + 1) % std::size(loads);
    } else if (id == "view.toggle") {
        model.cinema = !model.cinema;
    } else {
        for (uint32_t i = 0; i < std::size(spells); ++i) {
            if (id == spells[i].id) {
                model.spell = i;
                model.time_ms = 0;
                return;
            }
        }
    }
}
bool App::shortcut(Shortcut key) {
    std::string_view id;
    switch (key) {
    case Shortcut::slot1:
    case Shortcut::slot2:
    case Shortcut::slot3:
        id = spells[unsigned(key) - unsigned(Shortcut::slot1)].id;
        break;
    case Shortcut::slot4:
        id = "time.pause";
        break;
    case Shortcut::slot5:
        id = "time.step";
        break;
    case Shortcut::menu:
    case Shortcut::back:
        id = "view.toggle";
        break;
    default:
        return false;
    }
    const auto view = ui.view();
    const auto* control = view.find(id);
    if (!control || !view.actionable(*control) || ui.pointer_active() || ui.error() != Error::ok ||
        !ui.focus(id)) {
        return false;
    }
    const auto action = ui.dispatch({EventKind::accept});
    if (action) {
        intent(action.target);
    }
    return bool(action);
}

bool App::expect(std::string_view key, std::string_view value) const {
    if (key == "phase") {
        return value == model.phase_name();
    }
    uint32_t n = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, n);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return false;
    }
    return (key == "time" && n == model.time_ms) || (key == "seed" && n == model.seed) ||
           (key == "load" && n == loads[model.load]) || (key == "palette" && n == model.palette) ||
           (key == "dropped" && n == counts.dropped) || (key == "cinema" && n == model.cinema);
}
void App::save(reload::Writer& out) const {
    out.write(model.spell);
    out.write(model.time_ms);
    out.write(model.seed);
    out.write(model.palette);
    out.write(model.load);
    out.write(model.paused);
    out.write(model.cinema);
}
bool App::restore(reload::Reader& in) {
    Model next;
    next.spell = in.read(std::size(spells) - 1);
    next.time_ms = in.read(cycle_ms - 1);
    next.seed = in.read(999);
    next.palette = in.read(std::size(palettes) - 1);
    next.load = in.read(std::size(loads) - 1);
    next.paused = in.read(1) != 0;
    next.cinema = in.read(1) != 0;
    if (!in.done()) {
        return false;
    }
    model = next;
    return true;
}
} // namespace project
