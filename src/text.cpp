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
const Glyph& Font::glyph(uint32_t code) const {
    static constexpr Glyph missing{};
    if (!fallback_) {
        return missing;
    }
    if (code >= 32 && code - 32 < glyphs_.size() && glyphs_[code - 32].scalar == code) {
        return glyphs_[code - 32];
    }
    auto it = std::lower_bound(glyphs_.begin(), glyphs_.end(), code,
                               [](const Glyph& g, uint32_t value) { return g.scalar < value; });
    return it != glyphs_.end() && it->scalar == code ? *it : *fallback_;
}
Image Font::image(const Glyph& g) const {
    return {page_,
            {g.x * inverse_width_, g.y * inverse_height_, g.width * inverse_width_,
             g.height * inverse_height_}};
}
Metrics measure(const Font& font, std::string_view text, Type type) {
    if (!font) {
        return {Error::font, 0, 0};
    }
    if (!(type.size > 0 && type.size <= 1024) || !(type.tracking >= 0 && type.tracking <= 1024) ||
        text.size() > text_limit) {
        return {Error::text, 0, 0};
    }
    const float scale = font.scale(type.size);
    float width = 0;
    uint32_t count = 0;
    while (!text.empty()) {
        const auto code = detail::next(text);
        if (!detail::printable(code)) {
            return {Error::text, 0, 0};
        }
        if (count != 0) {
            width += type.tracking;
        }
        width += float(font.glyph(code).advance) * scale;
        ++count;
    }
    return {Error::ok, width, count};
}

void label(Ui& ui, const Font& font, std::string_view text, Rect box, Type type) {
    if (ui.error() != Error::ok) {
        return;
    }
    if (!valid(box)) {
        return ui.reject(Error::geometry);
    }
    const auto metrics = measure(font, text, type);
    if (metrics.error != Error::ok) {
        return ui.reject(metrics.error);
    }
    if (text.empty() || box.empty()) {
        return;
    }
    const float scale = font.scale(type.size);
    const bool truncated = metrics.width > box.w;
    float width = metrics.width;
    const auto& dots = font.glyph(0x2026);
    if (truncated) {
        const float end = dots.advance * scale;
        if (end > box.w) {
            return;
        }
        auto rest = text;
        width = end;
        size_t bytes = 0;
        while (!rest.empty()) {
            const auto& g = font.glyph(detail::next(rest));
            const float next = width + g.advance * scale + type.tracking;
            if (next > box.w) {
                break;
            }
            width = next;
            bytes = text.size() - rest.size();
        }
        text = text.substr(0, bytes);
    }
    float x = box.x;
    if (type.align == Align::center) {
        x += (box.w - width) * .5f;
    }
    if (type.align == Align::end) {
        x += box.w - width;
    }
    const float baseline = box.center().y + font.cap_height() * scale * .5f;
    const auto emit = [&](const Glyph& g) {
        if (g.width && g.height) {
            ui.image({x + g.left * scale, baseline - g.top * scale, g.width * scale, g.height * scale},
                     font.image(g), type.color);
        }
        x += g.advance * scale + type.tracking;
    };
    while (!text.empty()) {
        emit(font.glyph(detail::next(text)));
    }
    if (truncated) {
        emit(dots);
    }
}
} // namespace rift
