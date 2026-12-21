#pragma once
// Optional, host-bound panel descriptions. See docs/panels.md for the wire
// contract. A link can only switch the panel's own page. Files, signatures,
// text, painting, input capture and game actions stay with the host.
#include <rift/geometry.hpp>

#include <array>
#include <optional>

namespace rift::panel {
using Byte = std::uint8_t;
inline constexpr Byte max_cells = 24, max_pages = 4, field_target = 255;

struct Contract {
    Byte fields = 0, links = 0, facts = 0; // Counts of host-defined roles and boolean facts.
    std::uint16_t required = 0;            // Fields that must appear on the first page.
};

// A field, or a link when target names a page instead of field_target.
struct Item {
    Byte id = 0, target = field_target;
    constexpr bool link() const { return target != field_target; }
};
struct Placement {
    Item item;
    Rect box;
};

// Up to max_cells placed items for one page. See docs/api.md#panel-programs.
class Layout {
  public:
    std::size_t size() const { return count_; }
    float height() const { return height_; }
    const Placement& operator[](std::size_t index) const { return items_[index]; }
    auto begin() const { return items_.begin(); }
    auto end() const { return items_.begin() + count_; }

  private:
    friend class Program;
    std::array<Placement, max_cells> items_{};
    float height_ = 0;
    Byte count_ = 0;
};

class Program {
    struct Cell {
        Byte page = 0, row = 0;
        Item item;
        Byte share = 0, require = 0, forbid = 0;
        bool visible(Byte facts) const {
            return (facts & require) == require && !(facts & forbid);
        }
    };

  public:
    // Validate all responsive variants before replacing a working panel.
    // The input can be released immediately after this call.
    [[nodiscard]] bool load(std::span<const Byte> bytes, Contract roles) {
        Program next;
        if (!next.decode(bytes, roles)) return false;
        *this = next;
        return true;
    }
    explicit operator bool() const { return count_ != 0; }

    // Hosts can check stronger, domain-specific visibility requirements at
    // admission, before any measurement, paint or input handling.
    [[nodiscard]] std::uint16_t fields(Byte page, Byte facts) const {
        if (!reachable(page, facts)) return 0;
        unsigned mask = 0;
        for (Byte i = 0; i < count_; ++i) {
            const auto& c = cells_[i];
            if (c.page == page && !c.item.link() && c.visible(facts)) mask |= 1u << c.item.id;
        }
        return std::uint16_t(mask);
    }

    // Call after routing the published, actionable control through the UI.
    // Hidden links, stale pages and unknown facts have no transition.
    [[nodiscard]] std::optional<Byte> follow(Byte page, Byte facts, Byte link) const {
        if (!reachable(page, facts)) return {};
        for (Byte i = 0; i < count_; ++i) {
            const auto& c = cells_[i];
            if (c.page == page && c.item.link() && c.item.id == link && c.visible(facts)) {
                return c.item.target;
            }
        }
        return {};
    }

    // Measure(Item, available_width) returns a finite positive height, or
    // zero to decline. It must be side-effect free. Only paint a full layout.
    template<class Measure>
    [[nodiscard]] std::optional<Layout> layout(Rect area, Byte page, Byte facts, Measure measure) const {
        if (!valid(area) || area.empty() || !reachable(page, facts)) return {};
        Layout result;
        std::array<Track, max_cells> tracks{};
        std::array<Rect, max_cells> boxes{};
        for (Byte i = 0; i < count_;) {
            const auto& first = cells_[i];
            Byte n = 0;
            do {
                const auto& cell = cells_[i++];
                if (cell.page == page && cell.visible(facts)) {
                    result.items_[result.count_ + n].item = cell.item;
                    tracks[n++] = Track::grow(float(cell.share));
                }
            } while (i < count_ && cells_[i].row == first.row && cells_[i].page == first.page);
            if (!n) continue;
            if (!split(area, Axis::horizontal, float(column_gap_), {tracks.data(), n}, {boxes.data(), n})) {
                return {};
            }
            float height = 0;
            for (Byte k = 0; k < n; ++k) {
                const auto item = result.items_[result.count_ + k].item;
                const float width = boxes[k].w;
                if (width <= 0 || (item.link() && width < 44)) return {};
                const float h = measure(item, width);
                if (!(h > 0 && h <= area.h) || (item.link() && h < 44)) return {};
                if (h > height) height = h;
            }
            if (result.count_) result.height_ += float(row_gap_);
            const float top = area.y + result.height_;
            result.height_ += height;
            if (result.height_ > area.h) return {};
            for (Byte k = 0; k < n; ++k) {
                const Rect box{boxes[k].x, top, boxes[k].w, height};
                if (!valid(box)) return {};
                result.items_[result.count_++].box = box;
            }
        }
        return result;
    }

  private:
    bool reachable(Byte page, Byte facts) const {
        if (page >= pages_ || facts >= variants_) return false;
        if (page == 0) return true;
        for (Byte i = 0; i < count_; ++i) {
            const auto& c = cells_[i];
            if (!c.page && c.item.target == page && c.visible(facts)) return true;
        }
        return false;
    }

    bool decode(std::span<const Byte> b, Contract roles) {
        constexpr size_t header = 8, record = 7;
        if (!roles.fields || roles.fields > 16 || roles.links > 16 || roles.facts > 4 ||
            (roles.required >> roles.fields) || b.size() <= header || b.size() > header + record * max_cells ||
            (b.size() - header) % record || b[0] != 'R' || b[1] != 'P' || b[2] != 'N' || b[3] != 'L' ||
            b[4] != 1 || !b[5] || b[5] > max_pages || b[6] > 24 || b[7] > 24) return false;
        pages_ = b[5];
        row_gap_ = b[6];
        column_gap_ = b[7];
        variants_ = Byte(1u << roles.facts);
        Byte page = 0, row = 0;
        for (size_t pos = header; pos < b.size(); pos += record) {
            const Cell c{b[pos], b[pos + 1], {b[pos + 2], b[pos + 3]}, b[pos + 4], b[pos + 5], b[pos + 6]};
            if (c.page >= pages_ || !c.share || c.share > 8 || (c.require & c.forbid) ||
                (c.require | c.forbid) >= variants_) return false;
            if (c.page != page) {
                if (!count_ || c.page != page + 1 || c.row) return false;
            } else if (c.row != row && (!count_ || c.row != row + 1)) {
                return false;
            }
            if (c.item.link()) {
                // One level of local navigation. The same role cannot point
                // somewhere else when the host's facts change mid-gesture.
                if (c.item.id >= roles.links || c.item.target >= pages_ ||
                    (c.page == 0) == (c.item.target == 0)) return false;
                for (Byte i = 0; i < count_; ++i) {
                    const auto item = cells_[i].item;
                    if (item.link() && item.id == c.item.id && item.target != c.item.target) return false;
                }
            } else if (c.item.id >= roles.fields) {
                return false;
            }
            cells_[count_++] = c;
            page = c.page;
            row = c.row;
        }
        // The limits make exhaustive validation cheap. No state can hide a
        // required field, duplicate a control, or lead into a dead end.
        for (Byte p = 0; p < pages_; ++p) {
            bool seen = false;
            for (Byte facts = 0; facts < variants_; ++facts) {
                if (!reachable(p, facts)) continue;
                seen = true;
                unsigned fields = 0, links = 0;
                for (Byte i = 0; i < count_; ++i) {
                    const auto& c = cells_[i];
                    if (c.page != p || !c.visible(facts)) continue;
                    auto& mask = c.item.link() ? links : fields;
                    const unsigned bit = 1u << c.item.id;
                    if (bit & mask) return false;
                    mask |= bit;
                }
                if (!fields || (p ? !links : (fields & roles.required) != roles.required)) return false;
            }
            if (!seen) return false;
        }
        return true;
    }

    std::array<Cell, max_cells> cells_{};
    Byte pages_ = 0, count_ = 0, variants_ = 0, row_gap_ = 0, column_gap_ = 0;
};
} // namespace rift::panel
