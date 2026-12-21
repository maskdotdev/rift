#pragma once
#include <rift/client.hpp>

namespace rift {

// One map for the active layer. Empty entries do nothing. The caller owns
// all strings, and neither the map nor its targets are retained by the UI.
struct Shortcuts {
    std::string_view back{}, menu{};
    std::array<std::string_view, shortcut_digits> digits{};

    constexpr std::string_view target(Shortcut key) const {
        if (key == Shortcut::back) {
            return back;
        }
        if (key == Shortcut::menu) {
            return menu;
        }
        const auto i = size_t(key) - size_t(Shortcut::slot1);
        return i < digits.size() ? digits[i] : std::string_view{};
    }
};

// Keep ignores a shortcut during a press. Cancel lets a valid shortcut take over.
enum class ContactPolicy { keep, cancel };

// Ui::focus validates the published target before cancelling any contact.
// Dispatch Accept just like a controller. Never call game commands directly.
template <class App>
[[nodiscard]] bool activate(App& app, std::string_view id,
                            ContactPolicy contact = ContactPolicy::keep) {
    auto& ui = app.ui;
    if (id.empty() || (contact == ContactPolicy::keep && ui.pointer_active()) || !ui.focus(id)) {
        return false;
    }
    const auto action = ui.dispatch({EventKind::accept});
    if (action) {
        app.intent(action.target);
    }
    return bool(action);
}

// Activates the control bound to key. See docs/api.md#shortcuts-and-activation.
template <class App>
[[nodiscard]] bool route_shortcut(App& app, Shortcut key, const Shortcuts& bindings,
                                  ContactPolicy contact = ContactPolicy::keep) {
    return activate(app, bindings.target(key), contact);
}
} // namespace rift
