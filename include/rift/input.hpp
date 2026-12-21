#pragma once
#include <rift/ui.hpp>

namespace rift {
// Sample the active controller once per host tick. Axes are signed 16-bit
// values with positive Y pointing down. Require a neutral sample after reset.
class Stick final {
  public:
    void reset() { *this = {}; }
    bool held() const { return direction_ != EventKind::cancel; }
    // Writes at most one focus move to out. See docs/api.md#gamepad-sticks.
    [[nodiscard]] bool sample(int16_t x, int16_t y, uint64_t now_ms, Event& out);

  private:
    uint64_t last_ms_ = 0;
    EventKind direction_ = EventKind::cancel;
    bool armed_ = false;
    bool repeating_ = false;
};
} // namespace rift
