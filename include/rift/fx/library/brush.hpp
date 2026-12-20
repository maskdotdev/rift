#pragma once
#include <cmath>
#include <rift/fx/library/catalog.hpp>

namespace rift::fx::library::detail {
using Ink = uint32_t;
constexpr int rnd(float x) {
    return int(x + (x < 0 ? -.5f : .5f));
}
constexpr float sat(float x) {
    return std::clamp(x, 0.f, 1.f);
}
constexpr float out(float x) {
    x = 1.f - sat(x);
    return 1.f - x * x;
}
constexpr float smooth(float x) {
    x = sat(x);
    return x * x * (3.f - 2.f * x);
}
constexpr float ramp(int t, int a, int b) {
    return sat(float(t - a) / float(b - a));
}
constexpr float pulse(float t) {
    return 4.f * t * (1.f - t);
}
constexpr float frac(float x) {
    return x - float(int(x));
} // nonnegative cycles
constexpr int scale(int n, float k) {
    return rnd(float(n) * k);
}
constexpr int mix(int x, int y, float f) {
    return x + scale(y - x, f);
}
constexpr int dx(int angle, int r) {
    return scale(r, cosine(angle));
}
constexpr int dy(int angle, int r) {
    return scale(r, wave(angle));
}
constexpr int pick(uint32_t n, int range) {
    return int(n % uint32_t(range));
}

struct Frame {
    const Cue& cue;
    const Entry& entry;
    const Palette& p;
    int now, t, turn;
    float life, pre;
    Frame(const Cue& c, const Entry& e)
        : cue(c), entry(e), p(c.palette), now(int(e.loop ? c.age_ms % e.time.end_ms : c.age_ms)),
          t(now - int(e.time.impact_ms)), turn(now * 1024 / int(e.time.end_ms)),
          life(sat(float(t) / float(e.time.end_ms - e.time.impact_ms))),
          pre(e.time.impact_ms ? sat(float(now) / float(e.time.impact_ms)) : 1.f) {}
    uint32_t hash(int i) const { return noise(cue.seed, uint32_t(i)); }
    // All emitters use stable offsets. Changing their density drops only the tail.
    float cycle(int i, int speed = 1) const {
        return frac(life * float(speed) + float(hash(i) & 65535u) / 65536.f);
    }
};

// Write complete integer runs instead of rasterising a screen-sized texture.
// A long axial stroke can cost a single mark. The compact tier uses coarser
// contour steps as well as fewer decorative elements.
struct Brush {
    std::span<Mark> dst;
    bool small, mirror;
    int intensity;
    uint32_t limit;
    Sample result{};
    size_t used = 0;
    bool failed = false;
    int alpha = 255;
    int n(int full, int compact) const { return small ? compact : full; }
    void ground() { result.ground_end = used; }
    void body() { result.body_end = used; }
    int particles(int full, int compact) {
        const auto wish = uint32_t(full);
        const uint32_t count = std::min(
            limit - result.particles, (uint32_t(n(full, compact)) * uint32_t(intensity) + 254u) / 255u);
        result.particles += count;
        result.dropped += wish - count;
        return int(count);
    }
    void rect(int x, int y, int w, int h, Ink rgb, int a = 255, bool light = false) {
        if (w <= 0 || h <= 0 || a <= 0 || alpha <= 0) {
            return;
        }
        a = (std::min(a, 255) * alpha * intensity + 32512) / 65025;
        if (a <= 0) {
            return;
        }
        if (used == dst.size() || w > 255 || h > 255) [[unlikely]] {
            failed = true;
            return;
        }
        dst[used++] = {int16_t(mirror ? 1 - x - w : x),
                       int16_t(y),
                       uint8_t(w),
                       uint8_t(h),
                       uint8_t(a),
                       light,
                       rgb & 0xffffffu};
    }
    void glow(int x, int y, int w, int h, Ink rgb, int a) {
        rect(x - w / 2, y - h / 2, w, h, rgb, a, true);
    }
    void dot(int x, int y, Ink rgb, int a = 255, int w = 1) {
        rect(x - w / 2, y - w / 2, w, w, rgb, a);
    }
    void star(int x, int y, int r, Ink rgb, int a = 255) {
        rect(x - r, y, 2 * r + 1, 1, rgb, a);
        rect(x, y - r - 1, 1, 2 * r + 3, rgb, a);
        if (r >= 4 && !small) {
            rect(x - 1, y - 1, 3, 3, rgb, a);
        }
    }
    void line(int x, int y, int u, int v, int w, Ink rgb, int a = 255, int stride = 1) {
        const bool vertical = std::abs(v - y) > std::abs(u - x);
        if (vertical) {
            std::swap(x, y);
            std::swap(u, v);
        }
        if (x > u) {
            std::swap(x, u);
            std::swap(y, v);
        }
        const int len = u - x, rise = v - y;
        const int pieces = std::min(std::abs(rise) + 1, 1 + len / std::max(stride, small ? 4 : 1));
        int start = 0;
        for (int i = 0; i < pieces; ++i) {
            int end = (i + 1) * (len + 1) / pieces;
            int offset =
                y - w / 2 +
                (pieces > 1 ? (i * rise + (rise >= 0 ? 1 : -1) * (pieces - 1) / 2) / (pieces - 1)
                            : rise / 2);
            int at = x + start - w / 2;
            const int length = end - start + w - 1;
            if (vertical) {
                rect(offset, at, w, length, rgb, a);
            } else {
                rect(at, offset, length, w, rgb, a);
            }
            start = end;
        }
    }
    void oval(int x, int y, int rx, int ry, Ink rgb, int a = 255) {
        if (rx <= 0 || ry <= 0) {
            return;
        }
        const int stride = small ? std::max(1, (ry + 2) / 3) : 1;
        int edge = -1, first = -ry;
        for (int j = -ry; j <= ry; j += stride) {
            const float q = float(j + std::min(ry - j, stride - 1) / 2) / float(ry);
            const int e = scale(rx, std::sqrt(std::max(0.f, 1.f - q * q)));
            if (first < j && edge != e) {
                rect(x - edge, y + first, edge * 2 + 1, j - first, rgb, a);
                first = j;
            }
            edge = e;
        }
        rect(x - edge, y + first, edge * 2 + 1, ry - first + 1, rgb, a);
    }
    // An ellipse swept in the direction of increasing angle. One turn = 1024.
    void arc(int x, int y, int rx, int ry, int start, int sweep, int w, Ink rgb, int a = 255,
             int steps = 0) {
        if (rx < 1 || ry < 1 || !sweep) {
            return;
        }
        const int count = steps ? steps : std::max(3, std::abs(sweep) / n(34, 100));
        int u = x + dx(start, rx), v = y + dy(start, ry);
        for (int i = 1; i <= count; ++i) {
            const int k = start + sweep * i / count;
            int nx = x + dx(k, rx), ny = y + dy(k, ry);
            line(u, v, nx, ny, w, rgb, a, small ? std::max(rx, ry) + 1 : 1);
            u = nx;
            v = ny;
        }
    }
    void ring(int x, int y, int rx, int ry, Ink rgb, int a = 255) {
        arc(x, y, rx, ry, 0, 1024, 1, rgb, a);
    }
    // A tapered shaft, specified by its two end radii and center line.
    void taper(int x, int y, int u, int v, int r0, int r1, Ink rgb, int a = 255, int stride = 1) {
        const int length = std::max(1, std::abs(v - y));
        const int dir = v >= y ? 1 : -1;
        const int step = std::max(stride, small ? 1 + length / 6 : 1);
        int start = 0, last_x = x, last_r = r0;
        for (int i = step; i <= length + step; i += step) {
            const int r = r0 + (r1 - r0) * i / length;
            const int mid = x + (u - x) * i / length;
            if (mid == last_x && r == last_r && i <= length) {
                continue;
            }
            const int end = std::min(i, length + 1);
            rect(last_x - last_r, y + (dir > 0 ? start : 1 - end), 2 * last_r + 1, end - start, rgb, a);
            last_x = mid;
            last_r = r;
            start = i;
        }
    }
    Sample finish() {
        if (failed) [[unlikely]] {
            return {.marks = {}, .omitted = true};
        }
        result.marks = dst.first(used);
        return result;
    }
};
} // namespace rift::fx::library::detail
