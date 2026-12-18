#include <algorithm>
#include <rift/inbox.hpp>

namespace rift::sdl {
void Events::append(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_RENDER_DEVICE_LOST:
        lost = true;
        break;
    case SDL_EVENT_RENDER_DEVICE_RESET:
        reset = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_RENDER_TARGETS_RESET:
        redraw = true;
        return;
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_DID_ENTER_BACKGROUND:
    case SDL_EVENT_WINDOW_MINIMIZED:
        activity = Activity::background;
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
    case SDL_EVENT_WINDOW_RESTORED:
        activity = Activity::foreground;
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        devices_changed = true;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
    case SDL_EVENT_FINGER_CANCELED:
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (overflow || activity == Activity::background) {
            return;
        }
        if (count && event.type == SDL_EVENT_MOUSE_MOTION && input[count - 1].type == event.type &&
            input[count - 1].motion.which == event.motion.which) {
            input[count - 1] = event;
            return;
        }
        if (count < capacity) {
            input[count++] = event;
            return;
        }
        overflow = true;
        break;
    default:
        return;
    }
    count = 0;
    cancel = redraw = true;
}
void Inbox::post(const SDL_Event& event) {
    SDL_LockMutex(mutex_);
    pending_.append(event);
    SDL_UnlockMutex(mutex_);
}
void Inbox::take(Events& out) {
    SDL_LockMutex(mutex_);
    out.count = pending_.count;
    std::copy_n(pending_.input.begin(), out.count, out.input.begin());
    out.cancel = pending_.cancel;
    out.redraw = pending_.redraw;
    out.reset = pending_.reset;
    out.lost = pending_.lost;
    out.overflow = pending_.overflow;
    out.devices_changed = pending_.devices_changed;
    out.activity = pending_.activity;
    pending_.count = 0;
    pending_.cancel = pending_.redraw = pending_.reset = pending_.lost = pending_.overflow = false;
    pending_.devices_changed = false;
    pending_.activity = Events::Activity::unchanged;
    SDL_UnlockMutex(mutex_);
}
} // namespace rift::sdl
