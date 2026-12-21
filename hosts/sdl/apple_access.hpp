#pragma once
#include "../accessible.hpp"
#include <SDL3/SDL_video.h>

namespace rift::sdl {
// Owned by the standard SDL host. UIKit and AppKit objects and callbacks
// stay on the main thread. The window and client outlive this attachment.
class AppleAccess final {
  public:
    AppleAccess() = default;
    ~AppleAccess() { detach(); }
    AppleAccess(const AppleAccess&) = delete;
    AppleAccess& operator=(const AppleAccess&) = delete;
    bool attach(SDL_Window* window, host::AccessibleControls& access, const Ui& ui);
    void publish();
    void announce(const char* text);
    void detach();

  private:
    void* overlay_ = nullptr;
};
} // namespace rift::sdl
