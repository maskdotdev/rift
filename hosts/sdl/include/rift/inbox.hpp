#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>

namespace rift::sdl {
// Only value-only input events are retained. Lifecycle edges supersede all
// preceding input. If a burst overflows, discard the entire burst, including
// its tail. A later release must not complete a gesture begun before the loss.
struct Events {
    static constexpr size_t capacity = 96;
    std::array<SDL_Event, capacity> input{};
    size_t count = 0;
    bool cancel = false, redraw = false, reset = false, lost = false, overflow = false;
    bool devices_changed = false;
    enum class Activity { unchanged, foreground, background } activity = Activity::unchanged;
    void append(const SDL_Event& event);
};
class Inbox final {
  public:
    Inbox() : mutex_(SDL_CreateMutex()) {}
    ~Inbox() {
        if (mutex_) {
            SDL_DestroyMutex(mutex_);
        }
    }
    Inbox(const Inbox&) = delete;
    Inbox& operator=(const Inbox&) = delete;
    bool valid() const { return mutex_ != nullptr; }
    void post(const SDL_Event& event);
    void take(Events& out);

  private:
    SDL_Mutex* mutex_;
    Events pending_{};
};
} // namespace rift::sdl
