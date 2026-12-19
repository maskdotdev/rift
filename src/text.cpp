#include "utf8.hpp"
#include <rift/text.hpp>

#include <algorithm>
#include <cassert>

namespace rift {
Font::Font(std::span<const Glyph> glyphs, uint16_t page, int width, int height, int em, int cap) {
    if (page == 0 || page > page_limit || width < 1 || height < 1 || width > 16384 || height > 16384 ||
        em < 1 || em > 1024 || cap < 1 || cap > em * 2 || glyphs.empty() || glyphs.size() > 65536) {
        return;
    }
    uint32_t previous = 0;
    const Glyph* fallback = nullptr;
    for (const Glyph& g : glyphs) {
        if (g.scalar <= previous || g.scalar > 0x10ffff || (g.scalar >= 0xd800 && g.scalar <= 0xdfff) ||
            g.x + g.width > width || g.y + g.height > height || g.advance < 0) {
            return;
        }
        previous = g.scalar;
        if (g.scalar == '?') {
            fallback = &g;
        }
    }
    if (!fallback) {
        return;
    }
    glyphs_ = glyphs;
    fallback_ = fallback;
    page_ = page;
    inverse_em_ = 1.f / float(em);
    inverse_width_ = 1.f / float(width);
    inverse_height_ = 1.f / float(height);
    cap_height_ = float(cap);
}
const Glyph& Font::missing_glyph() {
    static constexpr Glyph missing{};
    return missing;
}
const Glyph& Font::glyph_slow(uint32_t code) const {
    auto it = std::lower_bound(glyphs_.begin(), glyphs_.end(), code,
                               [](const Glyph& g, uint32_t value) { return g.scalar < value; });
    return it != glyphs_.end() && it->scalar == code ? *it : *fallback_;
}

Metrics measure(const Font& font, std::string_view text, Type type) {
    if (!font) {
        return {Error::font, 0, 0};
    }
    if (!(type.size > 0 && type.size <= 1024) || !(type.tracking >= 0 && type.tracking <= 1024) ||
        type.align < Align::start || type.align > Align::end || text.size() > text_limit) {
        return {Error::text, 0, 0};
    }
    const float scale = font.scale(type.size);
    float width = 0;
    uint32_t count = 0;
    const char* p = text.data();
    const char* const end = p + text.size();
    while (p < end) {
        uint32_t code = uint8_t(*p);
        if (code < 0x80) {
            if (code < 32 || code == 127) {
                return {Error::text, 0, 0};
            }
            ++p;
        } else {
            std::string_view rest(p, size_t(end - p));
            code = detail::next(rest);
            if (!detail::printable(code)) {
                return {Error::text, 0, 0};
            }
            p = rest.data();
        }
        if (count != 0) {
            width += type.tracking;
        }
        width += float(font.glyph(code).advance) * scale;
        ++count;
    }
    return {Error::ok, width, count};
}

namespace {
struct Line {
    std::string_view bytes;
    float width;
    bool dots = false;
};

Line fit(const Font& font, Type type, Line line, float limit, bool more) {
    if (line.width <= limit && !more) {
        return line;
    }
    const float scale = font.scale(type.size);
    Line result{{}, font.glyph(0x2026).advance * scale, true};
    if (result.width > limit) {
        return {{}, 0, false};
    }
    auto rest = line.bytes;
    while (!rest.empty()) {
        const auto& g = font.glyph(detail::next(rest));
        const float width = result.width + g.advance * scale + type.tracking;
        if (width > limit) {
            break;
        }
        result.width = width;
        result.bytes = line.bytes.substr(0, line.bytes.size() - rest.size());
    }
    return result;
}

void draw(Ui& ui, const Font& font, Line line, Rect box, Type type) {
    const float scale = font.scale(type.size);
    float x = box.x;
    if (type.align == Align::center) {
        x += (box.w - line.width) * .5f;
    }
    if (type.align == Align::end) {
        x += box.w - line.width;
    }
    const float baseline = box.center().y + font.cap_height() * scale * .5f;
    const auto emit = [&](const Glyph& g) {
        if (g.width && g.height) {
            ui.image({x + g.left * scale, baseline - g.top * scale, g.width * scale, g.height * scale},
                     font.image(g), type.color);
        }
        x += g.advance * scale + type.tracking;
    };
    const char* p = line.bytes.data();
    const char* const end = p + line.bytes.size();
    while (p < end) {
        uint32_t code = uint8_t(*p);
        if (code < 0x80) {
            ++p;
        } else {
            std::string_view rest(p, size_t(end - p));
            code = detail::next(rest);
            p = rest.data();
        }
        emit(font.glyph(code));
    }
    if (line.dots) {
        emit(font.glyph(0x2026));
    }
}

void skip_spaces(std::string_view& text) {
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
}

// Caller supplies a validated hard line with no leading or trailing spaces.
// Retain the last word boundary. Only the word that crosses the edge is revisited.
Line take_line(const Font& font, Type type, std::string_view& text, float limit) {
    auto rest = text;
    Line word{{}, 0}, used{{}, 0};
    const float scale = font.scale(type.size);
    while (!rest.empty()) {
        const auto code = detail::next(rest);
        if (code == ' ' && !used.bytes.empty() && used.bytes.back() != ' ') {
            word = used;
        }
        const float tracking = used.bytes.empty() ? 0 : type.tracking;
        const float next = used.width + tracking + font.glyph(code).advance * scale;
        if (next > limit && !used.bytes.empty()) {
            if (!word.bytes.empty()) {
                used = word;
            }
            break;
        }
        used = {text.substr(0, text.size() - rest.size()), next};
        if (next > limit) {
            break; // Even a clipped first scalar consumes input.
        }
    }
    text.remove_prefix(used.bytes.size());
    skip_spaces(text);
    return used;
}

ParagraphMetrics layout(Ui* ui, const Font& font, std::string_view text, Rect box, Type type,
                        float line_height) {
    if (!valid(box)) {
        return {Error::geometry};
    }
    if (!(line_height >= 1 && line_height <= 4096)) {
        return {Error::layout};
    }
    const auto error = measure(font, {}, type).error;
    if (error != Error::ok || text.size() > text_limit) {
        return {error == Error::ok ? Error::text : error};
    }
    // Validate the complete input before writing any quads. A clipped string
    // must not fail later just because a different viewport reveals more of it.
    auto check = text;
    while (!check.empty()) {
        const auto cp = detail::next(check);
        if (cp == '\r' && check.starts_with('\n')) {
            continue;
        }
        if (cp != '\n' && !detail::printable(cp)) {
            return {Error::text};
        }
    }
    ParagraphMetrics out;
    if (text.empty()) {
        return out;
    }
    if (box.w == 0 || box.h < line_height) {
        out.truncated = true;
        return out;
    }
    // Every iteration takes a scalar or consumes a hard break. Empty hard
    // lines count, including the line after a final newline.
    for (;;) {
        const auto end = text.find('\n');
        const bool hard_break = end != text.npos;
        auto segment = text.substr(0, end);
        skip_spaces(segment);
        while (!segment.empty() && (segment.back() == '\r' || segment.back() == ' ')) {
            segment.remove_suffix(1);
        }
        do {
            const auto raw = take_line(font, type, segment, box.w);
            const bool full = float(out.lines + 2) * line_height > box.h;
            const bool more = full && (!segment.empty() || hard_break);
            const auto line = fit(font, type, raw, box.w, more);
            out.truncated |= more || raw.width > box.w;
            out.width = std::max(out.width, line.width);
            if (ui) {
                draw(*ui, font, line, {box.x, box.y + out.height, box.w, line_height}, type);
                if (ui->error() != Error::ok) {
                    return {ui->error()};
                }
            }
            ++out.lines;
            out.height = float(out.lines) * line_height;
            if (full) {
                return out;
            }
        } while (!segment.empty());
        if (!hard_break) {
            return out;
        }
        text.remove_prefix(end + 1);
    }
}
} // namespace

void label(Ui& ui, const Font& font, std::string_view text, Rect box, Type type) {
    if (ui.error() != Error::ok) [[unlikely]] {
        return;
    }
    if (!valid(box)) [[unlikely]] {
        return ui.reject(Error::geometry);
    }
    if (!font) [[unlikely]] {
        return ui.reject(Error::font);
    }
    if (!(type.size > 0 && type.size <= 1024) || !(type.tracking >= 0 && type.tracking <= 1024) ||
        type.align < Align::start || type.align > Align::end || text.size() > text_limit) [[unlikely]] {
        return ui.reject(Error::text);
    }
    if (text.empty()) {
        return;
    }
    if (box.empty()) {
        if (!detail::single_line(text)) {
            ui.reject(Error::text);
        }
        return;
    }
    constexpr size_t fast_cap = 128;
    if (text.size() <= fast_cap) {
        const float scale = font.scale(type.size);
        std::array<const Glyph*, fast_cap> buf;
        size_t count = 0;
        float width = 0;
        const char* p = text.data();
        const char* const end = p + text.size();
        while (p < end) {
            uint32_t code = uint8_t(*p);
            if (code < 0x80) [[likely]] {
                if (code < 32 || code == 127) [[unlikely]] {
                    return ui.reject(Error::text);
                }
                ++p;
            } else {
                std::string_view rest(p, size_t(end - p));
                code = detail::next(rest);
                if (!detail::printable(code)) [[unlikely]] {
                    return ui.reject(Error::text);
                }
                p = rest.data();
            }
            const Glyph& g = font.glyph(code);
            buf[count] = &g;
            if (count != 0) {
                width += type.tracking;
            }
            width += float(g.advance) * scale;
            ++count;
        }
        size_t draw_count = count;
        bool dots = false;
        const Glyph* ellipsis = nullptr;
        if (width > box.w) [[unlikely]] {
            ellipsis = &font.glyph(0x2026);
            float fit_w = ellipsis->advance * scale;
            if (fit_w > box.w) {
                return;
            }
            draw_count = 0;
            while (draw_count < count) {
                const float next_w = fit_w + buf[draw_count]->advance * scale + type.tracking;
                if (next_w > box.w) {
                    break;
                }
                fit_w = next_w;
                ++draw_count;
            }
            width = fit_w;
            dots = true;
        }
        float x = box.x;
        if (type.align == Align::center) {
            x += (box.w - width) * .5f;
        } else if (type.align == Align::end) {
            x += box.w - width;
        }
        const float baseline = box.center().y + font.cap_height() * scale * .5f;
        for (size_t i = 0; i < draw_count; ++i) {
            const Glyph& g = *buf[i];
            if (g.width && g.height) {
                ui.image({x + g.left * scale, baseline - g.top * scale, g.width * scale,
                          g.height * scale},
                         font.image(g), type.color);
            }
            x += g.advance * scale + type.tracking;
        }
        if (dots) {
            const Glyph& g = *ellipsis;
            if (g.width && g.height) {
                ui.image({x + g.left * scale, baseline - g.top * scale, g.width * scale,
                          g.height * scale},
                         font.image(g), type.color);
            }
        }
        return;
    }
    const auto metrics = measure(font, text, type);
    if (metrics.error != Error::ok) {
        return ui.reject(metrics.error);
    }
    draw(ui, font, fit(font, type, {text, metrics.width}, box.w, false), box, type);
}

ParagraphMetrics measure_paragraph(const Font& font, std::string_view text, Rect box, Type type,
                                   float line_height) {
    return layout(nullptr, font, text, box, type, line_height);
}
ParagraphMetrics paragraph(Ui& ui, const Font& font, std::string_view text, Rect box, Type type,
                           float line_height) {
    Clip clip(ui, box);
    if (ui.error() != Error::ok) {
        return {ui.error()};
    }
    const auto out = layout(&ui, font, text, box, type, line_height);
    if (out.error != Error::ok) {
        ui.reject(out.error);
    }
    return out;
}
} // namespace rift
