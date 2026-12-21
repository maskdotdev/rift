#include "trig.hpp"
#include "utf8.hpp"
#include <rift/ui.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>

namespace rift {
namespace {
constexpr std::array<uint8_t, 256> name_table = [] {
    std::array<uint8_t, 256> t{};
    for (int c = 'a'; c <= 'z'; ++c) {
        t[size_t(c)] = 1;
    }
    for (int c = 'A'; c <= 'Z'; ++c) {
        t[size_t(c)] = 1;
    }
    for (int c = '0'; c <= '9'; ++c) {
        t[size_t(c)] = 1;
    }
    t[size_t('-')] = 1;
    t[size_t('_')] = 1;
    t[size_t('.')] = 1;
    return t;
}();
inline bool valid_name_and_hash(std::string_view key, size_t& slot) {
    if (key.empty() || key.size() > name_limit) {
        return false;
    }
    uint32_t hash = 2166136261u;
    uint8_t ok = 1;
    for (char ch : key) {
        const auto c = uint8_t(ch);
        ok &= name_table[c];
        hash = (hash ^ c) * 16777619u;
    }
    if (!ok) {
        return false;
    }
    slot = hash & (control_limit * 2 - 1);
    return true;
}
inline bool fits(Rect r, Insets edges) {
    return (int(edges.left >= 0) & int(edges.top >= 0) & int(edges.right >= 0) &
            int(edges.bottom >= 0) & int(edges.left + edges.right <= r.w) &
            int(edges.top + edges.bottom <= r.h)) != 0;
}
} // namespace

Ui::Ui() {
    clips_[0] = {};
    names_.fill(0);
    back_ = &banks_[1];
}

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
                                  "invalid_role",
                                  "material"};
    static_assert(std::size(names) == size_t(Error::material) + 1);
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
            b.culled,
            b.white,
            {b.materials.data(), b.material_count}};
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
    ok_recording_ = true;
    Bank& b = banks_[1 - front_];
    back_ = &b;
    active_batch_ = nullptr;
    active_page_ = UINT16_MAX;
    active_clip_ = bounds;
    active_clip_right_ = bounds.right();
    active_clip_bottom_ = bounds.bottom();
    b.bounds = bounds;
    b.quad_count = b.batch_count = b.control_count = b.culled = 0;
    material_ = b.material_count = 0;
    depth_ = 0;
    pages_ = pages;
    b.white = white;
    for (uint16_t i = 0; i < used_name_count_; ++i) {
        names_[used_name_slots_[i]] = 0;
    }
    used_name_count_ = 0;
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
        ok_recording_ = false;
        cancel();
        return error_;
    }
    recording_ = false;
    ok_recording_ = false;
    material_ = 0;
    active_batch_ = nullptr;
    active_page_ = UINT16_MAX;
    if (depth_ != 0) {
        reject(Error::unbalanced_clips);
    }
    if (error_ != Error::ok) {
        cancel();
        return error_;
    }
    const Bank& b = *back_;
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
        ok_recording_ = false;
        // Out-of-phase calls can fail when no finish() will run.
        cancel();
    }
}
void Ui::not_ready() {
    if (!recording_) {
        reject(Error::phase);
    }
}
bool Ui::ready() {
    if (ok_recording_) [[likely]] {
        return true;
    }
    if (!recording_) {
        reject(Error::phase);
    }
    return false;
}
bool Ui::check(Image image) {
    if (valid_image(image, pages_)) [[likely]] {
        return true;
    }
    reject(Error::texture);
    return false;
}
void Ui::materials(size_t programs, std::span<const Material> table) {
    if (!ready()) {
        return;
    }
    if (back_->material_count || table.empty() || table.size() > material_limit ||
        programs > shader_limit) {
        return reject(Error::material);
    }
    for (const auto& entry : table) {
        if (!entry.valid(programs)) {
            return reject(Error::material);
        }
    }
    std::copy(table.begin(), table.end(), back_->materials.begin());
    back_->material_count = uint16_t(table.size());
}
void Ui::use_material(uint16_t slot) {
    if (!ready()) {
        return;
    }
    if (slot > back_->material_count) {
        return reject(Error::material);
    }
    if (slot != material_) {
        material_ = slot;
        active_page_ = UINT16_MAX;
        active_batch_ = nullptr;
    }
}
bool Ui::acquire_batch(uint16_t page) {
    Bank& b = *back_;
    assert(recording_ && error_ == Error::ok);
    const uint32_t qcount = b.quad_count;
    if (qcount == quad_limit) [[unlikely]] {
        reject(Error::quad_overflow);
        return false;
    }
    if (material_ && !page) [[unlikely]] {
        reject(Error::material);
        return false;
    }
    Batch* batch = b.batch_count ? &b.batches[b.batch_count - 1] : nullptr;
    if (!batch || batch->page != page || batch->material != material_ || batch->clip != active_clip_) {
        if (b.batch_count == batch_limit) [[unlikely]] {
            reject(Error::batch_overflow);
            return false;
        }
        batch = &b.batches[b.batch_count++];
        *batch = {active_clip_, qcount, 0, page, material_};
    }
    active_batch_ = batch;
    active_page_ = page;
    return true;
}
void Ui::line_small(Point a, Point b, float width, Color color) {
    const double dx = double(b.x) - double(a.x), dy = double(b.y) - double(a.y);
    const double len2 = dx * dx + dy * dy;
    if (!(len2 > 0.0)) {
        return;
    }
    const double inv = double(width) / (2.0 * std::sqrt(len2));
    const float x = float(-dy * inv), y = float(dx * inv);
    quad({{{a.x - x, a.y - y}, {b.x - x, b.y - y}, {b.x + x, b.y + y}, {a.x + x, a.y + y}}}, back_->white,
         color, color);
}
void Ui::push_clip(Rect area) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid(area)) [[unlikely]] {
        return reject(Error::geometry);
    }
    if (depth_ == clip_limit) [[unlikely]] {
        return reject(Error::clip_overflow);
    }
    active_clip_ = intersect(active_clip_, area);
    active_clip_right_ = active_clip_.right();
    active_clip_bottom_ = active_clip_.bottom();
    clips_[depth_ + 1] = active_clip_;
    ++depth_;
    if (active_batch_ && active_batch_->clip != active_clip_) {
        active_batch_ = nullptr;
        active_page_ = UINT16_MAX;
    }
}
void Ui::pop_clip() {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (depth_ == 0) [[unlikely]] {
        return reject(Error::clip_underflow);
    }
    --depth_;
    active_clip_ = clips_[depth_];
    active_clip_right_ = active_clip_.right();
    active_clip_bottom_ = active_clip_.bottom();
    if (active_batch_ && active_batch_->clip != active_clip_) {
        active_batch_ = nullptr;
        active_page_ = UINT16_MAX;
    }
}
void Ui::rectangle(Rect area, Image source, Color top, Color bottom) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid(area)) [[unlikely]] {
        return reject(Error::geometry);
    }
    const float x = area.x, y = area.y, right = x + area.w, base = y + area.h;
    if (!overlaps_clip(x, y, right, base) || !(top.a | bottom.a)) [[unlikely]] {
        ++back_->culled;
        return;
    }
    emit_rect(x, y, right, base, source.uv, top, bottom, source.page);
}
void Ui::stroke(Rect r, float width, Color color) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid(r) || !(width >= 0 && width <= coordinate_limit)) [[unlikely]] {
        return reject(Error::geometry);
    }
    if (width == 0 || r.empty()) {
        return;
    }
    if (2 * width >= std::min(r.w, r.h)) {
        const float x = r.x, y = r.y, right = x + r.w, base = y + r.h;
        if (!overlaps_clip(x, y, right, base) || !color.a) [[unlikely]] {
            ++back_->culled;
            return;
        }
        emit_rect(x, y, right, base, back_->white.uv, color, color, back_->white.page);
        return;
    }
    const float x0 = r.x, y0 = r.y, x1 = r.right(), y1 = r.bottom();
    const float yi0 = y0 + width, yi1 = y1 - width;
    const auto edge = [&](float ex0, float ey0, float ex1, float ey1) {
        if (!ok_recording_) [[unlikely]] {
            return;
        }
        if (!overlaps_clip(ex0, ey0, ex1, ey1) || !color.a) [[unlikely]] {
            ++back_->culled;
            return;
        }
        emit_rect(ex0, ey0, ex1, ey1, back_->white.uv, color, color, back_->white.page);
    };
    edge(x0, y0, x1, yi0);
    edge(x0, yi1, x1, y1);
    edge(x0, yi0, x0 + width, yi1);
    edge(x1 - width, yi0, x1, yi1);
}
void Ui::sprite(Rect area, Image source, Pose pose, Color tint) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid_image(source, pages_)) [[unlikely]] {
        return reject(Error::texture);
    }
    if (!valid(area) || !pose.valid()) [[unlikely]] {
        return reject(Error::geometry);
    }
    if (pose.identity() || area.empty()) {
        const float x = area.x, y = area.y, right = x + area.w, base = y + area.h;
        if (!overlaps_clip(x, y, right, base) || !tint.a) [[unlikely]] {
            ++back_->culled;
            return;
        }
        emit_rect(x, y, right, base, source.uv, tint, tint, source.page);
        return;
    }
    const float dx = area.w * pose.pivot.x, dy = area.h * pose.pivot.y;
    const float px = area.x + dx, py = area.y + dy;
    float s = 0.f, c = 1.f;
    if (pose.radians != 0.f) {
        detail::fast_sincosf(pose.radians, s, c);
    }
    const uint32_t fx = uint32_t(pose.flip_x) << 31;
    const uint32_t fy = uint32_t(pose.flip_y) << 31;
    const float cs_x = std::bit_cast<float>(std::bit_cast<uint32_t>(c) ^ fx);
    const float sn_x = std::bit_cast<float>(std::bit_cast<uint32_t>(s) ^ fx);
    const float cs_y = std::bit_cast<float>(std::bit_cast<uint32_t>(c) ^ fy);
    const float sn_y = std::bit_cast<float>(std::bit_cast<uint32_t>(s) ^ fy);
    const float x0 = -dx, x1 = area.w - dx;
    const float y0 = -dy, y1 = area.h - dy;
    const float cx0 = cs_x * x0, cx1 = cs_x * x1, sx0 = sn_x * x0, sx1 = sn_x * x1;
    const float cy0 = cs_y * y0, cy1 = cs_y * y1, sy0 = sn_y * y0, sy1 = sn_y * y1;
    const std::array<Point, 4> pts{{{px + cx0 - sy0, py + sx0 + cy0},
                                    {px + cx1 - sy0, py + sx1 + cy0},
                                    {px + cx1 - sy1, py + sx1 + cy1},
                                    {px + cx0 - sy1, py + sx0 + cy1}}};
    quad(pts, source, tint, tint);
}
void Ui::image_quad(std::array<Point, 4> corners, Image source, Color top, Color bottom) {
    if (ready() && check(source)) {
        quad(corners, source, top, bottom);
    }
}
void Ui::quad(std::array<Point, 4> p, Image source, Color top, Color bottom) {
    const bool ok = (int(valid(p[0])) & int(valid(p[1])) & int(valid(p[2])) & int(valid(p[3]))) != 0;
    if (!ok) [[unlikely]] {
        return reject(Error::geometry);
    }
    const float x01_lo = p[0].x < p[1].x ? p[0].x : p[1].x;
    const float x01_hi = p[0].x > p[1].x ? p[0].x : p[1].x;
    const float x23_lo = p[2].x < p[3].x ? p[2].x : p[3].x;
    const float x23_hi = p[2].x > p[3].x ? p[2].x : p[3].x;
    const float min_x = x01_lo < x23_lo ? x01_lo : x23_lo;
    const float max_x = x01_hi > x23_hi ? x01_hi : x23_hi;
    const float y01_lo = p[0].y < p[1].y ? p[0].y : p[1].y;
    const float y01_hi = p[0].y > p[1].y ? p[0].y : p[1].y;
    const float y23_lo = p[2].y < p[3].y ? p[2].y : p[3].y;
    const float y23_hi = p[2].y > p[3].y ? p[2].y : p[3].y;
    const float min_y = y01_lo < y23_lo ? y01_lo : y23_lo;
    const float max_y = y01_hi > y23_hi ? y01_hi : y23_hi;
    if (!overlaps_clip(min_x, min_y, max_x, max_y) || !(top.a | bottom.a)) [[unlikely]] {
        ++back_->culled;
        return;
    }
    emit_quad(p, source.uv, top, bottom, source.page);
}
void Ui::nine_slice(Rect r, Image image, Insets dst, Insets src, Color color) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid_image(image, pages_)) [[unlikely]] {
        return reject(Error::texture);
    }
    if (!valid(r) || !fits(r, dst) || !fits(image.uv, src)) [[unlikely]] {
        return reject(Error::geometry);
    }
    const Rect uv = image.uv;
    const float x[]{r.x, r.x + dst.left, r.right() - dst.right, r.right()};
    const float y[]{r.y, r.y + dst.top, r.bottom() - dst.bottom, r.bottom()};
    const float u[]{uv.x, uv.x + src.left, uv.right() - src.right, uv.right()};
    const float v[]{uv.y, uv.y + src.top, uv.bottom() - src.bottom, uv.bottom()};
    if (!overlaps_clip(r.x, r.y, r.right(), r.bottom()) || !color.a) [[unlikely]] {
        for (int j = 0; j < 3; ++j) {
            if (y[j + 1] <= y[j]) {
                continue;
            }
            const float v0 = v[j], vh = v[j + 1] - v0;
            for (int i = 0; i < 3; ++i) {
                if (x[i + 1] <= x[i]) {
                    continue;
                }
                const float u0 = u[i], uw = u[i + 1] - u0;
                if (!valid_image({image.page, {u0, v0, uw, vh}}, pages_)) [[unlikely]] {
                    return reject(Error::texture);
                }
                ++back_->culled;
            }
        }
        return;
    }
    const float cx0 = active_clip_.x, cy0 = active_clip_.y;
    const float cx1 = active_clip_right_, cy1 = active_clip_bottom_;
    for (int j = 0; j < 3; ++j) {
        const float y0 = y[j], y1 = y[j + 1];
        if (y1 <= y0) {
            continue;
        }
        const float v0 = v[j], vh = v[j + 1] - v0;
        const bool y_in = (int(y0 < cy1) & int(y1 > cy0)) != 0;
        for (int i = 0; i < 3; ++i) {
            const float x0 = x[i], x1 = x[i + 1];
            if (x1 <= x0) {
                continue;
            }
            const float u0 = u[i], uw = u[i + 1] - u0;
            if (!valid_image({image.page, {u0, v0, uw, vh}}, pages_)) [[unlikely]] {
                return reject(Error::texture);
            }
            if (!y_in || x1 <= cx0 || x0 >= cx1) [[unlikely]] {
                ++back_->culled;
                continue;
            }
            emit_rect(x0, y0, x1, y1, {u0, v0, uw, vh}, color, color, image.page);
            if (!ok_recording_) [[unlikely]] {
                return;
            }
        }
    }
}

State Ui::control(std::string_view key, std::string_view label, Rect area, Role role, bool enabled,
                  bool selected) {
    if (!ok_recording_) [[unlikely]] {
        not_ready();
        return {};
    }
    if (!valid(area)) [[unlikely]] {
        reject(Error::geometry);
    }
    if (role > Role::toggle) [[unlikely]] {
        reject(Error::invalid_role);
    }
    size_t slot = 0;
    if (!valid_name_and_hash(key, slot)) [[unlikely]] {
        reject(Error::invalid_name);
    }
    if (label.empty() || label.size() > label_limit || !detail::single_line(label)) [[unlikely]] {
        reject(Error::invalid_label);
    }
    if (!ok_recording_) [[unlikely]] {
        return {};
    }
    const Rect bounds = intersect(area, active_clip_);
    if (bounds.empty()) {
        return {};
    }
    Bank& b = *back_;
    if (b.control_count == control_limit) [[unlikely]] {
        reject(Error::control_overflow);
        return {};
    }
    // At most half full, with indices stored plus one to reserve zero.
    constexpr size_t mask = name_table_size - 1;
    static_assert((name_table_size & mask) == 0);
    for (size_t probe = 0; probe <= b.control_count; ++probe) {
        const uint16_t entry = names_[slot];
        if (entry == 0) {
            break;
        }
        const auto& existing = b.controls[entry - 1].name.data;
        if (existing[key.size()] == '\0' && std::memcmp(existing.data(), key.data(), key.size()) == 0) {
            reject(Error::duplicate_name);
            return {};
        }
        slot = (slot + 1) & mask;
    }
    assert(names_[slot] == 0);
    Control& c = b.controls[b.control_count++];
    names_[slot] = uint16_t(b.control_count);
    used_name_slots_[used_name_count_++] = uint16_t(slot);
    std::memcpy(c.name.data.data(), key.data(), key.size());
    std::memset(c.name.data.data() + key.size(), 0, c.name.data.size() - key.size());
    if (!label.empty()) {
        std::memcpy(c.label.data(), label.data(), label.size());
    }
    c.label[label.size()] = '\0';
    c.bounds = bounds;
    c.role = role;
    c.enabled = enabled;
    c.selected = selected;
    if (!enabled) {
        return {};
    }
    const bool is_hover =
        hover_.data[0] != '\0' && hover_.data[key.size()] == '\0' &&
        std::memcmp(hover_.data.data(), key.data(), key.size()) == 0;
    const bool is_focus =
        navigation_ && focus_.data[0] != '\0' && focus_.data[key.size()] == '\0' &&
        std::memcmp(focus_.data.data(), key.data(), key.size()) == 0;
    const bool is_pressed =
        is_hover && capture_.data[0] != '\0' && capture_.data[key.size()] == '\0' &&
        std::memcmp(capture_.data.data(), key.data(), key.size()) == 0;
    return {is_hover, is_focus, is_pressed};
}
} // namespace rift
