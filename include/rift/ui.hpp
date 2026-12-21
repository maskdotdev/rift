#pragma once
#include <rift/geometry.hpp>
#include <rift/shader.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#if defined(__GNUC__) || defined(__clang__)
#define RIFT_COLD [[gnu::cold, gnu::noinline]]
#define RIFT_ALWAYS_INLINE [[gnu::always_inline]] inline
#elif defined(_MSC_VER)
#define RIFT_COLD __declspec(noinline)
#define RIFT_ALWAYS_INLINE __forceinline
#else
#define RIFT_COLD
#define RIFT_ALWAYS_INLINE inline
#endif

namespace rift {

// Fixed capacities of one frame. Exceeding one rejects the frame instead of
// publishing partial output. See docs/api.md#limits.
inline constexpr size_t quad_limit = 12'288;
inline constexpr size_t batch_limit = 1024;
inline constexpr size_t control_limit = 512;
inline constexpr size_t clip_limit = 24;
inline constexpr size_t page_limit = 64;
inline constexpr size_t name_limit = 47;
inline constexpr size_t label_limit = 127;
inline constexpr size_t text_limit = 2048;

// The first failure in a frame. describe() returns the enumerator name, or
// "unknown" out of range. See docs/api.md#error-codes.
enum class Error : uint8_t {
    ok,
    phase,
    viewport,
    geometry,
    texture,
    clip_overflow,
    clip_underflow,
    unbalanced_clips,
    quad_overflow,
    batch_overflow,
    control_overflow,
    duplicate_name,
    invalid_name,
    invalid_label,
    text,
    font,
    sprite_overflow,
    layout,
    invalid_role,
    material
};
const char* describe(Error code);

// Eight bits per channel. The default is opaque white.
struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
    constexpr bool operator==(const Color&) const = default;
};
constexpr Color rgb(uint32_t value, uint8_t alpha = 255) {
    return {uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), alpha};
}

// Page zero means untextured geometry. Other pages are dense, one based.
struct Image {
    uint16_t page = 0;
    Rect uv{0, 0, 1, 1};
};
// Mirror in local space, then rotate clockwise around the normalized pivot.
// Pivot (0,0) is the destination's upper left, (0.5,1) its bottom center.
struct Pose {
    float radians = 0;
    Point pivot{.5f, .5f};
    bool flip_x = false, flip_y = false;
    bool valid() const {
        return std::isfinite(radians) && pivot.x >= 0 && pivot.x <= 1 && pivot.y >= 0 && pivot.y <= 1;
    }
    bool identity() const { return radians == 0 && !flip_x && !flip_y; }
};
// top tints the first two corners and bottom the last two.
struct Quad {
    std::array<Point, 4> xy; // Positions in UV corner order (TL, TR, BR, BL). Mirrors reverse winding.
    Rect uv;
    Color top, bottom;
};
// Consecutive quads that share a logical scissor clip, page and material.
struct Batch {
    Rect clip;
    uint32_t first, count;
    uint16_t page;
    uint16_t material = 0; // Zero selects the ordinary texture and tint path.
};

// A control ID stored inline and padded with NUL. Empty converts to false.
struct Name {
    std::array<char, name_limit + 1> data{};
    std::string_view view() const {
        const auto* end = std::char_traits<char>::find(data.data(), data.size(), '\0');
        return {data.data(), end ? size_t(end - data.data()) : data.size()};
    }
    explicit operator bool() const { return data[0] != 0; }
    bool operator==(const Name&) const = default;
};
// The purpose a control reports to agents and snapshots.
enum class Role : uint8_t { button, tab, item, target, toggle };
const char* describe(Role role);
// bounds is the registered area cut to the clip that was active.
struct Control {
    Name name;
    std::array<char, label_limit + 1> label{};
    Rect bounds;
    Role role;
    bool enabled, selected;
};
// Interaction state from the last published frame.
struct State {
    bool hot, focused, pressed;
};
// A published display list and its controls in declaration order.
struct View {
    Rect bounds;
    std::span<const Quad> quads;
    std::span<const Batch> batches;
    std::span<const Control> controls;
    uint64_t revision;
    uint32_t culled;
    Image white{}; // Opaque white sample used for solid geometry in this frame.
    std::span<const Material> materials{};
    const Control* find(std::string_view name) const;
    // The topmost control containing p. A disabled one still blocks the hit.
    const Control* hit(Point p) const;
    // A semantic or controller action must be reachable at the clipped center.
    bool actionable(const Control& c) const {
        if (!c.enabled) {
            return false;
        }
        const Point p = c.bounds.center();
        if (!c.bounds.contains(p)) {
            return false;
        }
        const Control* base = controls.data();
        const Control* end = base + controls.size();
        if (&c >= base && &c < end) {
            for (const Control* it = &c + 1; it < end; ++it) {
                if (it->bounds.contains(p)) {
                    return false;
                }
            }
            return true;
        }
        return hit(p) == &c;
    }
};

// Quiet focus restores a semantic target without showing a navigation ring.
enum class FocusMode : uint8_t { navigation, quiet };

// Pointer, navigation and wheel input. Only Ui::scroll reads wheel events.
enum class EventKind : uint8_t {
    move,
    down,
    up,
    cancel,
    left,
    right,
    above,
    below,
    next,
    previous,
    accept,
    wheel
};
struct Event {
    EventKind kind;
    Point position{};
    uint64_t pointer = 0;
    uint64_t touch_device = 0; // Zero for a hovering pointer.
    float wheel_lines = 0;     // Positive moves toward later rows.
};
// The control a dispatch activated. Empty converts to false.
struct Intent {
    Name target{};
    explicit operator bool() const { return bool(target); }
};

class Scene;

// Storage is fixed. Allocate Ui once in host-owned persistent memory, off small stacks.
// Not thread safe. A published View expires at the next successful finish().
class Ui final {
  public:
    Ui();
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    // Starts recording a candidate frame. Call finish() even when begin fails.
    // See docs/api.md#ui-frames.
    [[nodiscard]] Error begin(Rect bounds, uint16_t pages = 0, Image white = {});
    // Publishes the candidate only when every call succeeded. Otherwise the
    // previous view stays published and the error is returned.
    [[nodiscard]] Error finish();
    // Keeps the first error, cancels the gesture and turns later drawing into no-ops.
    RIFT_COLD void reject(Error error);
    Error error() const { return error_; }
    View view() const;
    bool recording() const { return recording_; }
    Rect clip() const { return recording_ ? active_clip_ : banks_[front_].bounds; }
    // Intersects with the active clip. Prefer the Clip scope below.
    void push_clip(Rect area);
    void pop_clip();
    // Install once per frame. Slots are one-based, zero restores regular drawing.
    void materials(size_t programs, std::span<const Material> table);
    void use_material(uint16_t slot);
    uint16_t active_material() const { return material_; }

    RIFT_ALWAYS_INLINE void fill(Rect area, Color color);
    RIFT_ALWAYS_INLINE void gradient(Rect area, Color top, Color bottom);
    // Edges are drawn inside area. A wide stroke fills it.
    void stroke(Rect area, float width, Color color);
    // One quad with butt ends. Zero width or length draws nothing.
    RIFT_ALWAYS_INLINE void line(Point a, Point b, float width, Color color);
    // Compound painters can validate the original atlas region before culling
    // or subdividing it. Fails the current transaction without emitting a quad.
    [[nodiscard]] bool validate_image(Image source) { return ready() && check(source); }
    RIFT_ALWAYS_INLINE void image(Rect area, Image source, Color tint = {});
    // Colors belong to the top and bottom texture edges, even when mirrored.
    RIFT_ALWAYS_INLINE void image(Rect area, Image source, Color top, Color bottom);
    // Corners in texture order: top left, top right, bottom right, bottom left.
    void image_quad(std::array<Point, 4> corners, Image source, Color top, Color bottom);
    // A mirrored or rotated image. An identity pose draws a plain image.
    void sprite(Rect area, Image source, Pose pose, Color tint = {});
    // An untextured quad. top tints points 0 and 1.
    RIFT_ALWAYS_INLINE void polygon(std::array<Point, 4> points, Color top, Color bottom);
    // inset_dst is in logical units, inset_uv is relative to the whole texture.
    void nine_slice(Rect area, Image source, Insets inset_dst, Insets inset_uv, Color tint = {});

    // Register before painting. Later controls win overlaps. Only visible controls
    // participate in hit testing or focus. Caller controls whether to emit a modal background.
    State control(std::string_view name, std::string_view label, Rect area, Role role = Role::button,
                  bool enabled = true, bool selected = false);
    // Offer active grids the event before dispatch(). Stop on true and repaint.
    [[nodiscard]] bool scroll(Grid& grid, Event event);
    // Routes one event against the published view. See docs/api.md#events-and-focus.
    [[nodiscard]] Intent dispatch(Event event);
    // Focuses a published, actionable control between frames.
    bool focus(std::string_view name, FocusMode mode = FocusMode::navigation);
    // Drops capture, hover, any drag and the active contact.
    void cancel();
    Name focused() const { return focus_; }
    Name captured() const { return capture_; }
    bool pointer_active() const { return pointer_active_; }
    Name hovered() const { return hover_; }
    bool navigation() const { return navigation_; }

  private:
    friend class Scene;
    static constexpr size_t name_table_size = control_limit * 2;
    struct Bank {
        Rect bounds{};
        Image white{};
        std::array<Quad, quad_limit> quads;
        std::array<Batch, batch_limit> batches;
        std::array<Material, material_limit> materials;
        uint16_t material_count = 0;
        std::array<Control, control_limit> controls;
        uint32_t quad_count = 0, batch_count = 0, control_count = 0, culled = 0;
    };
    Bank& back() { return banks_[1 - front_]; }
    bool ready();
    RIFT_COLD void not_ready();
    RIFT_COLD bool acquire_batch(uint16_t page);
    RIFT_COLD void line_small(Point a, Point b, float width, Color color);
    bool check(Image image);
    static bool valid_image(Image image, uint16_t pages) {
        if (image.page > pages) {
            return false;
        }
        const Rect uv = image.uv;
        if (image.page == 0) {
            return uv.x == 0.f && uv.y == 0.f && uv.w == 1.f && uv.h == 1.f;
        }
        return (int(uv.x >= 0.f) & int(uv.y >= 0.f) & int(uv.w > 0.f) & int(uv.h > 0.f) &
                int((uv.x + uv.w) <= 1.f) & int((uv.y + uv.h) <= 1.f)) != 0;
    }
    bool overlaps_clip(float x0, float y0, float x1, float y1) const {
        const float cx0 = x0 > active_clip_.x ? x0 : active_clip_.x;
        const float cy0 = y0 > active_clip_.y ? y0 : active_clip_.y;
        const float cx1 = x1 < active_clip_right_ ? x1 : active_clip_right_;
        const float cy1 = y1 < active_clip_bottom_ ? y1 : active_clip_bottom_;
        return (int(cx1 > cx0) & int(cy1 > cy0)) != 0;
    }
    RIFT_ALWAYS_INLINE void emit_rect(float x, float y, float right, float base, Rect uv, Color top,
                                      Color bottom, uint16_t page);
    RIFT_ALWAYS_INLINE void emit_quad(std::array<Point, 4> points, Rect uv, Color top, Color bottom,
                                      uint16_t page);
    void rectangle(Rect area, Image source, Color top, Color bottom);
    void quad(std::array<Point, 4> points, Image source, Color top, Color bottom);
    void reconcile();
    void navigate(EventKind kind);

    std::array<Bank, 2> banks_;
    std::array<Rect, clip_limit + 1> clips_;
    std::array<uint16_t, name_table_size> names_;
    std::array<uint16_t, control_limit> used_name_slots_;
    Bank* back_ = nullptr;
    Batch* active_batch_ = nullptr;
    Rect active_clip_{};
    float active_clip_right_ = 0, active_clip_bottom_ = 0;
    size_t front_ = 0;
    uint64_t revision_ = 0;
    uint16_t depth_ = 0, pages_ = 0;
    uint16_t used_name_count_ = 0;
    uint16_t active_page_ = UINT16_MAX;
    uint16_t material_ = 0;
    Error error_ = Error::ok;
    bool recording_ = false;
    bool ok_recording_ = false;
    Name focus_{}, capture_{}, hover_{};
    Point pointer_position_{}, press_position_{};
    Rect drag_area_{};
    uint64_t pointer_id_ = 0, touch_device_ = 0;
    bool has_pointer_ = false, pointer_active_ = false, navigation_ = false;
};

RIFT_ALWAYS_INLINE void Ui::emit_rect(float x, float y, float right, float base, Rect uv, Color top,
                                      Color bottom, uint16_t page) {
    Bank& b = *back_;
    uint32_t qcount = b.quad_count;
    if (qcount == quad_limit || active_page_ != page) [[unlikely]] {
        if (!acquire_batch(page)) {
            return;
        }
        qcount = b.quad_count;
    }
    Quad& dst = b.quads[qcount];
    dst.xy[0] = {x, y};
    dst.xy[1] = {right, y};
    dst.xy[2] = {right, base};
    dst.xy[3] = {x, base};
    dst.uv = uv;
    dst.top = top;
    dst.bottom = bottom;
    b.quad_count = qcount + 1;
    ++active_batch_->count;
}

RIFT_ALWAYS_INLINE void Ui::emit_quad(std::array<Point, 4> points, Rect uv, Color top, Color bottom,
                                      uint16_t page) {
    Bank& b = *back_;
    uint32_t qcount = b.quad_count;
    if (qcount == quad_limit || active_page_ != page) [[unlikely]] {
        if (!acquire_batch(page)) {
            return;
        }
        qcount = b.quad_count;
    }
    Quad& dst = b.quads[qcount];
    dst.xy = points;
    dst.uv = uv;
    dst.top = top;
    dst.bottom = bottom;
    b.quad_count = qcount + 1;
    ++active_batch_->count;
}

RIFT_ALWAYS_INLINE void Ui::fill(Rect area, Color color) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid(area)) [[unlikely]] {
        return reject(Error::geometry);
    }
    const float x = area.x, y = area.y, right = x + area.w, base = y + area.h;
    if (!overlaps_clip(x, y, right, base) || !color.a) [[unlikely]] {
        ++back_->culled;
        return;
    }
    emit_rect(x, y, right, base, back_->white.uv, color, color, back_->white.page);
}

RIFT_ALWAYS_INLINE void Ui::gradient(Rect area, Color top, Color bottom) {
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
    emit_rect(x, y, right, base, back_->white.uv, top, bottom, back_->white.page);
}

RIFT_ALWAYS_INLINE void Ui::image(Rect area, Image source, Color tint) {
    image(area, source, tint, tint);
}

RIFT_ALWAYS_INLINE void Ui::image(Rect area, Image source, Color top, Color bottom) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid_image(source, pages_)) [[unlikely]] {
        return reject(Error::texture);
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

RIFT_ALWAYS_INLINE void Ui::polygon(std::array<Point, 4> p, Color top, Color bottom) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!(int(valid(p[0])) & int(valid(p[1])) & int(valid(p[2])) & int(valid(p[3])))) [[unlikely]] {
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
    emit_quad(p, back_->white.uv, top, bottom, back_->white.page);
}

RIFT_ALWAYS_INLINE void Ui::line(Point a, Point b, float width, Color color) {
    if (!ok_recording_) [[unlikely]] {
        return not_ready();
    }
    if (!valid(a) || !valid(b) || !(width >= 0.f && width <= coordinate_limit)) [[unlikely]] {
        return reject(Error::geometry);
    }
    if (width == 0.f) [[unlikely]] {
        return;
    }
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len2 = dx * dx + dy * dy;
    if (!(len2 > 1e-12f)) [[unlikely]] {
        return line_small(a, b, width, color);
    }
    const float inv = (width * .5f) / std::sqrt(len2);
    const float x = -dy * inv, y = dx * inv;
    const float ax = std::abs(x), ay = std::abs(y);
    const float min_x = (a.x < b.x ? a.x : b.x) - ax;
    const float max_x = (a.x > b.x ? a.x : b.x) + ax;
    const float min_y = (a.y < b.y ? a.y : b.y) - ay;
    const float max_y = (a.y > b.y ? a.y : b.y) + ay;
    if (!(int(min_x >= -coordinate_limit) & int(max_x <= coordinate_limit) &
          int(min_y >= -coordinate_limit) & int(max_y <= coordinate_limit))) [[unlikely]] {
        return reject(Error::geometry);
    }
    if (!overlaps_clip(min_x, min_y, max_x, max_y) || !color.a) [[unlikely]] {
        ++back_->culled;
        return;
    }
    emit_quad({{{a.x - x, a.y - y}, {b.x - x, b.y - y}, {b.x + x, b.y + y}, {a.x + x, a.y + y}}},
              back_->white.uv, color, color, back_->white.page);
}

// RAII for successful and rejected scopes alike. Nonmovable to keep nesting local.
class MaterialScope final {
  public:
    MaterialScope(Ui& ui, uint16_t slot) : ui_(ui), previous_(ui.active_material()) {
        ui_.use_material(slot);
    }
    ~MaterialScope() { ui_.use_material(previous_); }
    MaterialScope(const MaterialScope&) = delete;
    MaterialScope& operator=(const MaterialScope&) = delete;

  private:
    Ui& ui_;
    uint16_t previous_;
};

// Pushes a clip for its lifetime and pops it on scope exit.
class Clip final {
  public:
    Clip(Ui& ui, Rect area) : ui_(ui) { ui_.push_clip(area); }
    ~Clip() { ui_.pop_clip(); }
    Clip(const Clip&) = delete;
    Clip& operator=(const Clip&) = delete;

  private:
    Ui& ui_;
};

} // namespace rift
