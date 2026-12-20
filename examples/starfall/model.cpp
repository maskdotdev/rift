#include "project.hpp"
#include <charconv>
namespace project {
using namespace rift;
const char* Model::phase_name() const {
    switch (lib::phase(cue())) {
    case fx::Phase::gather:
        return "gather";
    case fx::Phase::impact:
        return "impact";
    case fx::Phase::decay:
        return "decay";
    case fx::Phase::sustain:
        return "sustain";
    default:
        return "rest";
    }
}
namespace {
void advance_scene(Model& m, uint64_t game_ms) {
    const uint32_t start = cycle(m.entry());
    m.wind = uint32_t((m.wind + game_ms) % sky_ms);
    if (!m.tour) {
        m.time_ms = uint32_t((m.time_ms + game_ms) % start);
        return;
    }
    // Whole tours and long interruptions cost at most one catalog walk.
    m.time_ms += uint32_t(game_ms % tour_ms);
    for (size_t i = 0; i < std::size(moves) && m.time_ms >= cycle(m.entry()); ++i) {
        m.time_ms -= cycle(m.entry());
        m.selected = (m.selected + 1) % std::size(moves);
    }
}
} // namespace
void App::advance(uint32_t ms) {
    auto& m = model;
    if (m.paused) {
        return;
    }
    // Retain the fractional millisecond so different host frame rates agree.
    const auto scale = m.slow ? 4u : 1u;
    const auto elapsed = uint64_t(ms) + m.fraction;
    m.fraction = uint32_t(elapsed % scale);
    advance_scene(m, elapsed / scale);
}
void App::record_present(uint64_t ns, bool interrupted) {
    if (interrupted || model.paused || ns < rate.last) {
        rate = {};
    }
    if (model.paused) {
        return;
    }
    if (!rate.started) {
        rate = {ns, ns, 0, 0, true};
        return;
    }
    rate.last = ns;
    ++rate.intervals;
    const auto elapsed = ns - rate.start;
    if (elapsed >= 500'000'000) {
        rate.value = uint32_t(std::min(999., double(rate.intervals) * 1e9 / double(elapsed) + .5));
        rate.start = ns;
        rate.intervals = 0;
    }
}
void App::intent(Name target) {
    const auto id = target.view();
    auto& m = model;
    if (id == "stage.replay") {
        m.time_ms = 0;
        m.fraction = 0;
        m.paused = false;
    } else if (id == "time.pause") {
        m.paused = !m.paused;
        rate = {};
    } else if (id == "time.step") {
        m.paused = true;
        advance_scene(m, 16);
        rate = {};
    } else if (id == "time.peak") {
        m.paused = true;
        m.time_ms = moves[m.selected].peak;
        m.fraction = 0;
        rate = {};
    } else if (id == "time.slow") {
        m.slow = !m.slow;
        m.fraction = 0;
    } else if (id == "view.toggle") {
        m.cinema = !m.cinema;
    } else if (id == "view.mirror") {
        m.mirror = !m.mirror;
    } else if (id == "tour.toggle") {
        m.tour = !m.tour;
    } else if (id == "palette.next") {
        m.palette = (m.palette + 1) % std::size(palette_names);
    } else if (id == "surface.next") {
        m.surface = (m.surface + 1) % std::size(surfaces);
    } else if (id == "intensity.next") {
        m.intensity = (m.intensity + 1) % std::size(intensities);
    } else if (id == "load.next") {
        m.load = (m.load + 1) % std::size(loads);
        rate = {};
    } else {
        for (const auto& tab : tabs) {
            if (id == tab.id) {
                m.selected = uint32_t(tab.first);
                m.time_ms = m.paused ? moves[m.selected].peak : 0;
                m.fraction = 0;
                m.tour = false;
                return;
            }
        }
        for (uint32_t i = 0; i < std::size(moves); ++i) {
            if (id == moves[i].id) {
                m.selected = i;
                m.tour = false;
                m.time_ms = m.paused ? moves[i].peak : 0;
                m.fraction = 0;
                return;
            }
        }
    }
}
bool App::shortcut(Shortcut key) {
    std::string_view id;
    if (key >= Shortcut::slot1 && key <= Shortcut::slot9) {
        const auto n = unsigned(key) - unsigned(Shortcut::slot1);
        if (n >= model.tab().count) {
            return false;
        }
        id = moves[uint32_t(model.tab().first) + n].id;
    } else if (key == Shortcut::slot0) {
        id = "time.pause";
    } else if (key == Shortcut::menu || key == Shortcut::back) {
        id = "view.toggle";
    } else {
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
    return (key == "surface" && n == model.surface) ||
           (key == "intensity" && n == intensities[model.intensity]) ||
           (key == "palette" && n == model.palette) || (key == "time" && n == model.time_ms) ||
           (key == "load" && n == loads[model.load]) || (key == "dropped" && n == counts.dropped) ||
           (key == "cinema" && n == model.cinema);
}
void App::save(reload::Writer& out) const {
    out.write(model.selected);
    out.write(model.time_ms);
    out.write(model.wind);
    out.write(model.load);
    out.write(model.fraction);
    out.write(model.paused);
    out.write(model.tour);
    out.write(model.slow);
    out.write(model.mirror);
    out.write(model.cinema);
    out.write(model.palette);
    out.write(model.surface);
    out.write(model.intensity);
}
bool App::restore(reload::Reader& in) {
    Model next;
    next.selected = in.read(std::size(moves) - 1);
    next.time_ms = in.read(tour_ms - 1);
    next.wind = in.read(sky_ms - 1);
    next.load = in.read(std::size(loads) - 1);
    next.fraction = in.read(3);
    next.paused = in.read(1) != 0;
    next.tour = in.read(1) != 0;
    next.slow = in.read(1) != 0;
    next.mirror = in.read(1) != 0;
    next.cinema = in.read(1) != 0;
    next.palette = in.read(std::size(palette_names) - 1);
    next.surface = in.read(std::size(surfaces) - 1);
    next.intensity = in.read(std::size(intensities) - 1);
    if (!in.done() || next.time_ms >= cycle(next.entry()) || (!next.slow && next.fraction)) {
        return false;
    }
    model = next;
    rate = {};
    return true;
}
} // namespace project
