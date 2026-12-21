#pragma once
#include <rift/ui.hpp>

// Inputs are supplied by the map owner. No camera, clock or texture is retained.
namespace rift::water {
inline constexpr uint16_t side_limit = 2048;
inline constexpr size_t wake_limit = 8;
inline constexpr uint32_t surface_limit = 768;

// Preparation only. Convert nonzero coverage to distance from land in cells
// (chessboard metric, saturated at 255). Dry cells stay zero. Use an apron
// from adjacent tiles when preparing a coastline spanning several pages.
[[nodiscard]] bool distance(std::span<uint8_t> coverage, uint16_t columns, uint16_t rows);

// North-west corner and cell size in logical units. Depth is borrowed for this
// call only. Unknown space outside the field never participates in the effect.
struct Field {
    std::span<const uint8_t> depth;
    uint16_t columns = 0, rows = 0;
    Point origin{};
    float cell = 1;
    bool usable() const;
    bool wet(Point p) const;
    Rect bounds() const;
    // Largest known wet rectangle around the containing cell, clipped to this field.
    Rect clearance(Point p) const;
};

struct Brushes {
    Image glow, ripple, caustic, crest;
    // Page zero omits the stone or replaces the spark with one vertical glow streak.
    Image stone{}, spark{};
};
// Still draws nothing. Low doubles the spacing and skips decoration.
enum class Detail : uint8_t { still, low, full };
// Optional work-time feedback. Sample only measured work, never the interval
// between frames (which includes sleep, display changes and intentional caps).
// Eight consecutive over-budget samples reduce detail. Ninety consecutive
// samples below 75% of the allowance restore it. Zero allowance resets both.
// A change in host/device, a pause or a new view can start fresh with reset().
class Pressure {
  public:
    void record(uint32_t work, uint32_t allowance) {
        if (!allowance) {
            return reset();
        }
        if (low_) {
            if (work < allowance - allowance / 4) {
                if (++count_ == 90) {
                    reset();
                }
            } else {
                count_ = 0;
            }
        } else if (work > allowance) {
            if (++count_ == 8) {
                low_ = true;
                count_ = 0;
            }
        } else {
            count_ = 0;
        }
    }
    bool low() const { return low_; }
    void reset() { *this = {}; }

  private:
    uint8_t count_ = 0;
    bool low_ = false;
};

struct Surface {
    uint64_t time_ms = 0;
    uint32_t seed = 0;
    // World spacing in cells. The pattern stays attached during pan and zoom.
    uint16_t spacing = 16;
    uint16_t budget = surface_limit;
    Detail detail = Detail::full;
    bool night = false;
};
// Sites visited, quads drawn, and whether the budget coarsened or stopped the pass.
struct Stats {
    uint32_t probes = 0, quads = 0;
    bool limited = false;
};
// Animated highlights over a prepared bed. The original surface remains
// visible when disabled, out of budget, offscreen or devoid of water.
Stats paint(Ui& ui, Field field, Brushes brushes, Surface surface);

// Draw a vertically compressed reflection of the actor's current atlas region.
// Paint before the actor and its health bar. Dry actors emit nothing.
void reflect(Ui& ui, Field field, Rect body, Image image, uint64_t time_ms,
             Color tint = rgb(0xb5eaff, 136), bool flip_x = false);
// A dark glow and a pulsing ripple at the feet, at most width wide, inside clearance.
void waterline(Ui& ui, Field field, Brushes brushes, Point feet, float width, uint64_t time_ms);

// Feed actual movement in world units, not projected camera positions.
// Track belongs to the model. Repeated draws at the same time are read-only.
class Wake {
  public:
    void clear() { *this = {}; }
    void track(uint64_t time_ms, Point world, bool wet);
    bool active(uint64_t time_ms) const;
    // screen = origin + world * scale. Radius is in logical units.
    void draw(Ui& ui, Field field, Image ripple, uint64_t time_ms, Point origin, float scale,
              float radius) const;

  private:
    struct Ring {
        Point at{}, direction{};
        uint64_t born = 0;
    };
    std::array<Ring, wake_limit> rings_{};
    size_t next_ = 0, count_ = 0;
    Point last_{};
    uint64_t last_time_ = 0;
    bool tracking_ = false;
};
} // namespace rift::water
