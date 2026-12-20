#pragma once
#include <charconv>
#include <rift/client.hpp>

// Command names and event semantics are the same in a scripted replay
// and in the development host. Only the transport and clock differ.
namespace rift::commands {
inline bool number(std::string_view text, int& out, int minimum, int maximum) {
    if (text.empty()) {
        return false;
    }
    int value = 0;
    const auto* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value < minimum || value > maximum) {
        return false;
    }
    out = value;
    return true;
}

inline bool size(std::string_view word, int& width, int& height) {
    const size_t sep = word.find('x');
    int w, h;
    if (sep == std::string_view::npos || !number(word.substr(0, sep), w, 240, 4096) ||
        !number(word.substr(sep + 1), h, 240, 4096) || w > h * 4 || h > w * 4) {
        return false;
    }
    width = w;
    height = h;
    return true;
}

template <class Driver> bool key(Driver& driver, std::string_view name) {
    struct Binding {
        std::string_view name;
        EventKind kind;
    };
    constexpr Binding bindings[]{{"accept", EventKind::accept},     {"next", EventKind::next},
                                 {"previous", EventKind::previous}, {"up", EventKind::above},
                                 {"down", EventKind::below},        {"left", EventKind::left},
                                 {"right", EventKind::right},       {"cancel", EventKind::cancel}};
    for (const auto& binding : bindings) {
        if (binding.name == name) {
            (void)driver.input({binding.kind});
            return true;
        }
    }
    if (name == "menu" || name == "back") {
        return driver.shortcut(name == "menu" ? Shortcut::menu : Shortcut::back);
    }
    if (name.size() != 1) {
        return false;
    }
    const auto code = uint32_t(name.front());
    if constexpr (requires { driver.accelerator(char{}); }) {
        if (const char letter = key_letter(code)) {
            return driver.accelerator(letter);
        }
    }
    Shortcut slot{};
    return digit_shortcut(code, slot) && driver.shortcut(slot);
}

template <class Driver>
bool pointer(Driver& driver, const Ui& ui, std::string_view op, std::string_view id,
             std::string_view amount) {
    const View view = ui.view();
    const Control* c = view.find(id);
    if (!c || !view.actionable(*c) || ui.recording() || ui.error() != Error::ok) {
        return false;
    }
    const auto center = c->bounds.center();
    if (op == "wheel" && !amount.empty()) {
        int rows = 0;
        return number(amount, rows, -4096, 4096) && rows != 0 &&
               driver.input({EventKind::wheel, center, 0, 0, float(rows)});
    }
    if (!amount.empty() || (op == "down" && ui.pointer_active())) {
        return false;
    }
    if (op != "down" && op != "move" && op != "up") {
        return false;
    }
    const auto kind = op == "down" ? EventKind::down : op == "move" ? EventKind::move : EventKind::up;
    // A synthetic up cannot complete a real mouse or touchscreen press.
    (void)driver.input({kind, center, UINT64_MAX, 0});
    return true;
}
} // namespace rift::commands
