#pragma once
#include <rift/geometry.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace rift {

inline constexpr size_t quad_limit = 12'288;
inline constexpr size_t batch_limit = 1024;
inline constexpr size_t control_limit = 512;
inline constexpr size_t clip_limit = 24;
inline constexpr size_t page_limit = 64;
inline constexpr size_t name_limit = 47;
inline constexpr size_t label_limit = 127;
inline constexpr size_t text_limit = 2048;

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
    invalid_role
};
const char* describe(Error code);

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
struct Quad {
    std::array<Point, 4> xy; // Positions in UV corner order (TL, TR, BR, BL). Mirrors reverse winding.
    Rect uv;
    Color top, bottom;
};
struct Batch {
    Rect clip;
    uint32_t first, count;
    uint16_t page;
};

struct Name {
    std::array<char, name_limit + 1> data{};
    std::string_view view() const {
        const auto* end = std::char_traits<char>::find(data.data(), data.size(), '\0');
        return {data.data(), end ? size_t(end - data.data()) : data.size()};
    }
    explicit operator bool() const { return data[0] != 0; }
    bool operator==(const Name&) const = default;
};
enum class Role : uint8_t { button, tab, item, target, toggle };
const char* describe(Role role);
struct Control {
    Name name;
    std::array<char, label_limit + 1> label{};
    Rect bounds;
    Role role;
    bool enabled, selected;
};
struct State {
    bool hot, focused, pressed;
};
struct View {
    Rect bounds;
    std::span<const Quad> quads;
    std::span<const Batch> batches;
    std::span<const Control> controls;
    uint64_t revision;
    uint32_t culled;
    const Control* find(std::string_view name) const;
    const Control* hit(Point p) const;
    // A semantic or controller action must be reachable at the clipped center.
    bool actionable(const Control& c) const { return c.enabled && hit(c.bounds.center()) == &c; }
};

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
struct Intent {
    Name target{};
    explicit operator bool() const { return bool(target); }
};

// Storage is fixed. Allocate Ui once in host-owned persistent memory, off small stacks.
// Not thread safe. A published View expires at the next successful finish().
class Ui final {
  public:
    Ui() = default;
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    [[nodiscard]] Error begin(Rect bounds, uint16_t pages = 0, Image white = {});
    [[nodiscard]] Error finish();
    void reject(Error error);
    Error error() const { return error_; }
    View view() const;
    bool recording() const { return recording_; }
    Rect clip() const;
    void push_clip(Rect area);
    void pop_clip();

    void fill(Rect area, Color color);
    void gradient(Rect area, Color top, Color bottom);
    void stroke(Rect area, float width, Color color);
    void line(Point a, Point b, float width, Color color);
    void image(Rect area, Image source, Color tint = {});
    void sprite(Rect area, Image source, Pose pose, Color tint = {});
    void polygon(std::array<Point, 4> points, Color top, Color bottom);
    // inset_dst is in logical units, inset_uv is relative to the whole texture.
    void nine_slice(Rect area, Image source, Insets inset_dst, Insets inset_uv, Color tint = {});

    // Register before painting. Later controls win overlaps. Only visible controls
    // participate in hit testing or focus. Caller controls whether to emit a modal background.
    State control(std::string_view name, std::string_view label, Rect area, Role role = Role::button,
                  bool enabled = true, bool selected = false);
    // Offer active grids the event before dispatch(). Stop on true and repaint.
    [[nodiscard]] bool scroll(Grid& grid, Event event);
    [[nodiscard]] Intent dispatch(Event event);
    bool focus(std::string_view name);
    void cancel();
    Name focused() const { return focus_; }
    Name captured() const { return capture_; }
    bool pointer_active() const { return pointer_active_; }
    Name hovered() const { return hover_; }
    bool navigation() const { return navigation_; }

  private:
    struct Bank {
        Rect bounds{};
        std::array<Quad, quad_limit> quads;
        std::array<Batch, batch_limit> batches;
        std::array<Control, control_limit> controls;
        uint32_t quad_count = 0, batch_count = 0, control_count = 0, culled = 0;
    };
    Bank& back() { return banks_[1 - front_]; }
    bool ready();
    bool check(Image image);
    void emit(const Quad& quad, uint16_t page);
    void rectangle(Rect area, Image source, Color top, Color bottom);
    void quad(std::array<Point, 4> points, Image source, Color top, Color bottom);
    void reconcile();
    void navigate(EventKind kind);

    std::array<Bank, 2> banks_{};
    std::array<Rect, clip_limit + 1> clips_{};
    std::array<uint16_t, control_limit * 2> names_{};
    size_t front_ = 0;
    uint64_t revision_ = 0;
    uint16_t depth_ = 0, pages_ = 0;
    Error error_ = Error::ok;
    bool recording_ = false;
    Image white_{};
    Name focus_{}, capture_{}, hover_{};
    Point pointer_position_{}, press_position_{};
    Rect drag_area_{};
    uint64_t pointer_id_ = 0, touch_device_ = 0;
    bool has_pointer_ = false, pointer_active_ = false, navigation_ = false;
};

// RAII for successful and rejected scopes alike. Nonmovable to keep nesting local.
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
