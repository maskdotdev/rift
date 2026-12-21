#pragma once
// One documentation page as site/docs.py encodes it. Every field is checked
// before the reader trusts any of it, and a rejected page leaves the previous
// one in place. Fields are read with memcpy, so the buffer needs no alignment.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

namespace reader {

// Must match site/docs.py.
inline constexpr size_t page_bytes = 192 * 1024;
inline constexpr size_t block_limit = 2048, span_limit = 8192, link_limit = 1024, nav_limit = 64;
inline constexpr size_t span_bytes = 2048, column_limit = 16, label_bytes = 127;
inline constexpr uint16_t no_link = 0xffff;
inline constexpr size_t header_bytes = 32, nav_bytes = 8, block_bytes = 8, span_record_bytes = 12;

enum class Kind : uint8_t {
    heading = 1,
    paragraph,
    item,
    code,
    table,
    cell,
    image,
    demo,
    lesson,
    trace
};
enum class Demo : uint8_t { none, intro, effects, combat, waystone, controls };
enum class Action : uint8_t { none, reef, travel, return_trip, fire, rewind, impact, flames, halfway };
inline constexpr uint8_t picture_limit = 8;
namespace style {
inline constexpr uint8_t code = 1, strong = 2, link = 4, picture = 8, all = 15;
}
namespace item {
inline constexpr uint8_t ordered = 1, first = 2, last = 4, continued = 8, all = 15;
}
inline constexpr uint8_t header_cell = 0x80;
inline constexpr uint8_t lang_count = 7; // none, sh, cpp, cmake, js, ts, json

struct Nav {
    uint32_t offset;
    uint16_t length;
    uint8_t kind; // 0 group heading, 1 page.
};
struct Block {
    Kind kind;
    uint8_t a;  // Heading level, item flags, code language, table columns, cell alignment.
    uint16_t b; // Heading or code ordinal, item number, table rows, cell column, image link.
    uint16_t first, count;
};
struct Span {
    uint32_t offset;
    uint16_t length, link;
    uint8_t style;
    Action action;
};

enum class Fault : uint8_t {
    none,
    size,
    magic,
    version,
    counts,
    sections,
    navigation,
    span,
    text,
    link,
    block,
    ordinal,
    table,
    image,
    layout // Valid, but more than the reader's fixed layout storage holds.
};
const char* describe(Fault fault);

class Page final {
  public:
    explicit operator bool() const { return data_ != nullptr; }
    uint16_t current() const { return current_; }
    uint16_t nav_count() const { return nav_count_; }
    uint16_t block_count() const { return block_count_; }
    uint16_t span_count() const { return span_count_; }
    uint16_t link_count() const { return link_count_; }
    uint16_t code_count() const { return code_count_; }
    uint16_t heading_count() const { return heading_count_; }
    Demo demo() const { return demo_; }

    Nav nav(size_t i) const {
        const auto* p = data_ + nav_at_ + i * nav_bytes;
        Nav n{};
        std::memcpy(&n.offset, p, 4);
        std::memcpy(&n.length, p + 4, 2);
        n.kind = uint8_t(p[6]);
        return n;
    }
    Block block(size_t i) const {
        const auto* p = data_ + block_at_ + i * block_bytes;
        Block b{};
        b.kind = Kind(uint8_t(p[0]));
        b.a = uint8_t(p[1]);
        std::memcpy(&b.b, p + 2, 2);
        std::memcpy(&b.first, p + 4, 2);
        std::memcpy(&b.count, p + 6, 2);
        return b;
    }
    Span span(size_t i) const {
        const auto* p = data_ + span_at_ + i * span_record_bytes;
        Span s{};
        std::memcpy(&s.offset, p, 4);
        std::memcpy(&s.length, p + 4, 2);
        std::memcpy(&s.link, p + 6, 2);
        s.style = uint8_t(p[8]);
        s.action = Action(uint8_t(p[9]));
        return s;
    }
    std::string_view text(uint32_t offset, size_t length) const {
        return {reinterpret_cast<const char*>(data_ + text_at_ + offset), length};
    }
    std::string_view text(const Span& s) const { return text(s.offset, s.length); }
    std::string_view text(const Nav& n) const { return text(n.offset, n.length); }
    // First span that carries each link. Valid for every index below link_count().
    uint16_t link_span(uint16_t link) const { return link_spans_[link]; }

    // Check everything, then publish. On failure the page is unchanged.
    [[nodiscard]] Fault parse(std::span<const std::byte> bytes);

  private:
    const std::byte* data_ = nullptr;
    uint32_t nav_at_ = 0, block_at_ = 0, span_at_ = 0, text_at_ = 0;
    uint16_t current_ = 0, nav_count_ = 0, block_count_ = 0, span_count_ = 0;
    uint16_t link_count_ = 0, code_count_ = 0, heading_count_ = 0;
    Demo demo_ = Demo::none;
    std::array<uint16_t, link_limit> link_spans_{};
};

// Copy the label of one link, heading or entry: concatenated spans clipped to
// whole scalars within label_bytes. Returns the length written; out is NUL terminated.
size_t label(const Page& page, uint16_t first_span, uint16_t count, uint16_t link,
             std::array<char, label_bytes + 1>& out);

// Decode one scalar from validated text. Returns 0 at the end.
inline uint32_t next(std::string_view& s) {
    if (s.empty()) {
        return 0;
    }
    const auto c = uint8_t(s.front());
    const size_t n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    uint32_t cp = n == 1 ? c : n == 2 ? c & 0x1fu : n == 3 ? c & 0x0fu : c & 0x07u;
    for (size_t i = 1; i < n && i < s.size(); ++i) {
        cp = (cp << 6) | (uint8_t(s[i]) & 0x3fu);
    }
    s.remove_prefix(n < s.size() ? n : s.size());
    return cp;
}
} // namespace reader
