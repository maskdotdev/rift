#include "project.hpp"
#include <algorithm>
#include <cassert>
#include <charconv>

namespace project {
using namespace rift;

void FrameRate::add(uint64_t now_ns) {
    if (!started_ || now_ns < last_) {
        clear();
        started_ = true;
        first_ = last_ = now_ns;
        return;
    }
    last_ = now_ns;
    ++intervals_;
    const auto elapsed = now_ns - first_;
    if (elapsed >= 500'000'000) {
        rate_ = double(intervals_) * 1e9 / double(elapsed);
        first_ = now_ns;
        intervals_ = 0;
    }
}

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
void step(Model& m, uint32_t ms) {
    m.time_ms = (m.time_ms + ms % cycle_ms) % cycle_ms;
    m.selected = 0;
    if (m.alternate()) {
        m.blend_ms += std::min(ms, transition_ms - m.blend_ms);
    } else {
        m.blend_ms -= std::min(ms, m.blend_ms);
    }
}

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
        step(model, ms);
    }
}

void App::intent(Name name) {
    const auto id = name.view();
    if (id == "motion.pause") {
        model.paused = !model.paused;
        rate.clear();
        if (!model.paused) {
            model.selected = 0;
        }
        return;
    }
    if (id == "motion.step" && model.paused) {
        step(model, 16);
        return;
    }
    for (uint32_t i = 0; i < std::size(experiments); ++i) {
        if (id == experiments[i].id && i != uint32_t(model.mode)) {
            model.mode = Mode(i);
            model.time_ms = model.selected = model.anchor = 0;
            model.blend_ms = model.alternate() ? transition_ms : 0;
            reset_timing();
            return;
        }
    }
    for (uint32_t i = 0; i < std::size(presets); ++i) {
        if (id == presets[i] && i != model.level()) {
            model.loads[size_t(model.mode)] = i;
            model.selected = 0;
            reset_timing();
            return;
        }
    }
    const auto& styles = model.experiment().styles;
    if (styles[0].id) {
        for (size_t i = 0; i < styles.size(); ++i) {
            if (id == styles[i].id && model.alternate() != bool(i)) {
                model.styles[size_t(model.mode) - size_t(Mode::pond)] = bool(i);
                if (model.paused) {
                    model.blend_ms = i ? transition_ms : 0;
                }
                reset_timing();
                return;
            }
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
    if (key == Shortcut::slot4) {
        id = "motion.pause";
    } else if (key == Shortcut::slot5) {
        id = "motion.step";
    } else {
        for (const auto& experiment : experiments) {
            if (key == experiment.key) {
                id = experiment.id;
                break;
            }
        }
        if (id.empty()) {
            return false;
        }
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
    for (bool style : model.styles) {
        out.write(style);
    }
    out.write(model.blend_ms);
}

bool App::restore(reload::Reader& in) {
    return read_model(in, false);
}

bool App::migrate(uint32_t schema, reload::Reader& in) {
    return schema == 2 && read_model(in, true);
}

bool App::read_model(reload::Reader& in, bool legacy) {
    Model next;
    const auto count = legacy ? size_t(Mode::pond) : std::size(experiments);
    next.mode = Mode(in.read(uint32_t(count - 1)));
    for (size_t i = 0; i < count; ++i) {
        next.loads[i] = in.read(2);
    }
    next.time_ms = in.read(cycle_ms - 1);
    next.paused = in.read(1) != 0;
    next.anchor = in.read(scroll_units);
    next.selected = in.read(next.workload());
    if (!legacy) {
        for (auto& style : next.styles) {
            style = in.read(1) != 0;
        }
        next.blend_ms = in.read(transition_ms);
    }
    if (!in.done() || (next.mode != Mode::vault && (next.anchor || next.selected)) ||
        (next.selected && !next.paused) || (next.mode < Mode::pond && next.blend_ms)) {
        return false;
    }
    model = next;
    reset_timing();
    return true;
}
} // namespace project
