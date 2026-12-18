#pragma once
#include <rift/ui.hpp>

namespace rift {
inline constexpr size_t sprite_limit = 4096;
struct Sprite {
    Rect destination;
    Image image;
    float ground_y;
    int8_t layer = 0;
    Color tint{};
};

// Stable ascending layer, then ground Y (sixteenth of a logical unit), then
// submission order. Visual elevation changes destination without moving a shadow.
class Scene final {
  public:
    void reset();
    void add(Sprite sprite);
    void paint(Ui& ui);
    Error error() const { return error_; }
    size_t size() const { return count_; }

  private:
    struct Entry {
        uint32_t key;
        uint16_t index;
    };
    void sort();
    std::array<Sprite, sprite_limit> sprites_{};
    std::array<Entry, sprite_limit> order_{}, scratch_{};
    size_t count_ = 0;
    Error error_ = Error::ok;
    bool sorted_ = true;
};
} // namespace rift
