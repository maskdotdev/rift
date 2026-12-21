#include "page.hpp"

namespace reader {
namespace {
uint16_t u16(const std::byte* p) {
    uint16_t v;
    std::memcpy(&v, p, 2);
    return v;
}
uint32_t u32(const std::byte* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// Strict UTF-8 with no control characters, the same rule labels and glyph
// drawing apply. Overlong forms, surrogates and truncated sequences fail.
bool printable(std::string_view s) {
    size_t i = 0;
    while (i < s.size()) {
        const auto c = uint8_t(s[i]);
        if (c < 0x80) {
            if (c < 32 || c == 127) {
                return false;
            }
            ++i;
            continue;
        }
        if (c < 0xc2 || c > 0xf4) {
            return false;
        }
        const size_t extra = c <= 0xdf ? 1 : c <= 0xef ? 2 : 3;
        if (s.size() - i <= extra) {
            return false;
        }
        uint32_t cp = c & (0x7fu >> (extra + 1));
        for (size_t k = 1; k <= extra; ++k) {
            const auto t = uint8_t(s[i + k]);
            if ((t & 0xc0) != 0x80) {
                return false;
            }
            cp = (cp << 6) | (t & 63u);
        }
        if ((extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) ||
            (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff || (cp >= 0x80 && cp < 0xa0)) {
            return false;
        }
        i += extra + 1;
    }
    return true;
}
} // namespace

const char* describe(Fault fault) {
    constexpr const char* names[]{"none",    "size", "magic", "version", "counts",
                                  "sections", "navigation", "span", "text", "link",
                                  "block",   "ordinal", "table", "image", "layout"};
    const auto i = size_t(fault);
    return i < std::size(names) ? names[i] : "unknown";
}

Fault Page::parse(std::span<const std::byte> bytes) {
    if (bytes.size() < header_bytes || bytes.size() > page_bytes) {
        return Fault::size;
    }
    const std::byte* p = bytes.data();
    if (std::memcmp(p, "RDOC", 4) != 0) {
        return Fault::magic;
    }
    if (u16(p + 4) != 1) {
        return Fault::version;
    }
    const uint16_t current = u16(p + 6), navs = u16(p + 8), blocks = u16(p + 10);
    const uint16_t spans = u16(p + 12), links = u16(p + 14), codes = u16(p + 16);
    const uint16_t headings = u16(p + 18);
    const uint32_t text_bytes = u32(p + 20), total = u32(p + 24);
    if (u32(p + 28) != 0 || total != bytes.size()) {
        return Fault::size;
    }
    if (!navs || navs > nav_limit || current >= navs || blocks > block_limit || spans > span_limit ||
        links > link_limit || codes > blocks || headings > blocks) {
        return Fault::counts;
    }
    const uint64_t nav_at = header_bytes, block_at = nav_at + uint64_t(navs) * nav_bytes;
    const uint64_t span_at = block_at + uint64_t(blocks) * block_bytes;
    const uint64_t text_at = span_at + uint64_t(spans) * span_record_bytes;
    if (text_at + text_bytes != total) {
        return Fault::sections;
    }
    const auto text = [&](uint32_t offset, uint32_t length) {
        return std::string_view(reinterpret_cast<const char*>(p + text_at + offset), length);
    };
    const auto in_text = [&](uint32_t offset, uint32_t length) {
        return offset <= text_bytes && length <= text_bytes - offset;
    };

    for (size_t i = 0; i < navs; ++i) {
        const auto* n = p + nav_at + i * nav_bytes;
        const uint32_t offset = u32(n);
        const uint16_t length = u16(n + 4);
        const auto kind = uint8_t(n[6]);
        if (kind > 1 || uint8_t(n[7]) != 0 || !length || length > label_bytes ||
            !in_text(offset, length) || !printable(text(offset, length))) {
            return Fault::navigation;
        }
        if (i == current && kind != 1) {
            return Fault::navigation;
        }
    }

    // Links are numbered in first-use order, so the HTML and canvas agree on
    // every docs.link.N. A span may continue the previous link or open the next.
    std::array<uint16_t, link_limit> link_spans{};
    uint32_t next_link = 0;
    bool has_actions = false;
    for (size_t i = 0; i < spans; ++i) {
        const auto* s = p + span_at + i * span_record_bytes;
        const uint32_t offset = u32(s);
        const uint16_t length = u16(s + 4), link = u16(s + 6);
        const auto bits = uint8_t(s[8]);
        const auto action = Action(uint8_t(s[9]));
        if ((bits & ~style::all) || action > Action::halfway || uint8_t(s[10]) || uint8_t(s[11]) ||
            length > span_bytes || !in_text(offset, length)) {
            return Fault::span;
        }
        if (action != Action::none) {
            if (bits != (style::strong | style::link) || link != next_link || !length) {
                return Fault::span;
            }
            has_actions = true;
        }
        if (!printable(text(offset, length))) {
            return Fault::text;
        }
        const bool linked = bits & style::link;
        if (linked != (link != no_link) || ((bits & style::picture) && !linked)) {
            return Fault::link;
        }
        if (linked) {
            if (link > next_link || link >= links) {
                return Fault::link;
            }
            if (link == next_link) {
                link_spans[next_link++] = uint16_t(i);
            }
        }
    }
    if (next_link != links) {
        return Fault::link;
    }

    uint32_t cursor = 0, heading = 0, code = 0, cells_left = 0, pictures = 0;
    Demo demo = Demo::none;
    bool lesson = false, trace = false;
    for (size_t i = 0; i < blocks; ++i) {
        const auto* b = p + block_at + i * block_bytes;
        const auto kind = uint8_t(b[0]), a = uint8_t(b[1]);
        const uint16_t value = u16(b + 2), first = u16(b + 4), count = u16(b + 6);
        if (first != cursor || count > spans - cursor) {
            return Fault::block;
        }
        if (cells_left && Kind(kind) != Kind::cell) {
            return Fault::table;
        }
        cursor += count;
        const auto span_style = [&](uint32_t k) { return uint8_t(p[span_at + k * span_record_bytes + 8]); };
        switch (Kind(kind)) {
        case Kind::heading:
            if (a < 1 || a > 6) {
                return Fault::block;
            }
            if (value != heading++) {
                return Fault::ordinal;
            }
            break;
        case Kind::paragraph:
            if (a || value) {
                return Fault::block;
            }
            break;
        case Kind::item:
            if (a & ~item::all) {
                return Fault::block;
            }
            break;
        case Kind::code:
            if (a >= lang_count || !count) {
                return Fault::block;
            }
            if (value != code++) {
                return Fault::ordinal;
            }
            for (uint32_t k = first; k < cursor; ++k) {
                if (span_style(k) != style::code) {
                    return Fault::block;
                }
            }
            break;
        case Kind::table: {
            if (!a || a > column_limit || !value || count) {
                return Fault::table;
            }
            const size_t cells = size_t(a) * value;
            if (cells > blocks - i - 1) {
                return Fault::table;
            }
            for (size_t c = 0; c < cells; ++c) {
                const auto* cell = b + (c + 1) * block_bytes;
                const auto flags = uint8_t(cell[1]);
                const bool header = c < a;
                if (Kind(uint8_t(cell[0])) != Kind::cell || (flags & 0x7f) > 2 ||
                    bool(flags & header_cell) != header || u16(cell + 2) != c % a) {
                    return Fault::table;
                }
            }
            cells_left = uint32_t(cells);
            break;
        }
        case Kind::cell:
            if (!cells_left) {
                return Fault::table;
            }
            --cells_left;
            break;
        case Kind::image:
            if (a != pictures++ || a >= picture_limit || count != 1 || value >= links) {
                return Fault::image;
            }
            if (u16(p + span_at + first * span_record_bytes + 6) != value ||
                !(span_style(first) & style::picture)) {
                return Fault::image;
            }
            break;
        case Kind::demo:
            if (!a || a > uint8_t(Demo::controls) || value || count || demo != Demo::none) {
                return Fault::block;
            }
            // The intro is drawn as the backdrop of the first title.
            if (Demo(a) == Demo::intro && (i != 1 || Kind(uint8_t(p[block_at])) != Kind::heading ||
                                           uint8_t(p[block_at + 1]) != 1 || !u16(p + block_at + 6))) {
                return Fault::block;
            }
            demo = Demo(a);
            break;
        case Kind::lesson:
            if (lesson || a || value || count) {
                return Fault::block;
            }
            lesson = true;
            break;
        case Kind::trace:
            if (trace || demo != Demo::waystone || a || value || count) {
                return Fault::block;
            }
            trace = true;
            break;
        default:
            return Fault::block;
        }
    }
    if (cursor != spans || (has_actions && (!lesson || demo != Demo::waystone))) {
        return Fault::block;
    }
    if (cells_left) {
        return Fault::table;
    }
    if (heading != headings || code != codes) {
        return Fault::ordinal;
    }

    data_ = p;
    demo_ = demo;
    nav_at_ = uint32_t(nav_at);
    block_at_ = uint32_t(block_at);
    span_at_ = uint32_t(span_at);
    text_at_ = uint32_t(text_at);
    current_ = current;
    nav_count_ = navs;
    block_count_ = blocks;
    span_count_ = spans;
    link_count_ = links;
    code_count_ = codes;
    heading_count_ = headings;
    link_spans_ = link_spans;
    return Fault::none;
}

size_t label(const Page& page, uint16_t first_span, uint16_t count, uint16_t link,
             std::array<char, label_bytes + 1>& out) {
    size_t used = 0;
    bool space = false;
    for (uint32_t i = first_span; i < uint32_t(first_span) + count && i < page.span_count(); ++i) {
        const Span s = page.span(i);
        if (link != no_link && s.link != link) {
            break;
        }
        auto rest = page.text(s);
        while (!rest.empty()) {
            const auto before = rest;
            const uint32_t cp = next(rest);
            const size_t n = before.size() - rest.size();
            if (cp == ' ') {
                space = used != 0;
                continue;
            }
            const size_t gap = space ? 1 : 0;
            if (used + gap + n > label_bytes) {
                out[used] = 0;
                return used;
            }
            if (gap) {
                out[used++] = ' ';
            }
            space = false;
            std::memcpy(out.data() + used, before.data(), n);
            used += n;
        }
    }
    out[used] = 0;
    return used;
}
} // namespace reader
