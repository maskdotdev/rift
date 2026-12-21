#pragma once
// The documentation reader. Rift draws the sidebar and a virtualized page from
// a validated page (page.hpp). Links, sidebar entries and copy buttons are
// controls, so pointer, keyboard, gamepad and headless tests share one route.
//
// Layout runs only when the page, the column width or the phone breakpoint
// changes. A frame touches only the visible bands. Storage is fixed and the
// frame path makes no allocations.
#include "page.hpp"
#include "playground.hpp"
#include "spells.hpp"
#include <rift/client.hpp>
#include <rift/text.hpp>

namespace reader {

inline constexpr size_t run_limit = 8192, hit_limit = 2048, box_limit = 2048, band_limit = 2048;
inline constexpr size_t entry_limit = 192;
inline constexpr float min_column = 280, line_step = 56;
inline constexpr uint16_t no_hit = 0xffff;

// CSS pixels on most screens. At least 320 logical units wide and at most 2000
// tall, which bounds the glyphs a frame can show.
rift::Viewport viewport(int width, int height, float density);

enum class Target : uint8_t {
    link,
    nav,
    toc,
    copy,
    home,
    lab,
    github,
    menu,
    search,
    text,
    spell,
    demo,
    book,
    lesson,
    trace
};
enum class Key : uint8_t { page_up, page_down, home, end, escape };

struct Run {
    float x, baseline, w;
    uint32_t offset;
    uint16_t length, hit;
    uint8_t role, style;
};
enum class HitKind : uint8_t { link, copy };
struct Hit {
    rift::Rect r;
    uint16_t id, piece;
    HitKind kind;
};
enum class BoxKind : uint8_t {
    rule,
    bullet,
    number,
    code,
    row,
    header_row,
    card,
    image,
    demo,
    dial,
    lesson,
    trace,
    chapter
};
struct Box {
    rift::Rect r;
    BoxKind kind;
    uint8_t a;
    uint16_t b;
};
// Bands stack without overlap. Each one ends the runs, boxes and hits before it.
struct Band {
    float top, bottom;
    uint32_t runs, boxes, hits;
    uint16_t block;
};
struct Layout {
    std::array<Run, run_limit> runs;
    std::array<Hit, hit_limit> hits;
    std::array<Box, box_limit> boxes;
    std::array<Band, band_limit> bands;
    std::array<float, block_limit> heading_y;
    std::array<uint16_t, link_limit> link_hit;
    std::array<uint16_t, block_limit> code_hit;
    uint32_t run_count = 0, hit_count = 0, box_count = 0, band_count = 0;
    float height = 0;
    rift::Rect demo{}, dial{}, lesson{}, trace{}, fire_word{};
    uint32_t lesson_heading = UINT32_MAX;
};
struct Usage {
    uint32_t runs, hits, boxes, bands;
};
enum class EntryKind : uint8_t { group, page, toc };
struct Entry {
    float y, h;
    uint16_t index;
    EntryKind kind;
};
struct Geometry {
    rift::Rect screen, header, side, content;
    float column_x = 0, column = 0;
    float scale = 1;
    bool phone = false;
};

class Reader final {
  public:
    // Write the next page here, then open() it. The shown page is untouched.
    std::span<std::byte> buffer() { return buffers_[1 - front_]; }
    // Validate the page and check that it lays out at the narrowest column.
    // heading < 0 opens at the top.
    [[nodiscard]] Fault open(size_t size, int heading = -1);
    const Page& page() const { return page_; }
    const char* action_label(uint32_t link) const;

    [[nodiscard]] rift::Error render(rift::Ui& ui, rift::Viewport v);
    [[nodiscard]] bool intercept(rift::Ui& ui, rift::Event e);
    [[nodiscard]] bool key(Key k);
    // Links, sidebar entries, the header and copy buttons leave a name for the
    // host. The menu toggles here.
    bool intent(rift::Name name);
    rift::Name take_link() {
        const auto n = link_;
        link_ = {};
        return n;
    }
    // Scroll a target into view and focus it on the next frame. Hosts call this
    // when an accessible mirror element receives focus.
    void focus(Target target, uint32_t index);
    void anchor(int heading);
    void scroll_to(double offset) { scroll_ = offset < 0 ? -1 : offset; }
    void copied(int code) { copied_ = code; }
    void close_menu() { menu_ = false; }

    void reduce_motion(bool reduced);
    void advance(uint32_t ms);
    void seek(uint32_t ms);
    bool book() const { return book_; }
    bool animating() const;
    const Spells& spells() const { return spells_; }
    const Playground& demo() const { return demo_; }
    void picture(unsigned i, float aspect);
    bool menu() const { return menu_; }
    uint32_t layouts() const { return layouts_; }
    double offset() const;
    double max_offset() const { return content_.max_offset(); }
    const Geometry& geometry() const { return geo_; }
    const Layout& layout() const { return layout_; }
    Usage usage() const {
        return {layout_.run_count, layout_.hit_count, layout_.box_count, layout_.band_count};
    }
    // Document-space rectangle of the first piece of a link, for tests.
    rift::Rect link_rect(uint16_t link) const;
    float heading_y(uint16_t heading) const { return layout_.heading_y[heading]; }

  private:
    [[nodiscard]] rift::Error prepare(rift::Viewport v);
    void paint(rift::Ui& ui) const;
    void paint_content(rift::Ui& ui) const;
    void paint_sidebar(rift::Ui& ui) const;
    void paint_header(rift::Ui& ui) const;
    void layout_sidebar();
    void reveal(uint32_t hit);
    void reveal(rift::Rect box);
    struct Landing {
        rift::Point at;
        uint32_t byte;
    };
    Landing landing(const rift::Point* at, bool lesson = false) const;
    void reveal_spell();
    void cast(Spell spell, const rift::Point* at = nullptr,
              Spells::Source source = Spells::Source::margin);
    bool activate(Action action);
    bool steer(rift::Ui& ui, rift::EventKind direction);
    bool inline_spells() const;
    void scrub(float x);
    void reposition_spells();
    bool shows_demo() const;
    void reveal_entry(EntryKind kind, uint16_t index);
    bool tab(rift::Ui& ui, bool forward);
    bool shows_content() const { return !(geo_.phone && menu_); }
    bool shows_sidebar() const { return !geo_.phone || menu_; }

    std::array<std::array<std::byte, page_bytes>, 2> buffers_{};
    size_t front_ = 0;
    Page page_;
    std::array<uint16_t, block_limit> heading_block_{};
    Layout layout_;
    std::array<Entry, entry_limit> entries_{};
    uint32_t entry_count_ = 0;
    float side_height_ = 0;
    Geometry geo_{};
    Spells spells_{};
    Playground demo_{};
    std::array<float, picture_limit> pictures_{};
    bool reduced_ = false, aiming_ = false, book_ = false;
    struct Drag {
        enum Mode : uint8_t { none, slider, clock, turning };
        Mode mode = none;
        uint64_t pointer = 0;
        uint64_t touch = 0;
        rift::Point last{};
        float time = 0;
    } drag_;
    bool drag(rift::Ui& ui, rift::Event e);
    rift::Point aim_{};
    Spell steering_ = Spell::count;
    rift::Point cursor_{};
    rift::Grid content_{}, side_{};
    uint32_t generation_ = 0, laid_ = UINT32_MAX, layouts_ = 0;
    float column_ = 0;
    bool phone_ = false, menu_ = false;
    int anchor_ = -1, copied_ = -1;
    double scroll_ = -1;
    bool has_target_ = false;
    Target target_{};
    uint32_t target_index_ = 0;
    rift::Name pending_{}, link_{};
};
} // namespace reader
