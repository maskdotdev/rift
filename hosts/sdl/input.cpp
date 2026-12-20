#include <rift/sdl.hpp>

namespace rift::sdl {
namespace {
bool plain_press(const SDL_KeyboardEvent& key) {
    return !key.repeat && !(key.mod & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_MODE));
}
bool keyboard(const SDL_KeyboardEvent& key, EventKind& kind) {
    if (!plain_press(key)) {
        return false;
    }
    switch (key.key) {
    case SDLK_LEFT:
        kind = EventKind::left;
        return true;
    case SDLK_RIGHT:
        kind = EventKind::right;
        return true;
    case SDLK_UP:
        kind = EventKind::above;
        return true;
    case SDLK_DOWN:
        kind = EventKind::below;
        return true;
    case SDLK_TAB:
        kind = (key.mod & SDL_KMOD_SHIFT) ? EventKind::previous : EventKind::next;
        return true;
    case SDLK_SPACE:
    case SDLK_KP_ENTER:
    case SDLK_RETURN:
        kind = EventKind::accept;
        return true;
    default:
        return false;
    }
}
bool gamepad(uint8_t button, EventKind& kind) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        kind = EventKind::left;
        return true;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        kind = EventKind::right;
        return true;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        kind = EventKind::above;
        return true;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        kind = EventKind::below;
        return true;
    case SDL_GAMEPAD_BUTTON_SOUTH:
        kind = EventKind::accept;
        return true;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        kind = EventKind::previous;
        return true;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        kind = EventKind::next;
        return true;
    default:
        return false;
    }
}
} // namespace

bool sample(SDL_Gamepad* pad, Stick& stick, uint64_t now_ms, Event& out) {
    if (!pad || !SDL_GamepadConnected(pad)) {
        stick.reset();
        return false;
    }
    return stick.sample(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX),
                        SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY), now_ms, out);
}

char accelerator(const SDL_Event& raw) {
    return raw.type == SDL_EVENT_KEY_DOWN && plain_press(raw.key) ? key_letter(raw.key.key) : '\0';
}

bool shortcut(const SDL_Event& raw, Shortcut& out) {
    const bool key = raw.type == SDL_EVENT_KEY_DOWN && plain_press(raw.key);
    const bool pad = raw.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    if ((key && (raw.key.key == SDLK_ESCAPE || raw.key.key == SDLK_AC_BACK)) ||
        (pad && raw.gbutton.button == SDL_GAMEPAD_BUTTON_EAST)) {
        out = Shortcut::back;
    } else if ((key && raw.key.key == SDLK_B) ||
               (pad && raw.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH)) {
        out = Shortcut::menu;
    } else {
        return key && !(raw.key.mod & SDL_KMOD_SHIFT) && digit_shortcut(raw.key.key, out);
    }
    return true;
}

bool translate(const SDL_Event& raw, Rect screen, int window_w, int window_h, Event& out) {
    out = {EventKind::cancel};
    if (window_w < 1 || window_h < 1 || !valid(screen) || screen.empty()) {
        return false;
    }
    switch (raw.type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
    case SDL_EVENT_GAMEPAD_REMOVED:
    case SDL_EVENT_FINGER_CANCELED:
        return true;
    case SDL_EVENT_KEY_DOWN:
        return keyboard(raw.key, out.kind);
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        return gamepad(raw.gbutton.button, out.kind);
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
        if (raw.tfinger.touchID == SDL_MOUSE_TOUCHID) {
            return false;
        }
        out.kind = raw.type == SDL_EVENT_FINGER_DOWN ? EventKind::down
                   : raw.type == SDL_EVENT_FINGER_UP ? EventKind::up
                                                     : EventKind::move;
        out.position = {screen.x + raw.tfinger.x * screen.w, screen.y + raw.tfinger.y * screen.h};
        out.touch_device = uint64_t(raw.tfinger.touchID);
        out.pointer = uint64_t(raw.tfinger.fingerID);
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (raw.wheel.which == SDL_TOUCH_MOUSEID) {
            return false;
        }
        out.kind = EventKind::wheel;
        out.position = {screen.x + raw.wheel.mouse_x * screen.w / float(window_w),
                        screen.y + raw.wheel.mouse_y * screen.h / float(window_h)};
        out.wheel_lines = raw.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? raw.wheel.y : -raw.wheel.y;
        return std::isfinite(out.wheel_lines) && out.wheel_lines != 0;
    case SDL_EVENT_MOUSE_MOTION:
        if (raw.motion.which == SDL_TOUCH_MOUSEID) {
            return false;
        }
        out.kind = EventKind::move;
        out.position = {screen.x + raw.motion.x * screen.w / float(window_w),
                        screen.y + raw.motion.y * screen.h / float(window_h)};
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (raw.button.which == SDL_TOUCH_MOUSEID || raw.button.button != SDL_BUTTON_LEFT) {
            return false;
        }
        out.kind = raw.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? EventKind::down : EventKind::up;
        out.position = {screen.x + raw.button.x * screen.w / float(window_w),
                        screen.y + raw.button.y * screen.h / float(window_h)};
        return true;
    default:
        return false;
    }
}
} // namespace rift::sdl
