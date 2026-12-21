#pragma once
#include <rift/ui.hpp>

// Sprite-space lighting. All measurements are in the same logical units as Ui.
namespace rift::lighting {
struct Shade {
    Color top{}, bottom{};
    constexpr bool operator==(const Shade&) const = default;
};
struct Sky {
    Shade near{}, far{};
    Point focus{};
    float radius = 1;
};
struct Light {
    Point at{};
    float radius = 0;
    Color color{}; // Alpha controls intensity. One radial sample per receiver.
};
inline constexpr size_t light_limit = 8;

// Build one rig per view. A default rig has no sky or lights.
// An invalid rig makes sample() return the base tint, but image() and
// pools() reject the frame. Check add() before drawing.
class Rig {
  public:
    Rig() = default;
    explicit Rig(Sky sky);
    [[nodiscard]] bool add(Light light);
    [[nodiscard]] bool valid() const { return valid_; }
    // Depth affects scenery. Actors can instead receive only local light.
    Shade sample(Point at, Color base = {}, bool scenery = true) const;
    // Draws each light's falloff image as a pool on the ground.
    void pools(Ui& ui, Image falloff) const;
    // Draws source with the shade sampled at feet.
    void image(Ui& ui, Rect box, Image source, Point feet, Color base = {}, bool scenery = true) const;

  private:
    struct Source {
        Light light;
        float inverse_square;
    };
    std::array<Source, light_limit> lights_{};
    Sky sky_{};
    float inverse_square_ = 0;
    size_t count_ = 0;
    bool valid_ = true;
};

// A white radial alpha falloff is reusable for contacts and light pools.
void contact(Ui& ui, Image falloff, Point feet, float width, float depth, Color ink);
// Flatten the original alpha silhouette from its bottom edge toward offset.
// No shadow buffer, depth lookup, blur pass or new texture.
void cast(Ui& ui, Rect box, Image source, Point offset, Color ink);
} // namespace rift::lighting
