#include "project.hpp"
#include <algorithm>
#include <cassert>
#include <charconv>

namespace project {
using namespace rift;

void History::add(uint64_t ns) {
    if (count_ == capacity) {
        const auto old = std::lower_bound(sorted_.begin(), sorted_.end(), samples_[next_]);
        assert(old != sorted_.end() && *old == samples_[next_]);
        std::move(old + 1, sorted_.end(), old);
        --count_;
    }
    const auto end = sorted_.begin() + std::ptrdiff_t(count_);
    auto place = std::lower_bound(sorted_.begin(), end, ns);
    std::move_backward(place, end, end + 1);
    *place = ns;
    ++count_;
    samples_[next_] = ns;
    next_ = (next_ + 1) % capacity;
}

namespace {
bool number(std::string_view value, uint32_t& n) {
    if (value.empty()) {
        return false;
    }
    const auto end = value.data() + value.size();
    auto parsed = std::from_chars(value.data(), end, n);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}
} // namespace

bool App::expect(std::string_view key, std::string_view value) const {
    uint32_t n = 0;
    if (!number(value, n)) {
        return false;
    }
    return (key == "time" && n == model.time_ms) || (key == "workload" && n == model.workload());
}

void App::advance(uint32_t ms) {
    if (model.mode == Mode::vault) {
        if (ui.pointer_active()) {
            return;
        }
        if (ui.navigation() && ui.focused().view().starts_with("slot.")) {
            model.paused = true;
        }
    }
    if (!model.paused) {
        model.time_ms = (model.time_ms + ms % cycle_ms) % cycle_ms;
        model.selected = 0;
    }
}

void App::intent(Name name) {
    const auto id = name.view();
    if (id == "motion.pause") {
        model.paused = !model.paused;
        if (!model.paused) {
            model.selected = 0;
        }
        return;
    }
    if (id == "motion.step" && model.paused) {
        model.time_ms = (model.time_ms + 16) % cycle_ms;
        model.selected = 0;
        return;
    }
    for (uint32_t i = 0; i < std::size(experiments); ++i) {
        if (id == experiments[i].id && i != uint32_t(model.mode)) {
            model.mode = Mode(i);
            model.time_ms = model.selected = model.anchor = 0;
            history.clear();
            return;
        }
    }
    for (uint32_t i = 0; i < std::size(presets); ++i) {
        if (id == presets[i] && i != model.level()) {
            model.loads[size_t(model.mode)] = i;
            model.selected = 0;
            history.clear();
            return;
        }
    }
    if (model.mode != Mode::vault) {
        return;
    }
    for (uint32_t i = 0; i < std::size(jumps); ++i) {
        if (id == jumps[i]) {
            model.anchor = i * (scroll_units / 2);
            model.time_ms = model.selected = 0;
            model.paused = true;
            return;
        }
    }
    uint32_t slot = 0;
    if (id.starts_with("slot.") && number(id.substr(5), slot) && slot > 0 && slot <= model.workload() &&
        ui.view().find(id)) {
        model.selected = slot;
        model.paused = true;
    }
}

bool App::intercept(Event event) {
    if (model.mode != Mode::vault || !published_grid.usable()) {
        return false;
    }
    auto next = published_grid;
    uint32_t reveal = 0;
    if (!ui.scroll(next, event)) {
        const auto focused = ui.focused();
        const auto id = focused.view();
        uint32_t slot = 0;
        if (ui.pointer_active() || !id.starts_with("slot.") || !number(id.substr(5), slot) || !slot ||
            slot > next.count) {
            return false;
        }
        if (event.kind == EventKind::above && slot > next.columns) {
            reveal = slot - next.columns;
        } else if (event.kind == EventKind::below && slot + next.columns <= next.count) {
            reveal = slot + next.columns;
        } else {
            return false;
        }
        if (!next.reveal(reveal - 1)) {
            return false;
        }
    }
    // An offset fraction survives reflow, including portrait/landscape and
    // hot reload. The full interval fits in one word at subpixel precision.
    const double maximum = next.max_offset();
    model.anchor = maximum > 0 ? uint32_t(std::round(next.offset / maximum * scroll_units)) : 0;
    model.time_ms = model.selected = 0;
    model.paused = true;
    focus_slot = reveal;
    return true;
}

bool App::shortcut(Shortcut key) {
    std::string_view id;
    switch (key) {
    case Shortcut::slot1:
    case Shortcut::slot2:
    case Shortcut::slot3:
        id = experiments[unsigned(key) - unsigned(Shortcut::slot1)].id;
        break;
    case Shortcut::slot4:
        id = "motion.pause";
        break;
    case Shortcut::slot5:
        id = "motion.step";
        break;
    default:
        return false;
    }
    const auto view = ui.view();
    const auto* control = view.find(id);
    if (!control || !view.actionable(*control) || ui.pointer_active() || ui.error() != Error::ok) {
        return false;
    }
    (void)ui.focus(id);
    const auto action = ui.dispatch({EventKind::accept});
    if (action) {
        intent(action.target);
    }
    return bool(action);
}

void App::save(reload::Writer& out) const {
    out.write(uint32_t(model.mode));
    for (auto load : model.loads) {
        out.write(load);
    }
    out.write(model.time_ms);
    out.write(model.paused);
    out.write(model.anchor);
    out.write(model.selected);
}

bool App::restore(reload::Reader& in) {
    Model next;
    next.mode = Mode(in.read(2));
    for (auto& load : next.loads) {
        load = in.read(2);
    }
    next.time_ms = in.read(cycle_ms - 1);
    next.paused = in.read(1) != 0;
    next.anchor = in.read(scroll_units);
    next.selected = in.read(next.workload());
    if (!in.done() || (next.mode != Mode::vault && (next.anchor || next.selected)) ||
        (next.selected && !next.paused)) {
        return false;
    }
    model = next;
    history.clear();
    return true;
}
} // namespace project
