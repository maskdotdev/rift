#pragma once
#include <rift/ui.hpp>

namespace rift {
inline constexpr size_t sprite_limit = 4096;
// ground_y is the depth key, from -524288 up to but excluding 524288.
// See docs/api.md#world-sprites.
struct Sprite {
    Rect destination;
    Image image;
    float ground_y;
    int8_t layer = 0;
    Color tint{};
    uint16_t material = 0; // Inherit the surrounding Ui material unless specified.
};

// Stable ascending layer, then ground Y (sixteenth of a logical unit), then
// submission order. Visual elevation changes destination without moving a shadow.
class Scene final {
  public:
    Scene() = default;
    void reset() {
        count_ = 0;
        min_depth_ = UINT32_MAX;
        max_depth_ = 0;
        min_layer_ = 255;
        max_layer_ = 0;
        last_key_ = 0;
        error_ = Error::ok;
        sorted_ = true;
        in_scratch_ = false;
        any_transformed_ = false;
        any_material_ = false;
    }
    // Keeps the first error and ignores later sprites until reset().
    inline void add(Sprite sprite);
    inline void add(Sprite sprite, Pose pose);
    // Sorts and draws in the active clip, or rejects the frame with a stored error.
    // It does not clear the scene.
    void paint(Ui& ui);
    Error error() const { return error_; }
    size_t size() const { return count_; }

  private:
    struct Entry {
        uint32_t key;
        uint16_t index;
        uint8_t transformed;
        uint8_t material;
    };
    void sort();
    void materialize();
    // Keep optional transforms off the ordinary sprite path.
    struct Visual {
        Rect destination;
        Image image;
        Color tint;
    };
    std::array<Visual, sprite_limit> sprites_;
    std::array<Pose, sprite_limit> poses_;
    std::array<Entry, sprite_limit> order_, scratch_;
    size_t count_ = 0;
    uint32_t min_depth_ = UINT32_MAX, max_depth_ = 0;
    uint32_t min_layer_ = 255, max_layer_ = 0;
    uint32_t last_key_ = 0;
    Error error_ = Error::ok;
    bool sorted_ = true;
    bool in_scratch_ = false;
    bool any_transformed_ = false;
    bool any_material_ = false;
};

inline void Scene::add(Sprite sprite) {
    if (error_ != Error::ok) [[unlikely]] {
        return;
    }
    const size_t n = count_;
    if (n == sprite_limit) [[unlikely]] {
        error_ = Error::sprite_overflow;
        return;
    }
    if (sprite.material > material_limit) [[unlikely]] {
        error_ = Error::material;
        return;
    }
    if (!valid(sprite.destination) || !(sprite.ground_y >= -524288.f && sprite.ground_y < 524288.f))
        [[unlikely]] {
        error_ = Error::geometry;
        return;
    }
    if (in_scratch_) [[unlikely]] {
        materialize();
    }
    // Convert only after checking range, including NaN. Bias the signed fields
    // before packing so ordinary unsigned comparisons preserve their order.
    const uint32_t layer = uint32_t(int(sprite.layer) + 128);
    const float scaled = sprite.ground_y * 16.f;
    const int32_t truncated = int32_t(scaled);
    const uint32_t depth = uint32_t((truncated - int32_t(scaled < float(truncated))) + 8388608);
    const uint32_t key = (layer << 24) | depth;
    if (n != 0 && last_key_ > key) {
        sorted_ = false;
    }
    last_key_ = key;
    if (depth < min_depth_) {
        min_depth_ = depth;
    }
    if (depth > max_depth_) {
        max_depth_ = depth;
    }
    if (layer < min_layer_) {
        min_layer_ = layer;
    }
    if (layer > max_layer_) {
        max_layer_ = layer;
    }
    sprites_[n] = {sprite.destination, sprite.image, sprite.tint};
    order_[n] = {key, uint16_t(n), 0, uint8_t(sprite.material)};
    any_material_ |= sprite.material != 0;
    count_ = n + 1;
}

inline void Scene::add(Sprite sprite, Pose pose) {
    if (error_ != Error::ok) [[unlikely]] {
        return;
    }
    if (!pose.valid()) [[unlikely]] {
        error_ = Error::geometry;
        return;
    }
    add(sprite);
    if (error_ == Error::ok && !pose.identity()) {
        const size_t idx = count_ - 1;
        order_[idx].transformed = 1;
        Pose& dst = poses_[idx];
        dst.radians = pose.radians;
        dst.pivot = pose.pivot;
        dst.flip_x = pose.flip_x;
        dst.flip_y = pose.flip_y;
        any_transformed_ = true;
    }
}
} // namespace rift
