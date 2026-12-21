#include "view.hpp"
#include "art.hpp"
#include "lesson.hpp"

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
constexpr const char* actions[]{"",
                                "Choose Reef",
                                "Travel",
                                "Rewind trip",
                                "Cast Fire",
                                "Rewind spell",
                                "Show impact at 318 ms",
                                "Show flames at 601 ms",
                                "Pause halfway"};
static_assert(std::size(actions) == size_t(Action::halfway) + 1);

// Roles index the type scale. Headings use their level as the role.
enum Part : uint8_t { body, h1, h2, h3, h4, code, cell, head, caption, alt, title, role_count };

struct Theme {
    std::array<float, role_count> size, line;
    std::array<float, 5> above, below; // By heading level, 1-4.
    float para, item, indent, number, code_pad, code_head, cell_pad, top, bottom;
};
constexpr Theme desktop{{18, 48, 29, 21, 18, 15, 16, 16, 14, 16, 86},
                        {29, 56, 38, 29, 27, 23, 25, 25, 21, 26, 94},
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
constexpr Theme phone{{16.5f, 32, 24, 18, 16, 13.5f, 14.5f, 14.5f, 12.5f, 15, 53},
                      {26, 38, 31, 26, 24, 20.5f, 22, 22, 19, 24, 56},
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
    if (role == title || role == h1) {
        return {&atlas::display, s};
    }
    if (role == code) {
        return {&atlas::mono, s};
    }
    if (bits & style::code) {
        return {&atlas::mono, s * (role >= h1 && role <= h4 ? .86f : .88f)};
    }
    if (role == h2) {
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
    if (role == title || role == h1) {
        return rgb(0xfff5d8);
    }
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
// Use the same byte, advance and baseline for painting and choosing a target.
// Geometry for links and copying never moves with the ink.
template <class Emit> void glyphs(const Page& page, const Run& run, const Theme& t, Emit emit) {
    const auto f = face(t, run.role, run.style);
    const float k = f.scale();
    float x = run.x;
    auto text = page.text(run.offset, run.length);
    while (!text.empty()) {
        const auto byte = run.offset + run.length - uint32_t(text.size());
        const Glyph& g = f.font->glyph(next(text));
        if (g.width && g.height) {
            const Rect r{x + float(g.left) * k, run.baseline - float(g.top) * k, float(g.width) * k,
                         float(g.height) * k};
            emit(byte, r, f.font->image(g));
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
            o_.demo = o_.dial = o_.lesson = o_.trace = o_.fire_word = {};
            o_.lesson_heading = UINT32_MAX;
            std::fill_n(o_.link_hit.begin(), p_.link_count(), no_hit);
            std::fill_n(o_.code_hit.begin(), p_.code_count(), no_hit);
        }
        bool first = true;
        uint32_t heading_run = UINT32_MAX;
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
                heading_run = runs_;
                if (p_.demo() == Demo::waystone && i + 2 < p_.block_count() &&
                    p_.block(i + 2).kind == Kind::lesson) {
                    // Keep the actual heading as text. Give it headroom for
                    // an uncropped burst when linking directly to the lesson.
                    y_ += 10;
                    const bool small = width_ < 500;
                    const Rect r{0, y_, width_, small ? 164.f : 218.f};
                    if (!dry_) {
                        o_.heading_y[b.b] = y_;
                        o_.dial = r;
                    }
                    box(r, BoxKind::dial);
                    begin(0, width_, r.bottom() - t_.line[h1] - (small ? 26.f : 38.f), h1);
                    flow(b.first, b.count);
                    y_ = std::max(r.bottom(), end()) + t_.below[h2];
                } else {
                    heading(b, first);
                }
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
            case Kind::demo:
                if (p_.demo() != Demo::intro) {
                    example();
                }
                break;
            case Kind::lesson: {
                const Rect r{0, y_, width_, Lesson::height(width_)};
                if (!dry_) {
                    o_.lesson = r;
                    o_.lesson_heading = heading_run;
                }
                box(r, BoxKind::lesson);
                y_ += r.h + t_.para + 6;
                break;
            }
            case Kind::trace: {
                const Rect r{0, y_, width_, Playground::check_height(width_)};
                if (!dry_) {
                    o_.trace = r;
                }
                box(r, BoxKind::trace);
                y_ += r.h + t_.para;
                break;
            }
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
        if (!dry_ && h != no_hit && s.action == Action::fire) {
            o_.fire_word = o_.hits[h].r;
        }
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
    // Keep a short action like "318 ms" on one line and in one focus stop.
    // Long prose links still wrap, and oversized units can split in place().
    static bool breaks(const Span& span, char c) { return c == ' ' && span.action == Action::none; }
    float measure(uint32_t si, size_t bi, uint32_t end_span) const {
        float w = 0;
        for (; si < end_span; ++si, bi = 0) {
            const Span s = p_.span(si);
            const Face f = face_of(s);
            auto text = p_.text(s).substr(bi);
            while (!text.empty()) {
                if (breaks(s, text.front())) {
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
            if (breaks(s, text[bi])) {
                return;
            }
            const Face f = face_of(s);
            size_t start = bi;
            float x0 = x_;
            while (bi < text.size() && !breaks(s, text[bi]) && !overflow_) {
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
                if (!breaks(s, p_.text(s)[bi])) {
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
    void example() {
        const Rect r{0, y_, width_, Playground::height(p_.demo(), width_)};
        if (!dry_) {
            o_.demo = r;
        }
        box(r, BoxKind::demo);
        y_ += r.h + (p_.demo() == Demo::intro ? 0 : t_.para + 6);
    }
    void heading(const Block& b, bool first) {
        const auto level = uint8_t(std::min<int>(b.a, 4));
        if (!first) {
            y_ += t_.above[level];
        }
        if (!dry_) {
            o_.heading_y[b.b] = y_;
        }
        if (first && level == 1 && p_.demo() == Demo::intro) {
            const bool small = width_ < 510;
            begin(small ? 17.f : 32.f, width_ - 8, y_ + (small ? 35.f : 58.f), title);
            flow(b.first, b.count);
            example();
            return;
        }
        if (first && level == 1) {
            const float top = y_ - 16;
            const auto panel = box({0, top, width_, 1}, BoxKind::chapter);
            begin(0, width_, y_ + 28, h1);
            flow(b.first, b.count);
            y_ = end() + 14;
            resize(panel, y_ - top);
            y_ += t_.below[level];
            return;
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
        const uint16_t h = hit({width_ - w - 6, top + 3, w, strip - 6}, HitKind::copy, b.b, 0);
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
        const float top = y_, height = std::min(342.f, width_ * .53f);
        const Rect r{0, top, width_, height};
        box(r, BoxKind::image, b.a, b.b);
        const auto h = hit(r, HitKind::link, b.b, pieces_[b.b]++);
        if (h != no_hit && !dry_) {
            o_.link_hit[b.b] = h;
        }
        begin(6, width_ - 22, top + height + 6, alt);
        flow(b.first, b.count);
        y_ = end() + t_.para;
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

// Across chapters the same moonlit ruin moves behind the heading. The
// left veil keeps a fixed contrast floor, including at narrow widths.
void chapter(Ui& ui, Rect r, const Page& page, bool small) {
    const Clip region(ui, r);
    uint16_t group = page.current();
    while (group && page.nav(group).kind) {
        --group;
    }
    const bool has_group = page.nav(group).kind == 0;
    const auto name = has_group ? page.text(page.nav(group)) : std::string_view{"Rift"};
    const auto number = uint32_t(page.current() - group) + (has_group ? 0u : 1u);
    const float z = std::max(r.h / 177, small ? .87f : 1.22f);
    const float left = r.right() - 308 * z;
    ui.image({left, r.center().y - 87 * z, 394 * z, 197 * z}, art::tile(0, 10, 394, 197));
    const auto dark = rgb(0x07101c, 254);
    const auto veil = rgb(0x07101c, uint8_t(small ? 114 : 30));
    ui.polygon({{{left, r.y}, {left, r.bottom()}, {r.right(), r.bottom()}, {r.right(), r.y}}}, dark,
               veil);
    ui.gradient(r, rgb(0x07101c, 37), rgb(0x07101c, 164));
    const float y = r.y + 25;
    art::star(ui, {r.x + 8, y}, 7, art::gold);
    Id caption;
    for (char c : name) {
        if (c >= 'a' && c <= 'z') {
            c = char(c - 'a' + 'A');
        }
        caption.put({&c, 1});
    }
    caption.put(number < 10 ? "  /  0" : "  /  ").num(number);
    rift::label(ui, atlas::strong, caption.view(), {r.x + 24, y - 13, r.w - 36, 26},
                {small ? 12.f : 13.f, art::gold, Align::start, 1.6f});
    const float end = r.bottom() - 2;
    ui.fill({r.x, end, r.w, 1}, rgb(0x425166));
    ui.fill({r.x, end, 35, 1}, art::gold);
    art::diamond(ui, {r.x + 38, end}, 3.5f, art::gold);
}

Geometry measure_frame(Viewport v) {
    Geometry g;
    const Rect s = v.safe;
    g.screen = v.screen;
    g.scale = v.scale;
    g.phone = s.w < 900;
    const float bar = g.phone ? 56.f : 60.f;
    g.header = {s.x, s.y, s.w, bar};
    const Rect rest{s.x, s.y + bar, s.w, std::max(1.f, s.h - bar)};
    if (g.phone) {
        g.content = rest;
        g.side = rest.inset({0, 48, 0, 0});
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
    art::focus(ui, s, r);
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
    aiming_ = false;
    steering_ = Spell::count;
    spells_ = {};
    book_ = false;
    drag_ = {};
    pictures_ = {};
    demo_.open(page_.demo(), reduced_);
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
        const bool keep = laid_ == generation_ && layout_.band_count && offset() > 0;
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
        reposition_spells();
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
    if (geo_.content != g.content) {
        steering_ = Spell::count;
        book_ = false;
        drag_ = {};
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
    if (inline_spells() || menu_) {
        book_ = false;
    }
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
            if (g.phone) {
                menu_ = true;
            }
            id.put("site.lab");
            break;
        case Target::github:
            if (g.phone) {
                menu_ = true;
            }
            id.put("site.github");
            break;
        case Target::menu:
            id.put(g.phone ? "docs.menu" : "");
            break;
        case Target::search:
            id.put("docs.search");
            break;
        case Target::text:
            id.put("docs.text");
            break;
        case Target::spell:
            if (i < std::size(runes)) {
                menu_ = false;
                if (i != size_t(Spell::rewind)) {
                    if (!layout_.lesson.empty() && !book_) {
                        // When arriving by keyboard, keep both the sentence
                        // and its example in view if the screen can fit them.
                        const auto box = layout_.lesson;
                        if (box.h + 96 <= g.content.h) {
                            const auto h = layout_.lesson_heading;
                            if (h < layout_.run_count) {
                                const auto& run = layout_.runs[h];
                                const float y = run.baseline - theme_for(g.phone).line[run.role];
                                if (box.bottom() - y + 32 <= g.content.h && y < offset()) {
                                    content_.offset = std::max(0., double(y) - 16);
                                }
                            }
                            reveal(box);
                        } else {
                            reveal(Lesson::rune(box, i));
                        }
                    } else if (!inline_spells()) {
                        book_ = true;
                    }
                }
                id.put(runes[i].id);
            }
            break;
        case Target::book:
            if (!inline_spells()) {
                id.put("docs.spells");
            }
            break;
        case Target::lesson:
            if (!layout_.lesson.empty() && i < std::size(Lesson::ids)) {
                menu_ = book_ = false;
                if (i == 3) {
                    if (layout_.dial.empty()) {
                        break;
                    }
                    reveal(Lesson::face(layout_.dial));
                } else {
                    reveal(Lesson::control(layout_.lesson, i));
                }
                id.put(Lesson::ids[i]);
            }
            break;
        case Target::trace:
            if (!layout_.trace.empty() && i < std::size(Playground::check_ids)) {
                menu_ = book_ = false;
                auto box = layout_.trace;
                if (box.h + 96 > g.content.h) {
                    box.y += 44 + (box.w < 510 ? 48 * float(i) : 0);
                    box.h = 44;
                }
                reveal(box);
                id.put(Playground::check_ids[i]);
            }
            break;
        case Target::demo:
            if (const auto name = demo_.target(i); !name.empty()) {
                menu_ = false;
                const auto box = layout_.demo;
                if (box.h + 96 <= g.content.h) {
                    reveal(box);
                } else {
                    reveal(demo_.focus_area(box, i));
                }
                id.put(name);
            }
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
    reveal(layout_.hits[index].r);
}
void Reader::reveal(Rect r) {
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
    if (target != Target::spell || index != uint32_t(steering_)) {
        steering_ = Spell::count;
    }
    has_target_ = true;
    target_ = target;
    target_index_ = index;
}

void Reader::anchor(int heading) {
    steering_ = Spell::count;
    has_target_ = false;
    menu_ = book_ = false;
    if (heading < 0) {
        content_.offset = 0;
        anchor_ = -1;
        return;
    }
    anchor_ = heading;
}

bool Reader::inline_spells() const {
    if (layout_.lesson.empty()) {
        return false;
    }
    const auto r = Lesson::rune(layout_.lesson, 0);
    return r.bottom() > offset() && r.y < offset() + geo_.content.h;
}

void Reader::seek(uint32_t ms) {
    if (!shows_content() || layout_.lesson.empty()) {
        return;
    }
    if (!spells_.count()) {
        cast(Spell::fire);
    }
    spells_.seek(ms);
}
void Reader::scrub(float x) {
    const auto t = Lesson::control(layout_.lesson, 2);
    const float f = std::clamp((x - geo_.column_x - t.x) / t.w, 0.f, 1.f);
    seek(uint32_t(std::round(f * float(spells_.end()))));
}

bool Reader::shows_demo() const {
    const auto box = layout_.demo.shifted(geo_.column_x, geo_.content.y - float(offset()));
    return shows_content() && !intersect(box, geo_.content).empty();
}
bool Reader::animating() const {
    // The trip's progress is also visible on the header clock when the map
    // has scrolled away. A looping FX scene can sleep when it is offscreen.
    return shows_content() &&
           (spells_.animating() || (demo_.animating() && (demo_.traveling() || shows_demo())));
}
void Reader::advance(uint32_t ms) {
    if (!shows_content()) {
        return;
    }
    if (demo_.traveling() || shows_demo()) {
        demo_.advance(ms);
    }
    spells_.advance(ms);
}
void Reader::reduce_motion(bool reduced) {
    reduced_ = reduced;
    if (reduced) {
        demo_.reduce_motion();
        spells_.settle();
    }
}
void Reader::picture(unsigned i, float aspect) {
    if (i < pictures_.size() && aspect >= .01f && aspect <= 100) {
        pictures_[i] = aspect;
    }
}

void Reader::reposition_spells() {
    const auto& t = theme_for(phone_);
    for (auto& h : spells_.strikes()) {
        for (uint32_t i = 0; i < layout_.run_count; ++i) {
            const Run& run = layout_.runs[i];
            if (h.byte < run.offset || h.byte >= run.offset + run.length) {
                continue;
            }
            glyphs(page_, run, t, [&](uint32_t byte, Rect r, Image) {
                if (byte == h.byte) {
                    h.at = r.center();
                }
            });
            break;
        }
    }
}

void Reader::reveal_spell() {
    const Rect r = layout_.dial;
    if (r.empty() || (offset() <= r.y && r.bottom() <= offset() + geo_.content.h)) {
        return;
    }
    // Give the flame room even when the reader scrolled to the explanation
    // below it. In a very short viewport, keep the baseline on screen.
    const float top = std::max(r.y - 16, r.bottom() - geo_.content.h);
    content_.offset = std::clamp(double(top), 0., content_.max_offset());
}

Reader::Landing Reader::landing(const Point* at, bool lesson) const {
    const float top = float(offset()), bottom = top + geo_.content.h;
    const auto& t = theme_for(phone_);
    // A key or button cast seeks a different spot on each stroke. A direct
    // pointer cast snaps to the closest letter on the page, never a link.
    constexpr Point pattern[]{{.26f, .23f}, {.62f, .48f}, {.34f, .70f}, {.72f, .31f},
                              {.15f, .54f}, {.56f, .77f}, {.42f, .38f}, {.80f, .61f}};
    const auto pick = pattern[spells_.count() % std::size(pattern)];
    const Point aim = at ? Point{at->x - geo_.column_x, at->y - geo_.content.y + top}
                         : Point{pick.x * geo_.column, top + pick.y * geo_.content.h};
    float best = 1e30f;
    uint32_t anchor = UINT32_MAX;
    Point hit{};
    const auto* begin = layout_.bands.data();
    const auto* end = begin + layout_.band_count;
    const auto* band = std::partition_point(begin, end, [&](const Band& b) { return b.bottom <= top; });
    uint32_t i = band == begin ? 0u : (band - 1)->runs;
    while (band != end && band->top < bottom) {
        ++band;
    }
    const auto stop = band == begin ? 0u : (band - 1)->runs;
    for (; i < stop; ++i) {
        const auto& run = layout_.runs[i];
        if (run.hit != no_hit || run.baseline < top || run.baseline > bottom + t.line[run.role]) {
            continue;
        }
        const bool heading = run.role == h1 || run.role == title || i == layout_.lesson_heading;
        glyphs(page_, run, t, [&](uint32_t byte, Rect r, Image) {
            const Point p = r.center();
            if (p.y < top || p.y > bottom) {
                return;
            }
            const bool target_heading = !at && heading && (lesson || !spells_.count());
            const float dx = (target_heading ? run.x + run.w * .5f : aim.x) - p.x;
            const float dy = (target_heading ? run.baseline - t.size[run.role] * .35f : aim.y) - p.y;
            const float score = dx * dx + dy * dy * 2 -
                                (target_heading ? (i == layout_.lesson_heading ? 2e7f : 1e7f) : 0.f);
            if (score < best) {
                best = score;
                anchor = byte;
                hit = p;
            }
        });
    }
    // A short landscape viewport may contain nothing but an illustration.
    // Allow a burst at the requested point without moving the reader.
    return {anchor == UINT32_MAX ? aim : hit, anchor};
}

void Reader::cast(Spell spell, const Point* at, Spells::Source source) {
    if (!shows_content() || spells_.rewinding() || spells_.full()) {
        return;
    }
    const bool lesson = source == Spells::Source::word || source == Spells::Source::dial ||
                        source == Spells::Source::rune;
    if (lesson) {
        reveal_spell();
    }
    const auto spot = landing(at, lesson);
    const bool wand =
        page_.demo() == Demo::intro && shows_demo() &&
        geo_.content.contains(Playground::wand(
            layout_.demo.shifted(geo_.column_x, geo_.content.y - float(offset())), geo_.scale));
    if (source == Spells::Source::margin) {
        if (wand) {
            source = Spells::Source::wand;
        } else if (inline_spells()) {
            source = Spells::Source::rune;
        }
    }
    spells_.cast(spell, spot.at, spot.byte, reduced_, source, at && spot.byte != UINT32_MAX);
    if (copied_ == -3) {
        copied_ = -1;
    }
    book_ = false;
}

const char* Reader::action_label(uint32_t link) const {
    if (link >= page_.link_count()) {
        return "";
    }
    return actions[size_t(page_.span(page_.link_span(uint16_t(link))).action)];
}

bool Reader::activate(Action action) {
    switch (action) {
    case Action::halfway:
        if (!shows_demo()) {
            reveal(layout_.demo);
        }
        demo_.halfway();
        return true;
    case Action::reef:
    case Action::travel:
        if (!shows_demo()) {
            reveal(layout_.demo);
        }
        return demo_.intent(action == Action::reef ? "demo.reef" : "demo.travel", reduced_);
    case Action::return_trip:
        if (!shows_demo()) {
            reveal(layout_.demo);
        }
        demo_.rewind_trip(reduced_);
        return true;
    case Action::fire:
        cast(Spell::fire, nullptr, Spells::Source::word);
        return true;
    case Action::rewind:
        spells_.rewind(reduced_);
        return true;
    case Action::impact:
    case Action::flames: {
        // The words refer specifically to Inferno on this heading. A cast
        // elsewhere on the page must not send the reader to an empty frame.
        reveal_spell();
        const uint32_t age = action == Action::impact ? timing(Spell::fire).impact_ms : 601u;
        const auto strikes = spells_.strikes();
        for (size_t i = strikes.size(); i; --i) {
            const auto& strike = strikes[i - 1];
            if (strike.spell == Spell::fire && layout_.dial.contains(strike.at)) {
                spells_.seek(strike.birth + age, i - 1);
                return true;
            }
        }
        const auto start = spells_.time();
        const auto before = spells_.count();
        cast(Spell::fire, nullptr, Spells::Source::word);
        if (spells_.count() > before) {
            spells_.seek(start + age);
        }
        return true;
    }
    case Action::none:
        return false;
    }
    return false;
}

bool Reader::steer(Ui& ui, EventKind direction) {
    if (ui.pointer_active() || spells_.full() || spells_.rewinding() || !shows_content()) {
        return false;
    }
    if (steering_ == Spell::count) {
        if (direction != EventKind::above) {
            return false;
        }
        const Name focused = ui.focused();
        for (size_t i = 0; i < size_t(Spell::rewind); ++i) {
            if (focused.view() == runes[i].id && ui.focus(runes[i].id)) {
                steering_ = Spell(i);
                cursor_ = geo_.content.center();
                return true;
            }
        }
        return false;
    }
    const auto r = geo_.content;
    const float step = theme_for(phone_).line[body];
    if (direction == EventKind::left) {
        cursor_.x -= step;
    }
    if (direction == EventKind::right) {
        cursor_.x += step;
    }
    if (direction == EventKind::above) {
        cursor_.y -= step;
    }
    if (direction == EventKind::below) {
        cursor_.y += step;
    }
    cursor_.x = std::clamp(cursor_.x, geo_.column_x, geo_.column_x + geo_.column);
    cursor_.y = std::clamp(cursor_.y, r.y, r.bottom());
    return true;
}

bool Reader::intent(Name name) {
    const auto k = name.view();
    uint32_t link = 0;
    std::string_view piece;
    if (number(k, "docs.link.", link, &piece) && link < page_.link_count()) {
        const auto action = page_.span(page_.link_span(uint16_t(link))).action;
        if (action != Action::none) {
            return activate(action);
        }
    }
    if (k == "docs.spells") {
        book_ = !book_;
        if (book_) {
            pending_ = Id{}.put(runes[size_t(spells_.selected())].id).name();
        }
        return true;
    }
    if (k == "spell.rewind") {
        steering_ = Spell::count;
        book_ = false;
        if (spells_.count()) {
            spells_.rewind(reduced_);
        } else {
            demo_.rewind_trip(reduced_);
        }
        return true;
    }
    if (k == "lesson.play") {
        if (!spells_.count()) {
            cast(Spell::fire);
            if (reduced_) {
                spells_.play();
            }
        } else {
            spells_.play();
        }
        return true;
    }
    if (k == "lesson.dial") {
        if (spells_.count()) {
            spells_.rewind(reduced_);
        } else {
            cast(Spell::fire, nullptr, Spells::Source::dial);
        }
        return true;
    }
    if (k == "lesson.time") {
        return true;
    }
    if (k == "lesson.copy") {
        if (spells_.animating()) {
            spells_.seek(spells_.time());
        }
        link_ = name;
        return true;
    }
    if (k.starts_with("trace.")) {
        return demo_.intent(k, reduced_);
    }
    if (k == "spell.aim") {
        if (spells_.count() && aiming_) {
            cast(spells_.selected(), &aim_);
        }
        aiming_ = false;
        return true;
    }
    for (size_t i = 0; i < size_t(Spell::rewind); ++i) {
        if (k == runes[i].id) {
            const auto* aim = steering_ == Spell(i) ? &cursor_ : nullptr;
            const bool first = !aim && !spells_.count() && !layout_.dial.empty() && inline_spells();
            cast(Spell(i), aim, first ? Spells::Source::rune : Spells::Source::margin);
            steering_ = Spell::count;
            return true;
        }
    }
    if (k.starts_with("demo.") && shows_demo()) {
        if (k == "demo.copy" && demo_.code()) {
            link_ = name;
            return true;
        }
        if (copied_ == -2) {
            copied_ = -1;
        }
        return demo_.intent(k, reduced_);
    }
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
        const bool open = menu_ || book_ || steering_ != Spell::count;
        book_ = false;
        steering_ = Spell::count;
        menu_ = false;
        return open;
    }
    steering_ = Spell::count;
    book_ = false;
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

// The clock accepts a tap or a relative turn, so grabbing the hand never
// jumps to a different age. A full rotation always advances the same time.
// Only the contact that owns the published control can adjust the clock.
bool Reader::drag(Ui& ui, Event e) {
    if (e.kind == EventKind::cancel || !valid(e.position)) {
        drag_ = {};
        return false;
    }
    if (e.kind == EventKind::down && !ui.pointer_active()) {
        drag_ = {};
        const auto* hit = ui.view().hit(e.position);
        const auto id = hit ? hit->name.view() : std::string_view{};
        if (book_ && id != "docs.spells" && !id.starts_with("spell.")) {
            book_ = false;
        }
        if (id == "lesson.time" || id == "lesson.dial") {
            const auto mode = id == "lesson.time" ? Drag::slider : Drag::clock;
            drag_ = {mode, e.pointer, e.touch_device, e.position, 0};
            if (mode == Drag::slider) {
                scrub(e.position.x);
            }
        }
        return false; // Let Ui capture the contact.
    }
    if (drag_.mode == Drag::none || e.pointer != drag_.pointer || e.touch_device != drag_.touch ||
        (e.kind != EventKind::move && e.kind != EventKind::up)) {
        return false;
    }
    if (drag_.mode == Drag::slider) {
        if (ui.captured().view() != "lesson.time") {
            return false;
        }
        scrub(e.position.x);
        if (e.kind == EventKind::move) {
            return true;
        }
        drag_ = {};
        return false; // The slider has no tap action, so let Ui release.
    }
    if (ui.captured().view() != "lesson.dial") {
        return false;
    }
    if (drag_.mode == Drag::clock) {
        if (std::abs(e.position.x - drag_.last.x) < 6 && std::abs(e.position.y - drag_.last.y) < 6) {
            if (e.kind == EventKind::up) {
                drag_ = {};
            }
            return false; // A tap plays or rewinds the spell.
        }
        drag_.mode = Drag::turning;
        drag_.time = float(spells_.time());
    }
    const auto center =
        Lesson::face(layout_.dial.shifted(geo_.column_x, geo_.content.y - float(offset()))).center();
    const auto angle = [&](Point p) { return std::atan2(p.y - center.y, p.x - center.x); };
    const auto on_face = [&](Point p) {
        return std::abs(p.x - center.x) + std::abs(p.y - center.y) > 12;
    };
    if (on_face(e.position) && on_face(drag_.last)) {
        constexpr float tau = 6.28318530718f;
        const float turn = std::remainder(angle(e.position) - angle(drag_.last), tau);
        drag_.time = std::clamp(drag_.time + turn * Lesson::turn_ms / tau, 0.f, float(spells_.end()));
        seek(uint32_t(std::round(drag_.time)));
    }
    drag_.last = e.position;
    if (e.kind == EventKind::up) {
        ui.cancel(); // A turn must never also activate the face.
        drag_ = {};
    }
    return true;
}

bool Reader::intercept(Ui& ui, Event e) {
    if (!page_ || laid_ != generation_) {
        return false;
    }
    const bool content = shows_content(), side = shows_sidebar();
    if (drag(ui, e)) {
        return true;
    }
    if (content && ui.focused().view() == "lesson.time" && !ui.pointer_active() &&
        (e.kind == EventKind::left || e.kind == EventKind::right)) {
        const auto now = spells_.time();
        seek(e.kind == EventKind::left ? now - std::min(now, 25u) : now + 25);
        return true;
    }
    if (e.kind == EventKind::wheel) {
        book_ = false;
    }
    if (e.kind >= EventKind::left && e.kind <= EventKind::below) {
        if (steer(ui, e.kind)) {
            return true;
        }
    } else if (e.kind != EventKind::accept) {
        steering_ = Spell::count;
    }
    switch (e.kind) {
    case EventKind::down:
        if (!ui.pointer_active()) {
            aim_ = e.position;
            aiming_ = content && spells_.count() && geo_.content.contains(aim_);
        }
        return false;
    case EventKind::cancel:
        aiming_ = false;
        return false;
    case EventKind::accept:
        aiming_ = ui.focused().view() == "spell.aim" && !ui.pointer_active();
        if (aiming_) {
            aim_ = geo_.content.center();
        }
        return false;
    case EventKind::wheel:
        if (side && side_.viewport.contains(e.position)) {
            return ui.scroll(side_, e);
        }
        return content && ui.scroll(content_, e);
    case EventKind::move:
    case EventKind::up:
        if (std::abs(aim_.x - e.position.x) >= 6 || std::abs(aim_.y - e.position.y) >= 6) {
            aiming_ = false;
        }
        return (side && ui.scroll(side_, e)) || (content && ui.scroll(content_, e));
    case EventKind::above:
    case EventKind::below: {
        const Name focused = ui.focused();
        const auto id = focused.view();
        if (!content || id.starts_with("docs.nav.") || id.starts_with("docs.toc.") ||
            id.starts_with("spell.") || id.starts_with("demo.") || id.starts_with("lesson.") ||
            id.starts_with("trace.")) {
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
    const auto error =
        compose(ui, v, 3 + picture_limit, atlas::white, [&] { paint(ui); }, request.view());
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
    if (book_ && shows_content() && !inline_spells()) {
        const float width = std::min(414.f, geo_.content.w - 16);
        const Rect palette{geo_.content.right() - width - 8, geo_.content.y + 4, width, 82};
        ui.fill(palette.inset(-4), rgb(0x030915, 210));
        ui.fill(palette, header_fill);
        Lesson::choices(ui, palette, spells_);
        ui.stroke(palette, 1, art::border);
    }
}

void Reader::paint_content(Ui& ui) const {
    const Geometry& g = geo_;
    const Theme& t = theme_for(phone_);
    const Layout& o = layout_;
    const Clip clip(ui, g.content);
    State aiming{};
    if (spells_.count() && !spells_.full() && !spells_.rewinding()) {
        aiming = ui.control("spell.aim", "Cast again on the article", g.content, Role::target);
    }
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
            if (page_.span(s).action != Action::none) {
                name = action_label(hit.id);
            }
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
            case BoxKind::chapter:
                chapter(ui, r, page_, phone_);
                break;
            case BoxKind::rule:
                ui.fill(r, edge);
                ui.fill({r.x, r.y, 24, 1}, accent);
                art::diamond(ui, {r.x + 26, r.y + .5f}, 2.5f, accent);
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
                const float ratio = pictures_[box.a];
                if (ratio > 0) {
                    const float w = std::min(r.w, r.h * ratio);
                    ui.image(centered(r.center(), w, w / ratio), {uint16_t(4 + box.a)});
                } else {
                    rift::label(ui, atlas::body, "Open illustration", r, {16, accent, Align::center});
                }
                const auto s = state(o.link_hit[box.b]);
                ui.stroke(r, 1, s.hot ? accent : edge);
                arrow(ui, {r.right() - 10, r.bottom() + 18}, muted);
                break;
            }
            case BoxKind::demo:
                if (page_.demo() == Demo::intro) {
                    Playground::cover(ui, r, g.scale, spells_);
                } else {
                    demo_.paint(ui, r, g.scale, copied_ == -2);
                }
                break;
            case BoxKind::lesson:
                Lesson::paint(ui, r, spells_, copied_ == -3);
                break;
            case BoxKind::dial:
                Lesson::dial(ui, r, spells_);
                break;
            case BoxKind::trace:
                demo_.check(ui, r);
                break;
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
                ui.fill({x, base - f.font->cap_height() * f.scale() * .5f - h * .5f, run.w, h}, chip);
            }
            const auto action = run.hit != no_hit
                                    ? page_.span(page_.link_span(o.hits[run.hit].id)).action
                                    : Action::none;
            const bool timestamp =
                action == Action::impact || action == Action::flames || action == Action::halfway;
            const auto color = action == Action::fire && !s.hot ? rgb(runes[0].color)
                               : timestamp && !s.hot            ? art::gold
                                                                : ink(run.role, run.style, s);
            glyphs(page_, run, t, [&](uint32_t byte, Rect r, Image image) {
                if (spells_.count() && run.hit == no_hit) {
                    const float floor = run.role == title                          ? o.demo.bottom()
                                        : i == o.lesson_heading && !o.dial.empty() ? o.dial.bottom()
                                                                                   : b->bottom;
                    const float drop = floor - r.center().y - std::max(r.w, r.h) * .56f - 3;
                    const auto pose = spells_.pose(r.center(), byte, color, drop);
                    ui.sprite(r.shifted(ox + pose.delta.x, oy + pose.delta.y), image, {pose.angle},
                              pose.ink);
                } else {
                    ui.image(r.shifted(ox, oy), image, color);
                }
            });
            if (action != Action::none) {
                ui.fill({x, base + 3, run.w, s.hot || s.pressed ? 2.f : 1.f}, color);
            } else if ((run.style & style::link) && (s.hot || s.pressed || s.focused)) {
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
    spells_.effects(ui, {ox, oy}, g.content, g.scale, Playground::wand(o.demo.shifted(ox, oy), g.scale),
                    o.lesson.shifted(ox, oy), o.fire_word.shifted(ox, oy).center(),
                    Lesson::face(o.dial.shifted(ox, oy)).center());
    if (steering_ != Spell::count) {
        const Point target = landing(&cursor_).at;
        Spells::sight(ui, cursor_, {ox + target.x, oy + target.y}, steering_, g.content);
    } else if (aiming.focused) {
        ring(ui, aiming, g.content.inset(3));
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
            art::diamond(ui, {r.x + 11, r.center().y + 2}, 3, art::gold);
            rift::label(ui, atlas::strong, page_.text(n), r.inset({24, 4, 0, 0}),
                        {14, art::gold, Align::start, .8f});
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
        if (toc) {
            ui.fill({r.x + 13, r.y, 1, r.h}, art::border);
        }
        const Color c = current ? accent : s.hot ? bright : toc ? art::dim : prose;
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
    const float home_w = h.w < 380 ? 30.f : h.w < 555 ? 85.f : 132.f;
    {
        const float w = home_w;
        const Rect r{x, h.y + 6, w, h.h - 12};
        const State s = ui.control("site.home", "Rift home", r);
        const Color c = s.hot ? accent : bright;
        const Point a{r.x + 1, h.center().y};
        for (const float dx : {0.f, 11.f}) {
            const Color paint = dx == 0 ? accent : c;
            ui.line({a.x + dx, a.y + 11}, {a.x + dx + 9, a.y - 11}, 7, paint);
        }
        if (w > 50) {
            rift::label(ui, atlas::display, "Rift", {r.x + 31, r.y, 55, r.h}, {29, c});
        }
        if (w >= 120) {
            rift::label(ui, atlas::body, "Docs", {r.x + 85, r.y + 1, w - 85, r.h}, {17, muted});
        }
        ring(ui, s, r);
    }
    float right = h.right() - (g.phone ? 8.f : 24.f);
    const auto link = [&](const char* id, const char* purpose, std::string_view text, float w,
                          float y) {
        const Rect r{right - w, y, w, 44};
        const State s = ui.control(id, purpose, r);
        const Color c = s.hot ? accent : prose;
        rift::label(ui, atlas::body, text, r.inset({8, 0, 22, 0}), {16, c, Align::end});
        arrow(ui, {r.right() - 12, r.center().y}, c);
        ring(ui, s, r);
        right -= w + 10;
    };
    if (!g.phone) {
        link("site.github", "Rift on GitHub", "GitHub", 91, h.y + 8);
        link("site.lab", "Open the performance lab", "Performance lab", 148, h.y + 8);
    }
    // The only persistent game action is the time spell. When the inline
    // example scrolls away, the book lets you keep casting at this passage.
    if (shows_content()) {
        const bool show_book = !inline_spells();
        const bool compact = h.w < 550;
        const float w = h.w < 396 && show_book ? 88.f : 98.f;
        const Rect clock{right - w, h.center().y - 21, w, 42};
        Lesson::rewind(ui, clock, spells_, demo_.can_rewind(), demo_.trip());
        right = clock.x - 4;
        if (show_book) {
            const float bw = compact ? 41.f : 94.f;
            const Rect r{right - bw, h.center().y - 21, bw, 42};
            const auto st = ui.control("docs.spells", "Spells", r, Role::toggle, true, book_);
            if (st.hot || book_) {
                ui.fill(r, hover_fill);
            }
            const Point p{r.x + 19, r.center().y};
            if (spells_.count()) {
                ui.image(centered(p, 29, 29), art::icon(runes[size_t(spells_.selected())].effect));
            } else {
                ui.line({p.x - 7, p.y + 8}, {p.x + 4, p.y - 3}, 3, art::gold);
                art::star(ui, {p.x + 4, p.y - 4}, 7, art::gold);
                art::star(ui, {p.x - 7, p.y - 6}, 3, art::paper);
                art::star(ui, {p.x + 8, p.y + 6}, 3, art::paper);
            }
            if (!compact) {
                label(ui, atlas::strong, "Spells", {r.x + 37, r.y, 56, r.h},
                      {16, st.hot ? accent : bright});
            }
            ring(ui, st, r);
            right = r.x - 3;
        }
    }
    const float tw = h.w < 505 ? 40.f : 89.f;
    const Rect text{right - tw, h.center().y - 21, tw, 42};
    const auto toggle = ui.control("docs.text", "Text view", text);
    if (toggle.hot) {
        ui.fill(text, hover_fill);
    }
    rift::label(ui, atlas::strong, tw < 80 ? "Aa" : "Text view", text,
                {tw < 80 ? 19.f : 16.f, toggle.hot ? accent : bright, Align::center});
    ring(ui, toggle, text);
    const float available = text.x - (x + home_w) - 12;
    const float width = available < 112 ? 40.f : std::min(300.f, available);
    const Rect search{g.phone ? text.x - 4 - width : std::min(text.x - width - 8, h.w * .27f),
                      h.center().y - 19, width, 38};
    const auto s = ui.control("docs.search", "Search documentation", search);
    ui.fill(search, s.hot ? hover_fill : rgb(0x101d30));
    ui.stroke(search, 1, s.hot ? accent : art::border);
    const Point glass{search.x + (width < 95 ? width * .5f - 2 : 19), search.center().y - 2};
    const auto lens = [&](int i) {
        const float a = float(i) * .5235987756f;
        return Point{glass.x + 6 * std::cos(a), glass.y + 6 * std::sin(a)};
    };
    for (int i = 0; i < 12; ++i) {
        ui.line(lens(i), lens(i + 1), 1.7f, prose);
    }
    ui.line({glass.x + 4, glass.y + 4}, {glass.x + 10, glass.y + 10}, 2, prose);
    if (width > 95) {
        rift::label(ui, atlas::body, width > 190 ? "Search documentation" : "Search",
                    search.inset({37, 0, 6, 0}), {15, prose});
    }
    if (!g.phone && width > 220) {
        const Rect keycap{search.right() - 32, search.y + 7, 24, 24};
        ui.stroke(keycap, 1, muted);
        rift::label(ui, atlas::mono, "/", keycap, {14, bright, Align::center});
    }
    ring(ui, s, search);
    if (g.phone && menu_) {
        right = h.center().x + 121;
        link("site.github", "Rift on GitHub", "GitHub", 91, h.bottom() + 2);
        link("site.lab", "Open the performance lab", "Performance lab", 148, h.bottom() + 2);
    }
}
} // namespace reader
