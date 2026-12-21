#include "view.hpp"
#include "atlas.hpp"

#include <algorithm>
#include <cmath>

namespace reader {
using namespace rift;
namespace {

constexpr Color background = rgb(0x07101c), header_fill = rgb(0x081422), rail = rgb(0x060d18);
constexpr Color edge = rgb(0x1a2938), prose = rgb(0xcbd6df), bright = rgb(0xf4f4ef);
constexpr Color muted = rgb(0x8fa3b3), accent = rgb(0x63efdb), code_ink = rgb(0xd8e1e8);
constexpr Color inline_ink = rgb(0xf3c98b), chip = rgb(0x0f1e30), code_fill = rgb(0x0b1726);
constexpr Color code_edge = rgb(0x1b2b3d), head_fill = rgb(0x0d1a2a), current_fill = rgb(0x0f2131);
constexpr Color thumb = rgb(0x2a3b4c), hover_fill = rgb(0x13263a);

constexpr const char* languages[lang_count]{"Text", "Shell", "C++", "CMake", "JavaScript",
                                            "TypeScript", "JSON"};

// Roles index the type scale. Headings use their level as the role.
enum Part : uint8_t { body, h1, h2, h3, h4, code, cell, head, caption, alt, role_count };

struct Theme {
    std::array<float, role_count> size, line;
    std::array<float, 5> above, below; // By heading level, 1-4.
    float para, item, indent, number, code_pad, code_head, cell_pad, top, bottom;
};
constexpr Theme desktop{{17, 38, 27, 20, 17, 14.5f, 15, 15, 13, 16},
                        {28, 46, 36, 28, 26, 22, 24, 24, 20, 26},
                        {0, 0, 48, 32, 24},
                        {0, 18, 14, 10, 8},
                        18,
                        6,
                        26,
                        32,
                        16,
                        34,
                        12,
                        40,
                        96};
constexpr Theme phone{{16, 30, 23, 18, 16, 13.5f, 14.5f, 14.5f, 12.5f, 15},
                      {26, 38, 31, 26, 24, 20.5f, 22, 22, 19, 24},
                      {0, 0, 40, 28, 20},
                      {0, 14, 12, 8, 6},
                      16,
                      5,
                      22,
                      28,
                      12,
                      32,
                      10,
                      26,
                      80};

struct Face {
    const Font* font;
    float size;
    float scale() const { return font->scale(size); }
};
Face face(const Theme& t, uint8_t role, uint8_t bits) {
    const float s = t.size[role];
    if (role == code) {
        return {&atlas::mono, s};
    }
    if (bits & style::code) {
        return {&atlas::mono, s * (role >= h1 && role <= h4 ? .86f : .88f)};
    }
    if (role == h1 || role == h2) {
        return {&atlas::heading, s};
    }
    if (role == h3 || role == h4 || role == head || role == caption || (bits & style::strong)) {
        return {&atlas::strong, s};
    }
    return {&atlas::body, s};
}
// The role's own face sets the baseline, so mixed spans share one line.
float baseline(const Theme& t, uint8_t role) {
    const Face f = face(t, role, 0);
    return (t.line[role] + f.font->cap_height() * f.scale()) * .5f;
}
float advance(const Face& f, uint32_t cp) {
    return float(f.font->glyph(cp).advance) * f.scale();
}
Color ink(uint8_t role, uint8_t bits, State s) {
    if (bits & style::link) {
        return s.hot || s.pressed ? bright : accent;
    }
    if (role == code) {
        return code_ink;
    }
    if (bits & style::code) {
        return inline_ink;
    }
    if ((role >= h1 && role <= h4) || role == head) {
        return bright;
    }
    return role == caption ? muted : prose;
}
void glyphs(Ui& ui, const Face& f, std::string_view s, float x, float base, Color c) {
    const float k = f.scale();
    while (!s.empty()) {
        const Glyph& g = f.font->glyph(next(s));
        if (g.width && g.height) {
            ui.image({x + float(g.left) * k, base - float(g.top) * k, float(g.width) * k,
                      float(g.height) * k},
                     f.font->image(g), c);
        }
        x += float(g.advance) * k;
    }
}

// Fixed-size control names. Every name fits name_limit by construction.
struct Id {
    std::array<char, name_limit + 1> s{};
    size_t n = 0;
    Id& put(std::string_view v) {
        for (char c : v) {
            if (n < name_limit) {
                s[n++] = c;
            }
        }
        return *this;
    }
    Id& num(uint32_t v) {
        char d[10];
        size_t k = 0;
        do {
            d[k++] = char('0' + v % 10);
            v /= 10;
        } while (v && k < sizeof d);
        while (k) {
            put({&d[--k], 1});
        }
        return *this;
    }
    std::string_view view() const { return {s.data(), n}; }
    Name name() const {
        Name out{};
        std::copy_n(s.data(), n, out.data.data());
        return out;
    }
};
Id hit_name(const Hit& h) {
    Id id;
    if (h.kind == HitKind::copy) {
        return id.put("docs.copy.").num(h.id);
    }
    id.put("docs.link.").num(h.id);
    if (h.piece) {
        id.put(".").num(uint32_t(h.piece) + 1);
    }
    return id;
}
// Parse "prefix<number>" with nothing after the number.
bool number(std::string_view text, std::string_view prefix, uint32_t& out, std::string_view* rest) {
    if (!text.starts_with(prefix)) {
        return false;
    }
    text.remove_prefix(prefix.size());
    uint32_t v = 0;
    size_t i = 0;
    for (; i < text.size() && text[i] >= '0' && text[i] <= '9' && i < 6; ++i) {
        v = v * 10 + uint32_t(text[i] - '0');
    }
    if (!i) {
        return false;
    }
    if (rest) {
        *rest = text.substr(i);
    } else if (i != text.size()) {
        return false;
    }
    out = v;
    return true;
}

// Greedy line breaking across styled spans. A dry builder counts storage
// without writing, so a new page or width is checked before it replaces a
// layout that is on screen.
class Builder final {
  public:
    Builder(Layout& out, const Page& page, const Theme& theme, float width, bool dry)
        : o_(out), p_(page), t_(theme), width_(width), dry_(dry) {}

    bool build() {
        y_ = t_.top;
        if (!dry_) {
            std::fill_n(o_.link_hit.begin(), p_.link_count(), no_hit);
            std::fill_n(o_.code_hit.begin(), p_.code_count(), no_hit);
        }
        bool first = true;
        for (uint32_t i = 0; i < p_.block_count() && !overflow_; ++i) {
            const Block b = p_.block(i);
            if (b.kind == Kind::table) {
                i = table(i, b);
                first = false;
                continue;
            }
            band_begin(uint16_t(i));
            switch (b.kind) {
            case Kind::heading:
                heading(b, first);
                break;
            case Kind::paragraph:
                begin(0, width_, y_, body);
                flow(b.first, b.count);
                y_ = end() + t_.para;
                break;
            case Kind::item:
                item(b);
                break;
            case Kind::code:
                code_block(b);
                break;
            case Kind::image:
                image(b);
                break;
            default:
                break;
            }
            band_end();
            first = false;
        }
        if (!dry_) {
            o_.run_count = runs_;
            o_.hit_count = hits_;
            o_.box_count = boxes_;
            o_.band_count = bands_;
            o_.height = y_ + t_.bottom;
        }
        return !overflow_;
    }
    Usage usage() const { return {runs_, hits_, boxes_, bands_}; }

  private:
    Face face_of(const Span& s) const { return face(t_, role_, s.style); }

    void band_begin(uint16_t block) {
        band_top_ = y_;
        band_block_ = block;
    }
    void band_end() {
        if (bands_ == band_limit) {
            overflow_ = true;
            return;
        }
        if (!dry_) {
            o_.bands[bands_] = {band_top_, y_, runs_, boxes_, hits_, band_block_};
        }
        ++bands_;
    }
    uint32_t box(Rect r, BoxKind kind, uint8_t a = 0, uint16_t b = 0) {
        if (boxes_ == box_limit) {
            overflow_ = true;
            return 0;
        }
        if (!dry_) {
            o_.boxes[boxes_] = {r, kind, a, b};
        }
        return boxes_++;
    }
    void resize(uint32_t index, float h) {
        if (!dry_ && !overflow_) {
            o_.boxes[index].r.h = h;
        }
    }
    uint16_t hit(Rect r, HitKind kind, uint16_t id, uint16_t piece) {
        if (hits_ == hit_limit) {
            overflow_ = true;
            return no_hit;
        }
        if (!dry_) {
            o_.hits[hits_] = {r, id, piece, kind};
        }
        return uint16_t(hits_++);
    }

    // Lines -----------------------------------------------------------------
    void begin(float left, float right, float top, uint8_t role, Align align = Align::start) {
        left_ = left;
        right_ = std::max(right, left + 1);
        top_ = top;
        role_ = role;
        align_ = align;
        line_ = t_.line[role];
        base_ = baseline(t_, role);
        x_ = left;
        content_ = false;
        keep_ = false;
        line_runs_ = runs_;
        line_hits_ = hits_;
        ++line_no_;
        last_span_ = UINT32_MAX;
    }
    void finish_line() {
        if (dry_ || !content_ || align_ == Align::start || overflow_) {
            return;
        }
        const float spare = right_ - left_ - (x_ - left_);
        const float dx = spare > 0 ? (align_ == Align::center ? spare * .5f : spare) : 0;
        for (uint32_t i = line_runs_; i < runs_; ++i) {
            o_.runs[i].x += dx;
        }
        for (uint32_t i = line_hits_; i < hits_; ++i) {
            o_.hits[i].r.x += dx;
        }
    }
    void newline() {
        finish_line();
        top_ += line_;
        x_ = left_;
        content_ = false;
        keep_ = false;
        line_runs_ = runs_;
        line_hits_ = hits_;
        ++line_no_;
        last_span_ = UINT32_MAX;
    }
    // Bottom of the last line, or the top when nothing was placed.
    float end() {
        finish_line();
        return content_ ? top_ + line_ : top_;
    }

    uint16_t touch(uint16_t link, float x0, float x1) {
        if (last_link_ == link && last_link_line_ == line_no_ && last_hit_ != no_hit) {
            if (!dry_) {
                Rect& r = o_.hits[last_hit_].r;
                r.w = x1 - r.x;
            }
            return last_hit_;
        }
        const uint16_t piece = pieces_[link]++;
        const uint16_t h = hit({x0, top_, x1 - x0, line_}, HitKind::link, link, piece);
        if (h != no_hit && piece == 0 && !dry_) {
            o_.link_hit[link] = h;
        }
        last_link_ = link;
        last_link_line_ = line_no_;
        last_hit_ = h;
        return h;
    }
    void emit(uint32_t index, const Span& s, size_t from, size_t to, float x0, float x1) {
        if (to == from) {
            return;
        }
        content_ = true;
        const uint16_t h = (s.style & style::link) ? touch(s.link, x0, x1) : no_hit;
        if (runs_ > line_runs_ && last_span_ == index && last_run_hit_ == h) {
            if (!dry_) {
                Run& r = o_.runs[runs_ - 1];
                r.length = uint16_t(s.offset + to - r.offset);
                r.w = x1 - r.x;
            }
            return;
        }
        if (runs_ == run_limit) {
            overflow_ = true;
            return;
        }
        if (!dry_) {
            o_.runs[runs_] = {x0,           top_ + base_, x1 - x0, uint32_t(s.offset + from),
                              uint16_t(to - from), h,     role_,   s.style};
        }
        ++runs_;
        last_span_ = index;
        last_run_hit_ = h;
    }
    // Width of the unbreakable unit at (si, bi): bytes up to the next space,
    // across span boundaries.
    float measure(uint32_t si, size_t bi, uint32_t end_span) const {
        float w = 0;
        for (; si < end_span; ++si, bi = 0) {
            const Span s = p_.span(si);
            const Face f = face_of(s);
            auto text = p_.text(s).substr(bi);
            while (!text.empty()) {
                if (text.front() == ' ') {
                    return w;
                }
                w += advance(f, next(text));
            }
        }
        return w;
    }
    void place(uint32_t& si, size_t& bi, uint32_t end_span, bool breakable) {
        while (si < end_span && !overflow_) {
            const Span s = p_.span(si);
            const auto text = p_.text(s);
            if (bi >= text.size()) {
                ++si;
                bi = 0;
                continue;
            }
            if (text[bi] == ' ') {
                return;
            }
            const Face f = face_of(s);
            size_t start = bi;
            float x0 = x_;
            while (bi < text.size() && text[bi] != ' ' && !overflow_) {
                auto rest = text.substr(bi);
                const size_t before = rest.size();
                const uint32_t cp = next(rest);
                const float a = advance(f, cp);
                if (breakable && x_ + a > right_ && (content_ || bi > start)) {
                    emit(si, s, start, bi, x0, x_);
                    newline();
                    start = bi;
                    x0 = x_;
                }
                x_ += a;
                bi += before - rest.size();
            }
            emit(si, s, start, bi, x0, x_);
        }
    }
    void flow(uint32_t first, uint32_t count, bool keep_leading = false) {
        const uint32_t end_span = first + count;
        uint32_t si = first;
        size_t bi = 0;
        float pending = 0;
        keep_ = keep_leading;
        while (!overflow_) {
            while (si < end_span) {
                const Span s = p_.span(si);
                if (bi >= s.length) {
                    ++si;
                    bi = 0;
                    continue;
                }
                if (p_.text(s)[bi] != ' ') {
                    break;
                }
                pending += advance(face_of(s), ' ');
                ++bi;
            }
            if (si >= end_span) {
                return;
            }
            if (!content_ && !keep_) {
                pending = 0;
            }
            const float w = measure(si, bi, end_span);
            if (content_ && x_ + pending + w > right_) {
                newline();
                pending = 0;
            }
            if (!content_ && x_ + pending + w > right_) {
                pending = std::max(0.f, right_ - x_ - w);
            }
            x_ += pending;
            pending = 0;
            place(si, bi, end_span, x_ + w > right_);
        }
    }

    // Blocks ----------------------------------------------------------------
    void heading(const Block& b, bool first) {
        const auto level = uint8_t(std::min<int>(b.a, 4));
        if (!first) {
            y_ += t_.above[level];
        }
        if (!dry_) {
            o_.heading_y[b.b] = y_;
        }
        begin(0, width_, y_, level);
        flow(b.first, b.count);
        y_ = end();
        if (level <= 2) {
            y_ += level == 1 ? 12.f : 8.f;
            box({0, y_, width_, 1}, BoxKind::rule);
            y_ += 1;
        }
        y_ += t_.below[level];
    }
    void item(const Block& b) {
        const bool ordered = b.a & item::ordered;
        const float indent = ordered ? t_.number : t_.indent;
        if (!(b.a & item::continued)) {
            box({0, y_, indent - 8, t_.line[body]}, ordered ? BoxKind::number : BoxKind::bullet, 0, b.b);
        }
        begin(indent, width_, y_, body);
        flow(b.first, b.count);
        y_ = std::max(end(), y_ + t_.line[body]) + ((b.a & item::last) ? t_.para : t_.item);
    }
    void code_block(const Block& b) {
        const float top = y_, pad = t_.code_pad, strip = t_.code_head;
        const uint32_t panel = box({0, top, width_, strip}, BoxKind::code, b.a, b.b);
        const float w = std::min(72.f, width_ * .3f);
        const uint16_t h = hit({width_ - w - 6, top + 5, w, strip - 10}, HitKind::copy, b.b, 0);
        if (h != no_hit && !dry_) {
            o_.code_hit[b.b] = h;
        }
        float y = top + strip + pad * .5f;
        for (uint32_t k = 0; k < b.count && !overflow_; ++k) {
            begin(pad, width_ - pad, y, code);
            flow(b.first + k, 1, true);
            y = std::max(end(), y + t_.line[code]);
        }
        y_ = y + pad * .5f;
        resize(panel, y_ - top);
        y_ += t_.para;
    }
    void image(const Block& b) {
        const float top = y_;
        const uint32_t card = box({0, top, width_, 64}, BoxKind::image, 0, b.b);
        begin(60, width_ - 16, top + 19, alt);
        flow(b.first, b.count);
        y_ = std::max(end() + 19, top + 64);
        resize(card, y_ - top);
        y_ += t_.para;
    }

    float natural(const Block& c, uint8_t role) {
        role_ = role;
        float w = 0;
        for (uint32_t k = c.first; k < uint32_t(c.first) + c.count; ++k) {
            const Span s = p_.span(k);
            const Face f = face_of(s);
            auto text = p_.text(s);
            while (!text.empty()) {
                w += advance(f, next(text));
            }
        }
        return w;
    }
    float widest(const Block& c, uint8_t role) {
        role_ = role;
        float best = 0, w = 0;
        for (uint32_t k = c.first; k < uint32_t(c.first) + c.count; ++k) {
            const Span s = p_.span(k);
            const Face f = face_of(s);
            auto text = p_.text(s);
            while (!text.empty()) {
                const uint32_t cp = next(text);
                if (cp == ' ') {
                    best = std::max(best, w);
                    w = 0;
                } else {
                    w += advance(f, cp);
                }
            }
        }
        return std::max(best, w);
    }
    // Natural column widths when they fit, then shares of the spare width
    // above each column's longest word. Narrower than that, rows become cards.
    uint32_t table(uint32_t at, const Block& t) {
        const uint32_t cols = t.a, rows = t.b, cells = cols * rows;
        const float pad = t_.cell_pad;
        std::array<float, column_limit> nat{}, low{}, w{}, x{};
        for (uint32_t c = 0; c < cells; ++c) {
            const Block cb = p_.block(at + 1 + c);
            const uint8_t role = c < cols ? head : Part::cell;
            nat[c % cols] = std::max(nat[c % cols], natural(cb, role) + 2 * pad);
            low[c % cols] = std::max(low[c % cols], widest(cb, role) + 2 * pad);
        }
        float total = 0, least = 0;
        for (uint32_t c = 0; c < cols; ++c) {
            total += nat[c];
            least += low[c];
        }
        if (least > width_) {
            stacked(at, cols, rows);
            return at + cells;
        }
        for (uint32_t c = 0; c < cols; ++c) {
            w[c] = total <= width_ ? nat[c]
                   : total > least ? low[c] + (width_ - least) * (nat[c] - low[c]) / (total - least)
                                   : low[c];
        }
        float table_w = 0;
        for (uint32_t c = 0; c < cols; ++c) {
            x[c] = table_w;
            table_w += w[c];
        }
        for (uint32_t r = 0; r < rows && !overflow_; ++r) {
            band_begin(uint16_t(at + 1 + r * cols));
            const float top = y_;
            const uint8_t role = r == 0 ? head : Part::cell;
            const uint32_t row = box({0, top, table_w, 1}, r == 0 ? BoxKind::header_row : BoxKind::row,
                                     uint8_t(r == 0));
            float bottom = top + t_.line[role] + 2 * pad * .75f;
            for (uint32_t c = 0; c < cols; ++c) {
                const Block cb = p_.block(at + 1 + r * cols + c);
                const auto align = Align(std::min<int>(cb.a & 0x7f, 2));
                begin(x[c] + pad, x[c] + w[c] - pad, top + pad * .75f, role, align);
                flow(cb.first, cb.count);
                bottom = std::max(bottom, end() + pad * .75f);
            }
            y_ = bottom;
            resize(row, bottom - top);
            band_end();
        }
        y_ += t_.para;
        return at + cells;
    }
    void stacked(uint32_t at, uint32_t cols, uint32_t rows) {
        const float pad = t_.cell_pad;
        for (uint32_t r = rows == 1 ? 0 : 1; r < rows && !overflow_; ++r) {
            band_begin(uint16_t(at + 1 + r * cols));
            const float top = y_;
            const uint32_t card = box({0, top, width_, 1}, BoxKind::card);
            float y = top + pad;
            for (uint32_t c = 0; c < cols; ++c) {
                const Block title = p_.block(at + 1 + c);
                if (r) {
                    begin(pad, width_ - pad, y, caption);
                    flow(title.first, title.count);
                    y = end();
                }
                const Block cb = p_.block(at + 1 + r * cols + c);
                begin(pad, width_ - pad, y, r ? Part::cell : head);
                flow(cb.first, cb.count);
                y = std::max(end(), y) + 6;
            }
            y_ = y - 6 + pad;
            resize(card, y_ - top);
            y_ += 10;
            band_end();
        }
        y_ += t_.para - 10;
    }

    Layout& o_;
    const Page& p_;
    const Theme& t_;
    float width_;
    bool dry_;
    uint32_t runs_ = 0, hits_ = 0, boxes_ = 0, bands_ = 0;
    bool overflow_ = false;
    std::array<uint16_t, link_limit> pieces_{};
    float y_ = 0, band_top_ = 0;
    uint16_t band_block_ = 0;
    float left_ = 0, right_ = 0, top_ = 0, x_ = 0, line_ = 0, base_ = 0;
    uint8_t role_ = body;
    Align align_ = Align::start;
    bool content_ = false, keep_ = false;
    uint32_t line_runs_ = 0, line_hits_ = 0, line_no_ = 0;
    uint32_t last_span_ = UINT32_MAX, last_link_line_ = UINT32_MAX;
    uint16_t last_link_ = no_link, last_hit_ = no_hit, last_run_hit_ = no_hit;
};

Geometry measure_frame(Viewport v) {
    Geometry g;
    const Rect s = v.safe;
    g.screen = v.screen;
    g.phone = s.w < 900;
    const float bar = g.phone ? 56.f : 60.f;
    g.header = {s.x, s.y, s.w, bar};
    const Rect rest{s.x, s.y + bar, s.w, std::max(1.f, s.h - bar)};
    if (g.phone) {
        g.side = g.content = rest;
        g.column = std::max(min_column, rest.w - 40);
        g.column_x = rest.x + std::max(0.f, (rest.w - g.column) * .5f);
    } else {
        constexpr float rail_w = 280;
        g.side = {rest.x, rest.y, rail_w, rest.h};
        g.content = {rest.x + rail_w, rest.y, rest.w - rail_w, rest.h};
        g.column = std::max(min_column, std::min(760.f, g.content.w - 96));
        g.column_x = g.content.x + std::max(0.f, (g.content.w - g.column) * .5f);
    }
    g.column = std::floor(g.column);
    g.column_x = std::floor(g.column_x);
    return g;
}

const Theme& theme_for(bool small) {
    return small ? phone : desktop;
}
uint32_t rows_for(float height) {
    return uint32_t(std::ceil(std::max(height, 1.f) / 100.f));
}
void arrow(Ui& ui, Point p, Color c) {
    ui.line({p.x - 4, p.y + 4}, {p.x + 4, p.y - 4}, 1.6f, c);
    ui.fill({p.x - 3, p.y - 5, 8, 1.6f}, c);
    ui.fill({p.x + 3.4f, p.y - 5, 1.6f, 8}, c);
}
void ring(Ui& ui, State s, Rect r) {
    if (s.focused) {
        ui.stroke(r, 2, accent);
    }
}
} // namespace

Viewport viewport(int width, int height, float density) {
    if (width <= 0 || height <= 0 || !(density >= .25f && density <= 16)) {
        return {};
    }
    float scale = std::min(density, float(width) / 320.f);
    scale = std::max(scale, float(height) / 2000.f);
    return Viewport::fit(width, height, {}, std::clamp(scale, .0625f, 64.f));
}

Fault Reader::open(size_t size, int heading) {
    const auto back = buffer();
    if (size > back.size()) {
        return Fault::size;
    }
    Page next;
    if (const auto fault = next.parse(back.first(size)); fault != Fault::none) {
        return fault;
    }
    uint32_t toc = 0;
    for (uint32_t i = 0; i < next.block_count(); ++i) {
        const Block b = next.block(i);
        toc += b.kind == Kind::heading && b.a == 2;
    }
    if (next.nav_count() + toc > entry_limit) {
        return Fault::layout;
    }
    // The narrowest column holds the most lines. Wider ones are checked again
    // when they are laid out, before replacing what is on screen.
    for (const bool small : {true, false}) {
        Builder dry(layout_, next, theme_for(small), min_column, true);
        if (!dry.build()) {
            return Fault::layout;
        }
    }
    front_ = 1 - front_;
    page_ = next;
    for (uint32_t i = 0; i < page_.block_count(); ++i) {
        const Block b = page_.block(i);
        if (b.kind == Kind::heading) {
            heading_block_[b.b] = uint16_t(i);
        }
    }
    ++generation_;
    menu_ = false;
    copied_ = -1;
    link_ = pending_ = {};
    has_target_ = false;
    content_.offset = side_.offset = 0;
    anchor_ = heading < 0 ? -1 : heading < page_.heading_count() ? heading : -1;
    scroll_ = -1;
    return Fault::none;
}

double Reader::offset() const {
    return std::clamp(content_.offset, 0., content_.max_offset());
}

Rect Reader::link_rect(uint16_t link) const {
    if (laid_ != generation_ || link >= page_.link_count()) {
        return {};
    }
    const uint16_t h = layout_.link_hit[link];
    return h < layout_.hit_count ? layout_.hits[h].r : Rect{};
}

void Reader::layout_sidebar() {
    entry_count_ = 0;
    float y = 20;
    const auto add = [&](float h, uint16_t index, EntryKind kind) {
        if (entry_count_ < entry_limit) {
            entries_[entry_count_++] = {y, h, index, kind};
        }
        y += h;
    };
    for (uint16_t n = 0; n < page_.nav_count(); ++n) {
        if (page_.nav(n).kind == 0) {
            y += n ? 16.f : 0.f;
            add(28, n, EntryKind::group);
            continue;
        }
        add(34, n, EntryKind::page);
        if (n != page_.current()) {
            continue;
        }
        for (uint16_t k = 0; k < page_.heading_count(); ++k) {
            if (page_.block(heading_block_[k]).a == 2) {
                add(30, k, EntryKind::toc);
            }
        }
    }
    side_height_ = y + 24;
}

Error Reader::prepare(Viewport v) {
    if (!page_) {
        return Error::layout;
    }
    const Geometry g = measure_frame(v);
    bool reveal_current = false;
    if (g.column != column_ || g.phone != phone_ || laid_ != generation_) {
        // Keep the reader's place: the first visible block, at the same depth.
        uint16_t block = 0;
        double depth = 0;
        const bool keep = laid_ == generation_ && layout_.band_count;
        if (keep) {
            const double top = offset();
            const auto* begin = layout_.bands.data();
            const auto* end = begin + layout_.band_count;
            const auto* band = std::partition_point(
                begin, end, [&](const Band& b) { return double(b.bottom) <= top; });
            if (band != end) {
                block = band->block;
                depth = std::max(0., top - double(band->top));
            }
        }
        const Theme& t = theme_for(g.phone);
        Builder dry(layout_, page_, t, g.column, true);
        if (!dry.build()) {
            return Error::layout;
        }
        Builder real(layout_, page_, t, g.column, false);
        (void)real.build();
        ++layouts_;
        column_ = g.column;
        phone_ = g.phone;
        const bool fresh = laid_ != generation_;
        laid_ = generation_;
        layout_sidebar();
        if (keep && !fresh) {
            const auto* begin = layout_.bands.data();
            const auto* end = begin + layout_.band_count;
            const auto* band =
                std::partition_point(begin, end, [&](const Band& b) { return b.block < block; });
            if (band != end) {
                content_.offset =
                    double(band->top) + std::min(depth, double(band->bottom - band->top));
            }
        }
        reveal_current = fresh;
    }
    if (!g.phone) {
        menu_ = false;
    }
    geo_ = g;
    content_.viewport = g.content;
    content_.columns = 1;
    content_.cell_height = 100;
    content_.gap = 0;
    content_.count = rows_for(layout_.height);
    side_.viewport = g.side;
    side_.columns = 1;
    side_.cell_height = 100;
    side_.gap = 0;
    side_.count = rows_for(side_height_);
    if (reveal_current) {
        side_.offset = 0;
        reveal_entry(EntryKind::page, page_.current());
    }
    if (anchor_ >= 0 && anchor_ < page_.heading_count()) {
        content_.offset = double(layout_.heading_y[size_t(anchor_)]) - 16;
        reveal_entry(EntryKind::toc, uint16_t(anchor_));
    }
    anchor_ = -1;
    if (scroll_ >= 0) {
        content_.offset = scroll_;
        scroll_ = -1;
    }
    content_.offset = std::clamp(content_.offset, 0., content_.max_offset());
    side_.offset = std::clamp(side_.offset, 0., side_.max_offset());
    if (has_target_) {
        has_target_ = false;
        Id id;
        const uint32_t i = target_index_;
        switch (target_) {
        case Target::link:
            if (i < page_.link_count() && layout_.link_hit[i] < layout_.hit_count) {
                reveal(layout_.link_hit[i]);
                id = hit_name(layout_.hits[layout_.link_hit[i]]);
            }
            break;
        case Target::copy:
            if (i < page_.code_count()) {
                reveal(layout_.code_hit[i]);
                id.put("docs.copy.").num(i);
            }
            break;
        case Target::nav:
            if (i < page_.nav_count() && page_.nav(i).kind == 1) {
                menu_ = g.phone;
                reveal_entry(EntryKind::page, uint16_t(i));
                id.put("docs.nav.").num(i);
            }
            break;
        case Target::toc:
            if (i < page_.heading_count() && page_.block(heading_block_[i]).a == 2) {
                menu_ = g.phone;
                reveal_entry(EntryKind::toc, uint16_t(i));
                id.put("docs.toc.").num(i);
            }
            break;
        case Target::home:
            id.put("site.home");
            break;
        case Target::lab:
            id.put(g.phone ? "" : "site.lab");
            break;
        case Target::github:
            id.put("site.github");
            break;
        case Target::menu:
            id.put(g.phone ? "docs.menu" : "");
            break;
        }
        if (target_ == Target::link || target_ == Target::copy) {
            menu_ = false;
        }
        pending_ = id.name();
    }
    return Error::ok;
}

void Reader::reveal(uint32_t index) {
    if (index >= layout_.hit_count) {
        return;
    }
    const Rect r = layout_.hits[index].r;
    const double view = content_.viewport.h, margin = std::min(48., view * .2);
    double off = content_.offset;
    if (double(r.y) < off + margin) {
        off = double(r.y) - margin;
    } else if (double(r.bottom()) > off + view - margin) {
        off = double(r.bottom()) - view + margin;
    }
    content_.offset = std::clamp(off, 0., content_.max_offset());
}

void Reader::reveal_entry(EntryKind kind, uint16_t index) {
    for (uint32_t i = 0; i < entry_count_; ++i) {
        const Entry& e = entries_[i];
        if (e.kind == kind && e.index == index) {
            const double view = side_.viewport.h;
            double off = side_.offset;
            if (double(e.y) < off + 8) {
                off = double(e.y) - 8;
            } else if (double(e.y + e.h) > off + view - 8) {
                off = double(e.y + e.h) - view + 8;
            }
            side_.count = rows_for(side_height_);
            side_.offset = std::clamp(off, 0., std::max(0., side_.max_offset()));
            return;
        }
    }
}

void Reader::focus(Target target, uint32_t index) {
    has_target_ = true;
    target_ = target;
    target_index_ = index;
}

void Reader::anchor(int heading) {
    menu_ = false;
    if (heading < 0) {
        content_.offset = 0;
        anchor_ = -1;
        return;
    }
    anchor_ = heading;
}

bool Reader::intent(Name name) {
    const auto k = name.view();
    if (k == "docs.menu") {
        menu_ = !menu_;
        return true;
    }
    uint32_t heading = 0;
    if (number(k, "docs.toc.", heading, nullptr) && heading < page_.heading_count()) {
        anchor(int(heading));
    }
    if (k.starts_with("docs.") || k == "site.home" || k == "site.github" || k == "site.lab") {
        link_ = name;
        return true;
    }
    return false;
}

bool Reader::key(Key k) {
    if (!page_ || laid_ != generation_) {
        return false;
    }
    if (k == Key::escape) {
        const bool open = menu_;
        menu_ = false;
        return open;
    }
    Grid& g = shows_content() ? content_ : side_;
    const double page = std::max(double(line_step), double(g.viewport.h) - 64);
    const double before = g.offset;
    const double delta = k == Key::page_up     ? -page
                         : k == Key::page_down ? page
                         : k == Key::home      ? -g.max_offset() - 1
                                               : g.max_offset() + 1;
    g.offset = std::clamp(g.offset + delta, 0., g.max_offset());
    return g.offset != before;
}

bool Reader::tab(Ui& ui, bool forward) {
    const auto focused = ui.focused();
    const auto id = focused.view();
    uint32_t n = 0;
    std::string_view rest;
    uint32_t at = UINT32_MAX;
    if (number(id, "docs.link.", n, &rest) && n < page_.link_count()) {
        at = layout_.link_hit[n];
        uint32_t piece = 0;
        if (!rest.empty() && number(rest, ".", piece, nullptr) && piece >= 2) {
            at += piece - 1;
        }
    } else if (number(id, "docs.copy.", n, nullptr) && n < page_.code_count()) {
        at = layout_.code_hit[n];
    }
    if (at >= layout_.hit_count) {
        return false;
    }
    for (uint32_t k = at;;) {
        if (forward ? k + 1 >= layout_.hit_count : k == 0) {
            return false;
        }
        k = forward ? k + 1 : k - 1;
        const Hit& h = layout_.hits[k];
        if (h.kind == HitKind::copy || h.piece == 0) {
            reveal(k);
            pending_ = hit_name(h).name();
            return true;
        }
    }
}

bool Reader::intercept(Ui& ui, Event e) {
    if (!page_ || laid_ != generation_) {
        return false;
    }
    const bool content = shows_content(), side = shows_sidebar();
    switch (e.kind) {
    case EventKind::wheel:
        if (side && side_.viewport.contains(e.position)) {
            return ui.scroll(side_, e);
        }
        return content && ui.scroll(content_, e);
    case EventKind::move:
    case EventKind::up:
        return (side && ui.scroll(side_, e)) || (content && ui.scroll(content_, e));
    case EventKind::above:
    case EventKind::below: {
        const Name focused = ui.focused();
        const auto id = focused.view();
        if (!content || id.starts_with("docs.nav.") || id.starts_with("docs.toc.")) {
            return false;
        }
        content_.offset = std::clamp(
            content_.offset + double(e.kind == EventKind::below ? line_step : -line_step), 0.,
            content_.max_offset());
        return true;
    }
    case EventKind::next:
    case EventKind::previous:
        return content && tab(ui, e.kind == EventKind::next);
    default:
        return false;
    }
}

Error Reader::render(Ui& ui, Viewport v) {
    if (const auto e = prepare(v); e != Error::ok) {
        return e;
    }
    const Name request = pending_;
    const auto error = compose(ui, v, 2, atlas::white, [&] { paint(ui); }, request.view());
    if (error == Error::ok) {
        pending_ = {};
    }
    return error;
}

void Reader::paint(Ui& ui) const {
    ui.fill(geo_.screen, background);
    // Content registers first, so focus that scrolls away settles on the
    // first visible link instead of the header.
    if (shows_content()) {
        paint_content(ui);
    }
    if (shows_sidebar()) {
        paint_sidebar(ui);
    }
    paint_header(ui);
}

void Reader::paint_content(Ui& ui) const {
    const Geometry& g = geo_;
    const Theme& t = theme_for(phone_);
    const Layout& o = layout_;
    const Clip clip(ui, g.content);
    const double off = offset();
    const float top = float(off), bottom = float(off) + g.content.h;
    const float ox = g.column_x, oy = g.content.y - float(off);
    const auto* begin = o.bands.data();
    const auto* end = begin + o.band_count;
    const auto* first = std::partition_point(begin, end, [&](const Band& b) { return b.bottom <= top; });
    const auto* last = first;
    while (last != end && last->top < bottom) {
        ++last;
    }
    if (first == last) {
        return;
    }
    const auto band_start = [&](const Band* b, auto field) {
        return b == begin ? 0u : (b - 1)->*field;
    };
    const uint32_t h0 = band_start(first, &Band::hits), hit_end = (last - 1)->hits;
    std::array<State, control_limit> states{};
    std::array<char, label_bytes + 1> text{};
    for (uint32_t h = h0; h < hit_end; ++h) {
        const Hit& hit = o.hits[h];
        const Rect r = hit.r.shifted(ox, oy);
        if (r.bottom() <= g.content.y || r.y >= g.content.bottom()) {
            continue;
        }
        const Id id = hit_name(hit);
        std::string_view name = "Copy code";
        if (hit.kind == HitKind::link) {
            const uint16_t s = page_.link_span(hit.id);
            const size_t n = label(page_, s, uint16_t(page_.span_count() - s), hit.id, text);
            name = n ? std::string_view(text.data(), n) : "Link";
        }
        const State st = ui.control(id.view(), name, r);
        if (h - h0 < states.size()) {
            states[h - h0] = st;
        }
    }
    const auto state = [&](uint16_t h) {
        return h != no_hit && h >= h0 && h - h0 < states.size() ? states[h - h0] : State{};
    };

    for (const Band* b = first; b != last; ++b) {
        for (uint32_t i = band_start(b, &Band::boxes); i < b->boxes; ++i) {
            const Box& box = o.boxes[i];
            const Rect r = box.r.shifted(ox, oy);
            switch (box.kind) {
            case BoxKind::rule:
                ui.fill(r, edge);
                break;
            case BoxKind::bullet: {
                const Point c{r.right() - 9, r.y + t.line[body] * .5f};
                ui.polygon({{{c.x, c.y - 3.2f}, {c.x + 3.2f, c.y}, {c.x, c.y + 3.2f}, {c.x - 3.2f, c.y}}},
                           muted, muted);
                break;
            }
            case BoxKind::number: {
                Id n;
                n.num(box.b).put(".");
                rift::label(ui, atlas::body, n.view(), r, {t.size[body], muted, Align::end});
                break;
            }
            case BoxKind::code:
                ui.fill(r, code_fill);
                ui.stroke(r, 1, code_edge);
                ui.fill({r.x, r.y + t.code_head, r.w, 1}, code_edge);
                rift::label(ui, atlas::body, languages[box.a], {r.x + t.code_pad, r.y, r.w * .6f, t.code_head},
                            {t.size[caption], muted, Align::start, .6f});
                break;
            case BoxKind::header_row:
                ui.fill(r, head_fill);
                ui.fill({r.x, r.y, r.w, 1}, edge);
                [[fallthrough]];
            case BoxKind::row:
                ui.fill({r.x, r.bottom() - 1, r.w, 1}, edge);
                ui.fill({r.x, r.y, 1, r.h}, edge);
                ui.fill({r.right() - 1, r.y, 1, r.h}, edge);
                break;
            case BoxKind::card:
                ui.fill(r, code_fill);
                ui.stroke(r, 1, edge);
                break;
            case BoxKind::image: {
                ui.fill(r, code_fill);
                ui.stroke(r, 1, edge);
                const Rect frame{r.x + 16, r.y + r.h * .5f - 12, 30, 24};
                ui.stroke(frame, 1.5f, muted);
                ui.polygon({{{frame.x + 5, frame.bottom() - 5},
                             {frame.x + 12, frame.y + 9},
                             {frame.x + 18, frame.bottom() - 5},
                             {frame.x + 18, frame.bottom() - 5}}},
                           muted, muted);
                ui.fill({frame.right() - 9, frame.y + 5, 4, 4}, muted);
                break;
            }
            }
        }
        for (uint32_t i = band_start(b, &Band::runs); i < b->runs; ++i) {
            const Run& run = o.runs[i];
            const Face f = face(t, run.role, run.style);
            const float base = oy + run.baseline;
            if (base - t.line[run.role] > g.content.bottom() || base + t.line[run.role] < g.content.y) {
                continue;
            }
            const State s = state(run.hit);
            const float x = ox + run.x;
            if ((run.style & style::code) && run.role != code) {
                const float h = f.size * 1.45f;
                ui.fill({x - 3, base - f.font->cap_height() * f.scale() * .5f - h * .5f, run.w + 6, h}, chip);
            }
            glyphs(ui, f, page_.text(run.offset, run.length), x, base, ink(run.role, run.style, s));
            if ((run.style & style::link) && (s.hot || s.pressed || s.focused)) {
                ui.fill({x, base + 3, run.w, 1.2f}, s.focused ? accent : bright);
            }
        }
        for (uint32_t h = band_start(b, &Band::hits); h < b->hits; ++h) {
            const Hit& hit = o.hits[h];
            const Rect r = hit.r.shifted(ox, oy);
            const State s = state(uint16_t(h));
            if (hit.kind == HitKind::copy) {
                if (s.hot || s.pressed) {
                    ui.fill(r, hover_fill);
                }
                ui.stroke(r, 1, code_edge);
                const bool done = copied_ == int(hit.id);
                rift::label(ui, atlas::body, done ? "Copied" : "Copy", r,
                            {t.size[caption], done ? accent : s.hot ? bright : muted, Align::center});
            }
            ring(ui, s, r.inset(-2));
        }
    }
    const double max = content_.max_offset();
    if (max > 0) {
        const float total = float(max) + g.content.h;
        const float h = std::max(32.f, g.content.h * g.content.h / total);
        const float y = g.content.y + (g.content.h - h) * float(off / max);
        ui.fill({g.content.right() - 6, y, 3, h}, thumb);
    }
}

void Reader::paint_sidebar(Ui& ui) const {
    const Geometry& g = geo_;
    ui.fill(g.side, rail);
    if (!g.phone) {
        ui.fill({g.side.right() - 1, g.side.y, 1, g.side.h}, edge);
    }
    const Clip clip(ui, g.side);
    const double off = std::clamp(side_.offset, 0., side_.max_offset());
    const float top = float(off), bottom = top + g.side.h;
    const float inset = g.phone ? std::max(16.f, (g.side.w - 560) * .5f) : 16.f;
    std::array<char, label_bytes + 1> text{};
    for (uint32_t i = 0; i < entry_count_; ++i) {
        const Entry& e = entries_[i];
        if (e.y + e.h <= top || e.y >= bottom) {
            continue;
        }
        const Rect r{g.side.x + inset, g.side.y + e.y - top, g.side.w - inset * 2, e.h};
        if (e.kind == EntryKind::group) {
            const Nav n = page_.nav(e.index);
            rift::label(ui, atlas::strong, page_.text(n), r.inset({10, 6, 0, 0}),
                        {12.5f, muted, Align::start, .8f});
            continue;
        }
        Id id;
        std::string_view name;
        bool current = false;
        if (e.kind == EntryKind::page) {
            id.put("docs.nav.").num(e.index);
            name = page_.text(page_.nav(e.index));
            current = e.index == page_.current();
        } else {
            id.put("docs.toc.").num(e.index);
            const Block b = page_.block(heading_block_[e.index]);
            const size_t n = label(page_, b.first, b.count, no_link, text);
            name = n ? std::string_view(text.data(), n) : "Section";
        }
        const State s = ui.control(id.view(), name, r, Role::tab, true, current);
        if (current) {
            ui.fill(r, current_fill);
            ui.fill({r.x, r.y + 6, 3, r.h - 12}, accent);
        } else if (s.hot || s.pressed) {
            ui.fill(r, hover_fill);
        }
        const bool toc = e.kind == EntryKind::toc;
        const Color c = current || s.hot ? bright : toc ? muted : prose;
        rift::label(ui, current ? atlas::strong : atlas::body, name, r.inset({toc ? 24.f : 12.f, 0, 8, 0}),
                    {toc ? 14.f : 15.5f, c});
        ring(ui, s, r);
    }
}

void Reader::paint_header(Ui& ui) const {
    const Geometry& g = geo_;
    const Rect h = g.header;
    ui.fill(h, header_fill);
    ui.fill({h.x, h.bottom() - 1, h.w, 1}, edge);
    float x = h.x + (g.phone ? 8.f : 24.f);
    if (g.phone) {
        const Rect r{x, h.y + 6, 44, 44};
        const State s = ui.control("docs.menu", menu_ ? "Close the documentation menu" : "Open the documentation menu",
                                   r, Role::toggle, true, menu_);
        const Color c = s.hot || menu_ ? accent : bright;
        const Point m = r.center();
        if (menu_) {
            ui.line({m.x - 8, m.y - 8}, {m.x + 8, m.y + 8}, 2, c);
            ui.line({m.x - 8, m.y + 8}, {m.x + 8, m.y - 8}, 2, c);
        } else {
            for (const float dy : {-6.f, 0.f, 6.f}) {
                ui.fill({m.x - 9, m.y + dy - 1, 18, 2}, c);
            }
        }
        ring(ui, s, r);
        x += 50;
    }
    {
        const Rect r{x, h.y + 8, g.phone ? 112.f : 150.f, h.h - 16};
        const State s = ui.control("site.home", "Rift home", r);
        const Color c = s.hot ? accent : bright;
        rift::label(ui, atlas::heading, "Rift", {r.x + 4, r.y, 60, r.h}, {g.phone ? 24.f : 26.f, c});
        rift::label(ui, atlas::body, "Docs", {r.x + (g.phone ? 56.f : 62.f), r.y + 1, 60, r.h},
                    {g.phone ? 16.f : 17.f, muted});
        ring(ui, s, r);
    }
    float right = h.right() - (g.phone ? 8.f : 24.f);
    const auto link = [&](const char* id, const char* purpose, std::string_view text, float w) {
        const Rect r{right - w, h.y + 8, w, h.h - 16};
        const State s = ui.control(id, purpose, r);
        const Color c = s.hot ? accent : prose;
        rift::label(ui, atlas::body, text, r.inset({8, 0, 22, 0}), {15.5f, c, Align::end});
        arrow(ui, {r.right() - 12, r.center().y}, c);
        ring(ui, s, r);
        right -= w + 4;
    };
    link("site.github", "Rift on GitHub", "GitHub", 96);
    if (!g.phone) {
        link("site.lab", "Open the performance lab", "Performance lab", 168);
    }
}
} // namespace reader
