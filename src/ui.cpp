#include "utf8.hpp"
#include <rift/ui.hpp>

#include <algorithm>
#include <cassert>
#include <cstring>

namespace rift {
namespace {
constexpr Rect unit{0, 0, 1, 1};
bool valid_name(std::string_view key) {
    if (key.empty() || key.size() > name_limit) {
        return false;
    }
    for (char c : key) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (!letter && !(c >= '0' && c <= '9') && c != '-' && c != '_' && c != '.') {
            return false;
        }
    }
    return true;
}
size_t slot_for(std::string_view key) {
    uint32_t hash = 2166136261u;
    for (char c : key) {
        hash = (hash ^ uint8_t(c)) * 16777619u;
    }
    return hash % (control_limit * 2);
}
bool fits(Rect r, Insets edges) {
    return edges.left >= 0 && edges.top >= 0 && edges.right >= 0 && edges.bottom >= 0 &&
           edges.left + edges.right <= r.w && edges.top + edges.bottom <= r.h;
}
} // namespace

const char* describe(Error code) {
    constexpr const char* names[]{"ok",
                                  "phase",
                                  "viewport",
                                  "geometry",
                                  "texture",
                                  "clip_overflow",
                                  "clip_underflow",
                                  "unbalanced_clips",
                                  "quad_overflow",
                                  "batch_overflow",
                                  "control_overflow",
                                  "duplicate_name",
                                  "invalid_name",
                                  "invalid_label",
                                  "text",
                                  "font",
                                  "sprite_overflow",
                                  "layout",
                                  "invalid_role"};
    static_assert(std::size(names) == size_t(Error::invalid_role) + 1);
    return size_t(code) < std::size(names) ? names[size_t(code)] : "unknown";
}
const char* describe(Role role) {
    constexpr const char* names[]{"button", "tab", "item", "target", "toggle"};
    static_assert(std::size(names) == size_t(Role::toggle) + 1);
    return size_t(role) < std::size(names) ? names[size_t(role)] : "unknown";
}
View Ui::view() const {
    const Bank& b = banks_[front_];
    return {b.bounds,
            {b.quads.data(), b.quad_count},
            {b.batches.data(), b.batch_count},
            {b.controls.data(), b.control_count},
            revision_,
            b.culled};
}
Error Ui::begin(Rect bounds, uint16_t pages, Image white) {
    if (recording_) {
        reject(Error::phase);
        return error_;
    }
    // A release must never hit a control in a different coordinate space.
    if (bounds != banks_[front_].bounds) {
        cancel();
    }
    error_ = Error::ok;
    recording_ = true;
    Bank& b = back();
    b.bounds = bounds;
    b.quad_count = b.batch_count = b.control_count = b.culled = 0;
    depth_ = 0;
    pages_ = pages;
    white_ = white;
    names_.fill(0);
    clips_[0] = bounds;
    if (!valid(bounds) || bounds.empty()) {
        reject(Error::viewport);
    }
    if (pages > page_limit || !check(white)) {
        reject(Error::texture);
    }
    return error_;
}
Error Ui::finish() {
    if (!recording_) {
        error_ = Error::phase;
        cancel();
        return error_;
    }
    recording_ = false;
    if (depth_ != 0) {
        reject(Error::unbalanced_clips);
    }
    if (error_ != Error::ok) {
        cancel();
        return error_;
    }
    const Bank& b = back();
    assert(b.quad_count <= quad_limit);
    assert(b.batch_count <= batch_limit);
    assert(b.control_count <= control_limit);
    assert((b.batch_count == 0) == (b.quad_count == 0));
    (void)b;
    front_ = 1 - front_;
    ++revision_;
    reconcile();
    return Error::ok;
}
void Ui::reject(Error code) {
    if (error_ == Error::ok && code != Error::ok) {
        error_ = code;
        // Out-of-phase calls can fail when no finish() will run.
        cancel();
    }
}
bool Ui::ready() {
    if (!recording_) {
        reject(Error::phase);
    }
    return error_ == Error::ok;
}
bool Ui::check(Image image) {
    const Rect uv = image.uv;
    if (image.page > pages_ || !valid(uv) || uv.empty() || uv.x < 0 || uv.y < 0 || uv.right() > 1.f ||
        uv.bottom() > 1.f || (image.page == 0 && uv != unit)) {
        reject(Error::texture);
        return false;
    }
    return true;
}
Rect Ui::clip() const {
    return recording_ ? clips_[depth_] : banks_[front_].bounds;
}
void Ui::push_clip(Rect area) {
    if (!ready()) {
        return;
    }
    if (!valid(area)) {
        return reject(Error::geometry);
    }
    if (depth_ == clip_limit) {
        return reject(Error::clip_overflow);
    }
    clips_[depth_ + 1] = intersect(clip(), area);
    ++depth_;
}
void Ui::pop_clip() {
    if (!ready()) {
        return;
    }
    if (depth_ == 0) {
        return reject(Error::clip_underflow);
    }
    --depth_;
}
void Ui::emit(const Quad& q, uint16_t page) {
    Bank& b = back();
    assert(recording_ && error_ == Error::ok);
    if (b.quad_count == quad_limit) {
        return reject(Error::quad_overflow);
    }
    Batch* batch = b.batch_count ? &b.batches[b.batch_count - 1] : nullptr;
    if (!batch || batch->page != page || batch->clip != clip()) {
        if (b.batch_count == batch_limit) {
            return reject(Error::batch_overflow);
        }
        batch = &b.batches[b.batch_count++];
        *batch = {clip(), b.quad_count, 0, page};
    }
    b.quads[b.quad_count++] = q;
    ++batch->count;
    assert(batch->first + batch->count == b.quad_count);
}
void Ui::rectangle(Rect area, Image source, Color top, Color bottom) {
    if (!ready()) {
        return;
    }
    if (!valid(area)) {
        return reject(Error::geometry);
    }
    if (intersect(area, clip()).empty() || (!top.a && !bottom.a)) {
        ++back().culled;
        return;
    }
    const float x = area.x, y = area.y, right = area.right(), base = area.bottom();
    emit({{{{x, y}, {right, y}, {right, base}, {x, base}}}, source.uv, top, bottom}, source.page);
}
void Ui::image(Rect area, Image source, Color tint) {
    if (!ready() || !check(source)) {
        return;
    }
    rectangle(area, source, tint, tint);
}
void Ui::fill(Rect area, Color color) {
    rectangle(area, white_, color, color);
}
void Ui::gradient(Rect area, Color top, Color bottom) {
    rectangle(area, white_, top, bottom);
}
void Ui::stroke(Rect r, float width, Color color) {
    if (!ready()) {
        return;
    }
    if (!valid(r) || !(width >= 0 && width <= coordinate_limit)) {
        return reject(Error::geometry);
    }
    if (width == 0 || r.empty()) {
        return;
    }
    if (2 * width >= std::min(r.w, r.h)) {
        return fill(r, color);
    }
    fill({r.x, r.y, r.w, width}, color);
    fill({r.x, r.bottom() - width, r.w, width}, color);
    fill({r.x, r.y + width, width, r.h - 2 * width}, color);
    fill({r.right() - width, r.y + width, width, r.h - 2 * width}, color);
}
void Ui::polygon(std::array<Point, 4> p, Color top, Color bottom) {
    if (ready()) {
        quad(p, white_, top, bottom);
    }
}
void Ui::sprite(Rect area, Image source, Pose pose, Color tint) {
    if (!ready() || !check(source)) {
        return;
    }
    if (!valid(area) || !pose.valid()) {
        return reject(Error::geometry);
    }
    if (pose.identity() || area.empty()) {
        return rectangle(area, source, tint, tint);
    }
    const float dx = area.w * pose.pivot.x, dy = area.h * pose.pivot.y;
    const Point pivot{area.x + dx, area.y + dy};
    const float c = std::cos(pose.radians), s = std::sin(pose.radians);
    const auto place = [&](float x, float y) {
        x = pose.flip_x ? dx - x : x - dx;
        y = pose.flip_y ? dy - y : y - dy;
        return Point{pivot.x + c * x - s * y, pivot.y + s * x + c * y};
    };
    quad({place(0, 0), place(area.w, 0), place(area.w, area.h), place(0, area.h)}, source, tint, tint);
}
void Ui::quad(std::array<Point, 4> p, Image source, Color top, Color bottom) {
    float min_x = p[0].x, max_x = min_x, min_y = p[0].y, max_y = min_y;
    for (Point v : p) {
        if (!valid(v)) {
            return reject(Error::geometry);
        }
        min_x = std::min(min_x, v.x);
        max_x = std::max(max_x, v.x);
        min_y = std::min(min_y, v.y);
        max_y = std::max(max_y, v.y);
    }
    if (intersect({min_x, min_y, max_x - min_x, max_y - min_y}, clip()).empty() ||
        (!top.a && !bottom.a)) {
        ++back().culled;
        return;
    }
    emit({p, source.uv, top, bottom}, source.page);
}
void Ui::line(Point a, Point b, float width, Color color) {
    if (!ready()) {
        return;
    }
    if (!valid(a) || !valid(b) || !(width >= 0 && width <= coordinate_limit)) {
        return reject(Error::geometry);
    }
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len = std::sqrt(dx * dx + dy * dy);
    if (len == 0 || width == 0) {
        return;
    }
    const float x = float(-dy * width / (2 * len)), y = float(dx * width / (2 * len));
    polygon({{{a.x - x, a.y - y}, {b.x - x, b.y - y}, {b.x + x, b.y + y}, {a.x + x, a.y + y}}}, color,
            color);
}
void Ui::nine_slice(Rect r, Image image, Insets dst, Insets src, Color color) {
    if (!ready() || !check(image)) {
        return;
    }
    if (!valid(r) || !fits(r, dst) || !fits(image.uv, src)) {
        return reject(Error::geometry);
    }
    const Rect uv = image.uv;
    const float x[]{r.x, r.x + dst.left, r.right() - dst.right, r.right()};
    const float y[]{r.y, r.y + dst.top, r.bottom() - dst.bottom, r.bottom()};
    const float u[]{uv.x, uv.x + src.left, uv.right() - src.right, uv.right()};
    const float v[]{uv.y, uv.y + src.top, uv.bottom() - src.bottom, uv.bottom()};
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) {
            const Rect area{x[i], y[j], x[i + 1] - x[i], y[j + 1] - y[j]};
            if (area.empty()) {
                continue;
            }
            this->image(area, {image.page, {u[i], v[j], u[i + 1] - u[i], v[j + 1] - v[j]}}, color);
        }
    }
}

State Ui::control(std::string_view key, std::string_view label, Rect area, Role role, bool enabled,
                  bool selected) {
    if (!ready()) {
        return {};
    }
    if (!valid(area)) {
        reject(Error::geometry);
    }
    if (role > Role::toggle) {
        reject(Error::invalid_role);
    }
    if (!valid_name(key)) {
        reject(Error::invalid_name);
    }
    if (label.empty() || label.size() > label_limit || !detail::single_line(label)) {
        reject(Error::invalid_label);
    }
    if (!ready()) {
        return {};
    }
    const Rect bounds = intersect(area, clip());
    if (bounds.empty()) {
        return {};
    }
    Bank& b = back();
    if (b.control_count == control_limit) {
        reject(Error::control_overflow);
        return {};
    }
    size_t slot = slot_for(key);
    // At most half full, with indices stored plus one to reserve zero.
    for (size_t probe = 0; probe <= b.control_count; ++probe) {
        if (names_[slot] == 0) {
            break;
        }
        if (b.controls[names_[slot] - 1].name.view() == key) {
            reject(Error::duplicate_name);
            return {};
        }
        slot = (slot + 1) % names_.size();
    }
    assert(names_[slot] == 0);
    Control& c = b.controls[b.control_count++];
    names_[slot] = uint16_t(b.control_count);
    c = {{}, {}, bounds, role, enabled, selected};
    std::memcpy(c.name.data.data(), key.data(), key.size());
    std::memcpy(c.label.data(), label.data(), label.size());
    return {enabled && hover_ == c.name, enabled && navigation_ && focus_ == c.name,
            enabled && capture_ == c.name && hover_ == c.name};
}
} // namespace rift
