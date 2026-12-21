#pragma once

#include <rift/ui.hpp>

namespace rift {

// Set nearest on a pixel-art atlas whose texels should stay distinct.
enum class TextureFilter : uint8_t { linear, nearest };

// One atlas page, relative to the project's assets/. Page n in an Image is
// entry n - 1 of project::pages. Sizes are pixels and must match the PNG.
struct TexturePage {
    const char* filename;
    int width, height;
    TextureFilter filter = TextureFilter::linear;
};

// Keep the keyboard's left-to-right order. Applications choose which slots to handle.
enum class Shortcut : uint8_t {
    back,
    menu,
    slot1,
    slot2,
    slot3,
    slot4,
    slot5,
    slot6,
    slot7,
    slot8,
    slot9,
    slot0
};

// Maps '1' to '9' to slot1 to slot9 and '0' to slot0. False for other codes.
[[nodiscard]] constexpr bool digit_shortcut(uint32_t code, Shortcut& out) {
    if (code < '0' || code > '9') {
        return false;
    }
    out = code == '0' ? Shortcut::slot0 : Shortcut(uint32_t(Shortcut::slot1) + code - '1');
    return true;
}

// The number of digit slots.
inline constexpr size_t shortcut_digits = size_t(Shortcut::slot0) - size_t(Shortcut::slot1) + 1;

// Character accelerators never alias the ordinal shortcuts used to index slots.
// Both the device host and scripted commands normalize the same ASCII alphabet.
[[nodiscard]] constexpr char key_letter(uint32_t code) {
    if (code >= 'a' && code <= 'z') {
        code -= 'a' - 'A';
    }
    return code >= 'A' && code <= 'Z' ? char(code) : '\0';
}

// The user's paint function writes geometry and controls only. It can run twice
// when a focus request succeeds, hover changes or navigation focus moves
// after the first layout is published.
// Invalid frames never replace the last good view. All state changes belong in
// intent(), input handlers or advance(), never in paint().
template <class Paint>
[[nodiscard]] Error compose(Ui& ui, Viewport v, uint16_t pages, Image white, Paint&& paint,
                            std::string_view requested_focus = {},
                            FocusMode mode = FocusMode::navigation) {
    const auto once = [&]() {
        if (ui.begin(v.screen, pages, white) != Error::ok) {
            return ui.finish();
        }
        if (!valid(v.safe) || v.safe.empty() || !(v.scale >= .0625f && v.scale <= 64) ||
            v.safe.x < v.screen.x || v.safe.y < v.screen.y ||
            v.safe.right() > v.screen.right() + .001f || v.safe.bottom() > v.screen.bottom() + .001f) {
            ui.reject(Error::viewport);
        } else {
            paint();
        }
        return ui.finish();
    };
    const auto hover = ui.hovered();
    const auto focus = ui.focused();
    const auto first = once();
    if (first != Error::ok) {
        return first;
    }
    const bool requested = !requested_focus.empty() && ui.focus(requested_focus, mode);
    if (requested || ui.hovered() != hover || (ui.navigation() && ui.focused() != focus)) {
        return once();
    }
    return Error::ok;
}

// One adapter for a native host, a scripted run or a test. A project implements
// an App with Ui ui, render(Viewport) and intent(Name). The other hooks are
// optional. No RTTI, allocations, virtual calls or platform headers.
template <class App> class Client final {
  public:
    App app;
    // Offers the event to app.intercept() first, then dispatches it and calls
    // app.intent() on activation. True when either consumed the event.
    [[nodiscard]] bool input(Event event) {
        if constexpr (requires { app.intercept(event); }) {
            if (!app.ui.recording() && app.ui.error() == Error::ok && app.intercept(event)) {
                return true;
            }
        }
        const auto action = app.ui.dispatch(event);
        if (action) {
            app.intent(action.target);
        }
        return bool(action);
    }
    // False while recording, after an error or without app.shortcut().
    bool shortcut(Shortcut key) {
        if (app.ui.recording() || app.ui.error() != Error::ok) {
            return false;
        }
        if constexpr (requires { app.shortcut(key); }) {
            return app.shortcut(key);
        }
        return false;
    }
    // Hosts pass a normalized letter. An opted-in application owns the whole
    // alphabet, including B. Never retry an unbound letter as another action.
    bool accelerator(char letter) {
        if (letter < 'A' || letter > 'Z' || app.ui.recording() || app.ui.error() != Error::ok) {
            return false;
        }
        if constexpr (requires { app.accelerator(letter); }) {
            return app.accelerator(letter);
        }
        return letter == 'B' && shortcut(Shortcut::menu);
    }
    void advance(uint32_t ms) {
        if constexpr (requires { app.advance(ms); }) {
            app.advance(ms);
        }
    }
    bool animating() const {
        if constexpr (requires { app.animating(); }) {
            return app.animating();
        }
        return false;
    }
    bool expect(std::string_view key, std::string_view value) const {
        if constexpr (requires { app.expect(key, value); }) {
            return app.expect(key, value);
        }
        return false;
    }
};
} // namespace rift
