#include <rift/agent.hpp>

#include <array>
#include <charconv>
#include <cmath>
#include <cstring>

namespace rift::agent {
namespace {
class Writer {
  public:
    explicit Writer(std::span<char> buffer)
        : dst_(buffer.data()), cap_(buffer.size()) {}
    void put(std::string_view str) {
        if (failed_) [[unlikely]] {
            return;
        }
        const size_t n = str.size();
        if (n >= cap_ - used_) [[unlikely]] {
            failed_ = true;
            return;
        }
        if (n) {
            std::memcpy(dst_ + used_, str.data(), n);
            used_ += n;
        }
    }
    void put_char(char ch) {
        if (failed_) [[unlikely]] {
            return;
        }
        if (1u >= cap_ - used_) [[unlikely]] {
            failed_ = true;
            return;
        }
        dst_[used_++] = ch;
    }
    void quoted(std::string_view value) {
        if (failed_) [[unlikely]] {
            return;
        }
        const size_t n = value.size();
        const char* const s = value.data();
        // Fast path: check if there's enough space for an unescaped string and copy in one pass.
        if (n + 2u < cap_ - used_) [[likely]] {
            char* const base = dst_ + used_;
            char* p = base;
            char* const limit = dst_ + cap_ - 1u;
            *p++ = '"';
            for (size_t i = 0; i < n; ++i) {
                const char ch = s[i];
                if (ch == '"' || ch == '\\') [[unlikely]] {
                    if (p + 2 >= limit) [[unlikely]] {
                        failed_ = true;
                        return;
                    }
                    *p++ = '\\';
                }
                if (p >= limit) [[unlikely]] {
                    failed_ = true;
                    return;
                }
                *p++ = ch;
            }
            if (p >= limit) [[unlikely]] {
                failed_ = true;
                return;
            }
            *p++ = '"';
            used_ = size_t(p - dst_);
            return;
        }
        failed_ = true;
    }
    void integer(uint64_t value) {
        if (failed_) [[unlikely]] {
            return;
        }
        char buf[24];
        const auto result = std::to_chars(buf, buf + sizeof buf, value);
        if (result.ec != std::errc{}) [[unlikely]] {
            failed_ = true;
        } else {
            put({buf, size_t(result.ptr - buf)});
        }
    }
    static uint64_t round_nonneg(double d) {
        if (d < 4503599627370496.0) [[likely]] {
            const int64_t t = int64_t(d);
            return uint64_t(t) + uint64_t((d - double(t)) >= 0.5);
        }
        return uint64_t(std::round(d));
    }
    void decimal6(double value) {
        char buf[36];
        char* p = buf;
        if (value < 0) {
            *p++ = '-';
        }
        const uint64_t fixed = round_nonneg(std::abs(value) * 1'000'000.0);
        const uint64_t whole = fixed / 1'000'000u;
        uint32_t frac = uint32_t(fixed - whole * 1'000'000u);
        p = std::to_chars(p, buf + 24, whole).ptr;
        *p++ = '.';
        for (int i = 5; i >= 0; --i) {
            p[i] = char('0' + (frac % 10u));
            frac /= 10u;
        }
        put({buf, size_t((p + 6) - buf)});
    }
    static char* write_decimal2(char* p, double value) {
        if (value < 0) {
            *p++ = '-';
        }
        const uint64_t fixed = round_nonneg(std::abs(value) * 100.0);
        const uint64_t whole = fixed / 100u;
        const uint32_t frac = uint32_t(fixed - whole * 100u);
        p = std::to_chars(p, p + 20, whole).ptr;
        *p++ = '.';
        *p++ = char('0' + (frac / 10u));
        *p++ = char('0' + (frac % 10u));
        return p;
    }
    void rectangle(Rect r, double scale) {
        char buf[128];
        char* p = buf;
        *p++ = '[';
        p = write_decimal2(p, r.x * scale);
        *p++ = ',';
        p = write_decimal2(p, r.y * scale);
        *p++ = ',';
        p = write_decimal2(p, r.w * scale);
        *p++ = ',';
        p = write_decimal2(p, r.h * scale);
        *p++ = ']';
        put({buf, size_t(p - buf)});
    }
    std::string_view finish() {
        if (failed_) {
            used_ = 0;
        }
        if (cap_ != 0) {
            dst_[used_] = 0;
        }
        return {dst_, used_};
    }

  private:
    char* dst_;
    size_t cap_;
    size_t used_ = 0;
    bool failed_ = false;
};

void control(Writer& w, const Control& c, double scale, bool actionable) {
    w.put("{\"id\":");
    w.quoted(c.name.view());
    w.put(",\"role\":");
    w.quoted(describe(c.role));
    w.put(",\"label\":");
    w.quoted(c.label.data());
    w.put(c.enabled ? ",\"enabled\":true" : ",\"enabled\":false");
    w.put(actionable ? ",\"actionable\":true" : ",\"actionable\":false");
    w.put(c.selected ? ",\"selected\":true,\"rect_px\":" : ",\"selected\":false,\"rect_px\":");
    w.rectangle(c.bounds, scale);
    w.put_char('}');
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
    w.decimal6(scale);
    w.put(",\"bounds_px\":");
    w.rectangle(frame.bounds, scale);
    w.put(",\"focus\":");
    w.quoted(ui.focused().view());
    w.put(",\"capture\":");
    w.quoted(ui.captured().view());
    w.put(",\"hover\":");
    w.quoted(ui.hovered().view());
    w.put(ui.navigation() ? ",\"navigation\":true,\"quads\":" : ",\"navigation\":false,\"quads\":");
    w.integer(frame.quads.size());
    w.put(",\"batches\":");
    w.integer(frame.batches.size());
    if (!frame.materials.empty()) {
        w.put(",\"materials\":");
        w.integer(frame.materials.size());
    }
    w.put(",\"culled\":");
    w.integer(frame.culled);
    w.put(",\"controls\":[");
    const bool can_act = ui.error() == Error::ok && !ui.pointer_active();
    const size_t n = frame.controls.size();
    struct BoundsBox {
        float x0, y0, x1, y1;
    };
    std::array<BoundsBox, control_limit> boxes;
    if (can_act && n > 1) {
        for (size_t i = 0; i < n; ++i) {
            const Rect r = frame.controls[i].bounds;
            boxes[i] = {r.x, r.y, r.right(), r.bottom()};
        }
    }
    for (size_t i = 0; i < n; ++i) {
        if (i != 0) {
            w.put_char(',');
        }
        const Control& c = frame.controls[i];
        bool act = false;
        if (can_act && c.enabled) {
            const Point p = c.bounds.center();
            if (c.bounds.contains(p)) {
                act = true;
                for (size_t j = i + 1; j < n; ++j) {
                    const BoundsBox& b = boxes[j];
                    if (p.x >= b.x0 && p.x < b.x1 && p.y >= b.y0 && p.y < b.y1) {
                        act = false;
                        break;
                    }
                }
            }
        }
        control(w, c, scale, act);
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
