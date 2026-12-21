#pragma once
#include <rift/ui.hpp>

namespace rift {

// Bitmap metrics in atlas pixels. Bearing Y runs up from the baseline.
// Tables are immutable, sorted by scalar, and must outlive the Font.
struct Glyph {
    uint32_t scalar;
    uint16_t x, y, width, height;
    int16_t left, top, advance;
};
// A bitmap font on one atlas page. A table that fails validation leaves an
// empty font that converts to false. Missing scalars draw as '?'.
// See docs/api.md#fonts-and-text.
class Font final {
  public:
    Font() = default;
    Font(std::span<const Glyph> glyphs, uint16_t page, int width, int height, int em, int cap_height);
    explicit operator bool() const { return fallback_ != nullptr; }
    const Glyph& glyph(uint32_t scalar) const {
        if (!fallback_) [[unlikely]] {
            return missing_glyph();
        }
        if (scalar >= 32 && scalar - 32 < glyphs_.size() && glyphs_[scalar - 32].scalar == scalar)
            [[likely]] {
            return glyphs_[scalar - 32];
        }
        return glyph_slow(scalar);
    }
    Image image(const Glyph& g) const {
        return {page_,
                {g.x * inverse_width_, g.y * inverse_height_, g.width * inverse_width_,
                 g.height * inverse_height_}};
    }
    float scale(float size) const { return size * inverse_em_; }
    float cap_height() const { return cap_height_; }

  private:
    static const Glyph& missing_glyph();
    const Glyph& glyph_slow(uint32_t scalar) const;
    std::span<const Glyph> glyphs_{};
    const Glyph* fallback_ = nullptr;
    uint16_t page_ = 0;
    float inverse_width_ = 0, inverse_height_ = 0, inverse_em_ = 0, cap_height_ = 0;
};

enum class Align { start, center, end };
// Size and tracking are logical units. Size is above 0 and at most 1024,
// tracking 0 to 1024. Align places a line within its box width.
struct Type {
    float size;
    Color color;
    Align align = Align::start;
    float tracking = 0;
};

// A failed measurement reports its error with zero width and scalars.
struct Metrics {
    Error error;
    float width;
    uint32_t scalars;
};
// Validates and measures one line of at most 2048 bytes without drawing.
[[nodiscard]] Metrics measure(const Font& font, std::string_view text, Type type);
// One UTF-8 line. Fit whole scalars and an ellipsis within the advance width.
// Use a parent Clip for strict ink bounds, including overhanging italics.
void label(Ui& ui, const Font& font, std::string_view text, Rect box, Type type);

// Wrap at ASCII spaces and explicit LF or CRLF breaks. Split an overlong word
// at scalar boundaries. Only full lines fit. Show an ellipsis on the last line
// if the remaining text won't fit, and validate even the hidden suffix.
struct ParagraphMetrics {
    Error error = Error::ok;
    float width = 0, height = 0;
    uint32_t lines = 0;
    bool truncated = false;
    bool operator==(const ParagraphMetrics&) const = default;
};
[[nodiscard]] ParagraphMetrics measure_paragraph(const Font& font, std::string_view text, Rect box,
                                                 Type type, float line_height);
// Draws inside a Clip of box and rejects the frame with any layout error.
[[nodiscard]] ParagraphMetrics paragraph(Ui& ui, const Font& font, std::string_view text, Rect box,
                                         Type type, float line_height);
} // namespace rift
