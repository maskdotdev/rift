#include <rift/agent.hpp>

#include <charconv>
#include <cmath>
#include <cstring>

namespace rift::agent {
namespace {
class Writer {
  public:
    explicit Writer(std::span<char> buffer) : out_(buffer) {}
    void put(std::string_view str) {
        if (failed_) {
            return;
        }
        if (str.size() >= out_.size() - used_) {
            failed_ = true;
            return;
        }
        if (!str.empty()) {
            std::memcpy(out_.data() + used_, str.data(), str.size());
        }
        used_ += str.size();
    }
    void quoted(std::string_view value) {
        put("\"");
        // All published text is validated UTF-8 without control codes.
        size_t start = 0;
        for (size_t i = 0; i < value.size(); ++i) {
            if (value[i] != '"' && value[i] != '\\') {
                continue;
            }
            put(value.substr(start, i - start));
            put("\\");
            start = i;
        }
        put(value.substr(start));
        put("\"");
    }
    void integer(uint64_t value) {
        char buf[24];
        const auto result = std::to_chars(buf, buf + sizeof buf, value);
        if (result.ec != std::errc{}) {
            failed_ = true;
        } else {
            put({buf, size_t(result.ptr - buf)});
        }
    }
    void decimal(double value, uint32_t divisor) {
        if (value < 0) {
            put("-");
        }
        const uint64_t fixed = uint64_t(std::round(std::abs(value) * divisor));
        integer(fixed / divisor);
        put(".");
        for (uint32_t digit = divisor / 10; digit; digit /= 10) {
            integer((fixed / digit) % 10);
        }
    }
    std::string_view finish() {
        if (failed_) {
            used_ = 0;
        }
        if (!out_.empty()) {
            out_[used_] = 0;
        }
        return {out_.data(), used_};
    }

  private:
    std::span<char> out_;
    size_t used_ = 0;
    bool failed_ = false;
};

void rectangle(Writer& w, Rect r, double scale) {
    w.put("[");
    w.decimal(r.x * scale, 100);
    w.put(",");
    w.decimal(r.y * scale, 100);
    w.put(",");
    w.decimal(r.w * scale, 100);
    w.put(",");
    w.decimal(r.h * scale, 100);
    w.put("]");
}

void control(Writer& w, const Control& c, double scale, bool actionable) {
    w.put("{\"id\":");
    w.quoted(c.name.view());
    w.put(",\"role\":");
    w.quoted(describe(c.role));
    w.put(",\"label\":");
    w.quoted(c.label.data());
    w.put(",\"enabled\":");
    w.put(c.enabled ? "true" : "false");
    w.put(",\"actionable\":");
    w.put(actionable ? "true" : "false");
    w.put(",\"selected\":");
    w.put(c.selected ? "true" : "false");
    w.put(",\"rect_px\":");
    rectangle(w, c.bounds, scale);
    w.put("}");
}
} // namespace

std::string_view inspect(const Ui& ui, float scale, std::span<char> buffer) {
    if (buffer.empty()) {
        return {};
    }
    buffer.front() = 0;
    if (!(scale > 0 && scale <= 64) || ui.recording()) {
        return {};
    }
    const auto frame = ui.view();
    Writer w(buffer);
    w.put("{\"schema\":1,\"revision\":");
    w.integer(frame.revision);
    w.put(",\"error\":");
    w.quoted(describe(ui.error()));
    w.put(",\"scale\":");
    w.decimal(scale, 1'000'000);
    w.put(",\"bounds_px\":");
    rectangle(w, frame.bounds, scale);
    w.put(",\"focus\":");
    w.quoted(ui.focused().view());
    w.put(",\"capture\":");
    w.quoted(ui.captured().view());
    w.put(",\"hover\":");
    w.quoted(ui.hovered().view());
    w.put(",\"navigation\":");
    w.put(ui.navigation() ? "true" : "false");
    w.put(",\"quads\":");
    w.integer(frame.quads.size());
    w.put(",\"batches\":");
    w.integer(frame.batches.size());
    w.put(",\"culled\":");
    w.integer(frame.culled);
    w.put(",\"controls\":[");
    bool comma = false;
    for (const auto& c : frame.controls) {
        if (comma) {
            w.put(",");
        }
        control(w, c, scale, ui.error() == Error::ok && !ui.pointer_active() && frame.actionable(c));
        comma = true;
    }
    w.put("]}");
    return w.finish();
}

Tap tap(Ui& ui, std::string_view name) {
    if (ui.recording() || ui.pointer_active()) {
        return {Status::busy, {}};
    }
    if (ui.error() != Error::ok) {
        return {Status::rejected, {}};
    }
    const View v = ui.view();
    const auto* c = v.find(name);
    if (!c) {
        return {Status::missing, {}};
    }
    if (!c->enabled) {
        return {Status::disabled, {}};
    }
    const auto center = c->bounds.center();
    if (!v.actionable(*c)) {
        return {Status::occluded, {}};
    }
    (void)ui.dispatch({EventKind::down, center});
    const Intent action = ui.dispatch({EventKind::up, center});
    return {action ? Status::activated : Status::rejected, action};
}
} // namespace rift::agent
