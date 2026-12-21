#pragma once
#include "../src/utf8.hpp"
#include <algorithm>
#include <rift/client.hpp>

namespace rift::host {
// Host-side bridge. Only a successfully presented view can issue platform
// targets. Keep a copy so a reused display-list bank cannot change their IDs.
// One pending activation or the latest focus change is consumed between frames.
class AccessibleControls {
  public:
    uint32_t generation() const { return generation_; }
    const char* status() const { return message_.data(); }

    // Optional game-authored feedback. Use the snprintf convention so a
    // truncated or malformed message is never spoken as a complete result.
    template <class App> bool update_status(const App& app) {
        if constexpr (requires(std::span<char> text) { app.accessible_status(text); }) {
            if (!ready(app.ui)) {
                return false;
            }
            std::array<char, 256> text{};
            const int n = app.accessible_status(text);
            if (n <= 0 || size_t(n) >= text.size()) {
                return false;
            }
            const std::string_view line{text.data(), size_t(n)};
            if (!detail::single_line(line) || line == status()) {
                return false;
            }
            text[size_t(n)] = 0;
            message_ = text;
            return true;
        }
        return false;
    }

    bool publish(const Ui& ui) {
        if (ui.recording() || ui.error() != Error::ok || ui.pointer_active()) {
            return false;
        }
        const auto v = ui.view();
        revision_ = v.revision;
        const auto same = [](const Control& a, const Control& b) {
            return a.name == b.name && a.role == b.role && a.selected == b.selected &&
                   a.enabled == b.enabled && a.bounds == b.bounds && a.label == b.label;
        };
        if (v.bounds == bounds_ && v.controls.size() == count_ &&
            std::equal(v.controls.begin(), v.controls.end(), controls_.begin(), same)) {
            return false;
        }
        bounds_ = v.bounds;
        count_ = v.controls.size();
        std::copy(v.controls.begin(), v.controls.end(), controls_.begin());
        ++generation_;
        cancel();
        return true;
    }

    bool request(const Ui& ui, uint32_t generation, size_t index, bool press) {
        if (press_ || generation != generation_ || index >= count_ || !ready(ui)) {
            return false;
        }
        const auto v = ui.view();
        const Control& c = v.controls[index];
        if (!v.actionable(c) || controls_[index].name != c.name) {
            return false;
        }
        pending_ = c.name;
        press_ = press;
        return true;
    }

    void cancel() {
        pending_ = {};
        press_ = false;
    }

    template <class App> bool dispatch(Client<App>& client) {
        const Name name = pending_;
        const bool press = press_;
        cancel();
        auto& target = client.app.ui;
        if (!name || !ready(target) || !target.focus(name.view())) {
            return false;
        }
        if (press) {
            (void)client.input({EventKind::accept});
        }
        return true;
    }

  private:
    bool ready(const Ui& ui) const {
        return revision_ && !ui.recording() && !ui.pointer_active() && ui.error() == Error::ok &&
               ui.view().revision == revision_;
    }
    std::array<Control, control_limit> controls_{};
    std::array<char, 256> message_{};
    Rect bounds_{};
    size_t count_ = 0;
    uint64_t revision_ = 0;
    uint32_t generation_ = 0;
    Name pending_{};
    bool press_ = false;
};
} // namespace rift::host
