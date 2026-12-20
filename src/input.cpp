#include <rift/input.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace rift {

bool Stick::sample(int16_t x, int16_t y, uint64_t now_ms, Event& out) {
    constexpr int engage = 18000, release = 11000, bias = 3000;
    constexpr uint64_t delay_ms = 330, interval_ms = 95;
    const int ax = std::abs(int(x)), ay = std::abs(int(y));
    if (std::max(ax, ay) <= release) {
        reset();
        armed_ = true;
        return false;
    }
    if (!armed_ || now_ms < last_ms_) {
        reset();
        return false;
    }
    // Favor the held axis near a diagonal to prevent alternating directions.
    const bool was_side = direction_ == EventKind::left || direction_ == EventKind::right;
    const bool side = ax + (held() && was_side ? bias : 0) >= ay + (held() && !was_side ? bias : 0);
    const auto next = side ? (x < 0 ? EventKind::left : EventKind::right)
                           : (y < 0 ? EventKind::above : EventKind::below);
    const int magnitude = side ? ax : ay;
    if (next != direction_) {
        if (magnitude < engage) {
            direction_ = EventKind::cancel;
            return false;
        }
        direction_ = next;
        repeating_ = false;
    } else {
        if (magnitude <= release) {
            direction_ = EventKind::cancel;
            return false;
        }
        if (now_ms - last_ms_ < (repeating_ ? interval_ms : delay_ms)) {
            return false;
        }
        repeating_ = true;
    }
    // Skip missed repeats after a long frame. Only emit one move per sample.
    last_ms_ = now_ms;
    out = {direction_};
    return true;
}

const Control* View::find(std::string_view key) const {
    const size_t len = key.size();
    if (len == 0 || len > name_limit) {
        return nullptr;
    }
    const char first = key[0];
    for (const Control& c : controls) {
        if (c.name.data[0] == first && c.name.data[len] == '\0' &&
            std::memcmp(c.name.data.data(), key.data(), len) == 0) {
            return &c;
        }
    }
    return nullptr;
}

const Control* View::hit(Point p) const {
    for (auto it = controls.rbegin(); it != controls.rend(); ++it) {
        // Disabled controls still occlude controls beneath them.
        if (it->bounds.contains(p)) {
            return it->enabled ? &*it : nullptr;
        }
    }
    return nullptr;
}

void Ui::cancel() {
    capture_ = hover_ = {};
    drag_area_ = {};
    has_pointer_ = false;
    pointer_active_ = false;
}
void Ui::reconcile() {
    const View v = view();
    const Bank& b = banks_[front_];
    const auto find_published = [&](const Name& target) -> const Control* {
        if (!target || b.control_count == 0) {
            return nullptr;
        }
        const auto key = target.view();
        uint32_t hash = 2166136261u;
        for (char ch : key) {
            hash = (hash ^ uint8_t(ch)) * 16777619u;
        }
        constexpr size_t mask = name_table_size - 1;
        size_t slot = hash & mask;
        for (size_t probe = 0; probe <= b.control_count; ++probe) {
            const uint16_t entry = names_[slot];
            if (entry == 0) {
                return nullptr;
            }
            const Control& c = b.controls[entry - 1];
            if (c.name == target) {
                return &c;
            }
            slot = (slot + 1) & mask;
        }
        return nullptr;
    };
    if (capture_) {
        const Control* c = find_published(capture_);
        // Replaying an up after a modal closes must not activate a stale down.
        if (!c || v.hit(press_position_) != c) {
            cancel();
        }
    }
    if (has_pointer_) {
        const Control* h = v.hit(pointer_position_);
        hover_ = h ? h->name : Name{};
    }
    if (focus_) {
        const Control* prior = find_published(focus_);
        if (prior && v.actionable(*prior)) {
            return;
        }
        focus_ = {};
    }
    for (const Control& c : v.controls) {
        if (v.actionable(c)) {
            focus_ = c.name;
            break;
        }
    }
}
bool Ui::focus(std::string_view key, FocusMode mode) {
    if (recording_ || error_ != Error::ok) {
        return false;
    }
    const View v = view();
    const Control* target = v.find(key);
    if (!target || !v.actionable(*target)) {
        return false;
    }
    cancel();
    navigation_ = mode == FocusMode::navigation;
    focus_ = target->name;
    return true;
}

void Ui::navigate(EventKind kind) {
    const auto v = view();
    const Control* current = v.find(focus_.view());
    if (!current) {
        return;
    }
    if (kind == EventKind::next || kind == EventKind::previous) {
        const size_t count = v.controls.size();
        size_t i = size_t(current - v.controls.data());
        const size_t step = kind == EventKind::next ? 1 : count - 1;
        for (size_t n = 0; n < count; ++n) {
            i = (i + step) % count;
            if (v.actionable(v.controls[i])) {
                focus_ = v.controls[i].name;
                return;
            }
        }
        return;
    }
    const bool horizontal = kind == EventKind::left || kind == EventKind::right;
    const float sign = (kind == EventKind::left || kind == EventKind::above) ? -1.f : 1.f;
    const auto a = current->bounds.center();
    float best = std::numeric_limits<float>::max();
    for (const auto& candidate : v.controls) {
        if (!candidate.enabled || &candidate == current) {
            continue;
        }
        const auto b = candidate.bounds.center();
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float forward = sign * (horizontal ? dx : dy);
        if (forward <= 0) {
            continue;
        }
        const float side = horizontal ? dy : dx;
        // Prefer a same-row neighbour. Equal scores resolve in declaration order.
        const float score = forward * forward + 4 * side * side;
        if (score < best && v.actionable(candidate)) {
            focus_ = candidate.name;
            best = score;
        }
    }
}

bool Ui::scroll(Grid& grid, Event event) {
    if (recording_ || error_ != Error::ok || !grid.usable() || !valid(event.position)) {
        return false;
    }
    const auto maximum = grid.max_offset();
    if (maximum <= 0) {
        return false;
    }
    const auto move_by = [&](double delta) {
        const auto from = std::clamp(grid.offset, 0., maximum);
        grid.offset = std::clamp(from + delta, 0., maximum);
        return grid.offset != from;
    };
    if (event.kind == EventKind::wheel) {
        if (pointer_active_ || !grid.viewport.contains(event.position) ||
            !std::isfinite(event.wheel_lines)) {
            return false;
        }
        if (!move_by(event.wheel_lines * (double(grid.cell_height) + grid.gap))) {
            return false;
        }
        pointer_position_ = event.position;
        has_pointer_ = true;
        navigation_ = false;
        return true;
    }
    if (!pointer_active_ || pointer_id_ != event.pointer || touch_device_ != event.touch_device ||
        (event.kind != EventKind::move && event.kind != EventKind::up) ||
        !grid.viewport.contains(press_position_)) {
        return false;
    }
    // Do not convert a pointer into a drag until it crosses six logical units.
    // Retain the contact even at a boundary, where the offset cannot change.
    const bool start = drag_area_.empty();
    if (start ? std::abs(press_position_.y - event.position.y) < 6 : drag_area_ != grid.viewport) {
        return false;
    }
    const auto previous = start ? press_position_ : pointer_position_;
    move_by(double(previous.y) - event.position.y);
    drag_area_ = grid.viewport;
    capture_ = hover_ = {};
    pointer_position_ = event.position;
    has_pointer_ = false;
    if (event.kind == EventKind::up) {
        cancel();
    }
    return true;
}

Intent Ui::dispatch(Event event) {
    if (recording_) {
        reject(Error::phase);
        return {};
    }
    if (error_ != Error::ok || event.kind == EventKind::cancel) {
        cancel();
        return {};
    }
    switch (event.kind) {
    case EventKind::accept:
    case EventKind::above:
    case EventKind::below:
    case EventKind::left:
    case EventKind::right:
    case EventKind::next:
    case EventKind::previous:
        cancel();
        navigation_ = true;
        if (event.kind == EventKind::accept) {
            const auto v = view();
            const auto* c = v.find(focus_.view());
            return c && v.actionable(*c) ? Intent{focus_} : Intent{};
        }
        navigate(event.kind);
        return {};
    case EventKind::move:
    case EventKind::down:
    case EventKind::up:
        break;
    default:
        return {};
    }
    if (pointer_active_ && (pointer_id_ != event.pointer || touch_device_ != event.touch_device)) {
        return {};
    }
    if (!drag_area_.empty()) {
        // A disappearing scroll surface cannot return this contact to a button.
        cancel();
        return {};
    }
    if (event.touch_device && !pointer_active_ && event.kind == EventKind::move) {
        return {};
    }
    if (!valid(event.position)) {
        cancel();
        return {};
    }
    if (event.kind == EventKind::down && pointer_active_) {
        return {};
    }
    if (event.kind == EventKind::up && !pointer_active_) {
        return {};
    }
    has_pointer_ = true;
    navigation_ = false;
    pointer_position_ = event.position;
    const Control* hit = view().hit(pointer_position_);
    hover_ = hit ? hit->name : Name{};
    if (event.kind == EventKind::down) {
        pointer_active_ = true;
        pointer_id_ = event.pointer;
        touch_device_ = event.touch_device;
        press_position_ = event.position;
        capture_ = hover_;
        if (hit) {
            focus_ = view().actionable(*hit) ? hit->name : Name{};
        }
    } else if (event.kind == EventKind::up) {
        const Name name = capture_;
        pointer_active_ = false;
        capture_ = {};
        const bool activated = name && name == hover_;
        if (event.touch_device) {
            cancel();
        }
        if (activated) {
            return {name};
        }
    }
    return {};
}
} // namespace rift
