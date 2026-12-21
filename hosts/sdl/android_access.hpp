#pragma once
#include "../accessible.hpp"

namespace rift::sdl {
// The Android UI thread only sees immutable UTF-8 snapshots. All checks
// against a Rift view, focus changes and activations happen on SDL's thread.
class AndroidAccess final {
  public:
    ~AndroidAccess() { cancel(); }
    void cancel();
    void receive(host::AccessibleControls& access, const Ui& ui);
    void publish(const Ui& ui, float scale, const char* status, bool changed, bool feedback);

  private:
    Name last_focus_{};
    uint32_t token_ = 0;
};
} // namespace rift::sdl
