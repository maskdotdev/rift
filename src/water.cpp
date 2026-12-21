#include <algorithm>
#include <cmath>
#include <rift/water.hpp>

namespace rift::water {
namespace {
constexpr bool dimensions(size_t size, uint16_t w, uint16_t h) {
    return w && h && w <= side_limit && h <= side_limit && size == size_t(w) * h;
}
constexpr uint64_t lifetime = 1280;
// One hash and smooth periodic phase per world site. Integer wrapping makes
// skipped frames and very long sessions cost the same as adjacent frames.
uint32_t mix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    return h ^ (h >> 16);
}
float wave(uint32_t phase) {
    const float a = float(phase & 4095u) * (1.f / 2048.f);
    const float t = 1.f - std::abs(1.f - a);
    return t * t * (3.f - 2.f * t);
}
float half_span(Rect box, Point p) {
    return std::min({p.x - box.x, box.right() - p.x, p.y - box.y, box.bottom() - p.y});
}
} // namespace

bool distance(std::span<uint8_t> a, uint16_t w, uint16_t h) {
    if (!dimensions(a.size(), w, h)) {
        return false;
    }
    const size_t n = a.size();
    // The forward and reverse passes each see four neighbours. No flood queue.
    for (size_t y = 0; y < h; ++y) {
        for (size_t x = 0; x < w; ++x) {
            const size_t i = y * w + x;
            if (!a[i]) {
                continue;
            }
            unsigned d = x ? a[i - 1] : 255u;
            if (y) {
                d = std::min(d, unsigned(a[i - w]));
                if (x) {
                    d = std::min(d, unsigned(a[i - w - 1]));
                }
                if (x + 1 < w) {
                    d = std::min(d, unsigned(a[i - w + 1]));
                }
            }
            a[i] = uint8_t(std::min(d + 1, 255u));
        }
    }
    for (size_t i = n; i-- > 0;) {
        if (a[i] <= 1) {
            continue;
        }
        const size_t x = i % w;
        unsigned d = x + 1 < w ? a[i + 1] : 255u;
        if (i + w < n) {
            d = std::min(d, unsigned(a[i + w]));
            if (x) {
                d = std::min(d, unsigned(a[i + w - 1]));
            }
            if (x + 1 < w) {
                d = std::min(d, unsigned(a[i + w + 1]));
            }
        }
        a[i] = uint8_t(std::min(d + 1, unsigned(a[i])));
    }
    return true;
}
Rect Field::bounds() const {
    return {origin.x, origin.y, cell * columns, cell * rows};
}
bool Field::usable() const {
    const auto b = bounds();
    return dimensions(depth.size(), columns, rows) && cell >= .001f && valid(b) && b.right() > b.x &&
           b.bottom() > b.y;
}
Rect Field::clearance(Point p) const {
    if (!usable() || !bounds().contains(p)) {
        return {};
    }
    const int x = int((p.x - origin.x) / cell), y = int((p.y - origin.y) / cell);
    if (x >= columns || y >= rows) {
        return {};
    }
    const int r = int(depth[size_t(y) * columns + size_t(x)]) - 1;
    if (r < 0) {
        return {};
    }
    const auto left = std::max(x - r, 0), top = std::max(y - r, 0);
    const auto right = std::min(x + r + 1, int(columns)), bottom = std::min(y + r + 1, int(rows));
    return {origin.x + float(left) * cell, origin.y + float(top) * cell, float(right - left) * cell,
            float(bottom - top) * cell};
}
bool Field::wet(Point p) const {
    return !clearance(p).empty();
}

Stats paint(Ui& ui, Field f, Brushes b, Surface s) {
    Stats stats;
    if (!ui.validate_image(b.glow) || !ui.validate_image(b.ripple) || !ui.validate_image(b.caustic) ||
        !ui.validate_image(b.crest) || !ui.validate_image(b.stone) || !ui.validate_image(b.spark)) {
        return stats;
    }
    if (!f.usable() || !s.spacing || s.spacing > side_limit || s.budget > surface_limit ||
        s.detail > Detail::full) {
        ui.reject(Error::geometry);
        return stats;
    }
    const auto visible = intersect(ui.clip(), f.bounds());
    if (s.detail == Detail::still || visible.empty() || !s.budget || ui.error() != Error::ok) {
        return stats;
    }
    const float cell = f.cell;
    const auto tick = uint32_t(s.time_ms);
    const bool low = s.detail == Detail::low;
    int step = int(s.spacing) * (low ? 2 : 1);
    // Choose a uniform stride from the whole viewport, independent of the
    // camera's sub-cell position. Bound probes even on a fully dry map.
    const auto sites = [&](float span, int cells) {
        return std::min(float((cells + step - 1) / step), std::ceil(span / (cell * float(step))) + 3.f);
    };
    while (step < side_limit &&
           sites(ui.clip().w, f.columns) * sites(ui.clip().h, f.rows) > float(s.budget)) {
        step *= 2;
        stats.limited = true;
    }
    const auto first = [&](float x) { return std::max(0, (int(x / cell) / step - 1) * step); };
    const int x0 = first(visible.x - f.origin.x), y0 = first(visible.y - f.origin.y);
    const int x1 = std::min(int(f.columns), int((visible.right() - f.origin.x) / cell) + step + 1);
    const int y1 = std::min(int(f.rows), int((visible.bottom() - f.origin.y) / cell) + step + 1);
    const float unit = cell * float(s.spacing);
    const auto count = uint32_t((x1 - x0 + step - 1) / step) * uint32_t((y1 - y0 + step - 1) / step);
    // Reserve one base detail for each remaining world site. Dry, clipped or
    // sparse sites return their share. A cluster of glints can never starve
    // the far bank. Only the surplus can go to stones, foam and glints.
    const auto surplus = uint32_t(s.budget) - std::min(uint32_t(s.budget), count);
    for (int j = y0; j < y1; j += step) {
        for (int i = x0; i < x1; i += step) {
            if (stats.probes >= s.budget || stats.quads >= s.budget) {
                stats.limited = true;
                return stats;
            }
            uint32_t allowance = surplus + stats.probes;
            ++stats.probes;
            const auto h = mix(s.seed ^ uint32_t(i) * 0x9e3779b1u ^ uint32_t(j) * 0x41c64e6du);
            const int x = i + int((h & 255u) * uint32_t(std::min(step, f.columns - i)) / 256u),
                      y = j + int(((h >> 8) & 255u) * uint32_t(std::min(step, f.rows - j)) / 256u);
            const auto depth = f.depth[size_t(y) * f.columns + size_t(x)];
            if (!depth) {
                continue;
            }
            const Point p{f.origin.x + (float(x) + .5f) * cell, f.origin.y + (float(y) + .5f) * cell};
            const float room = cell * std::min({float(depth) - .5f, float(x) + .5f, float(y) + .5f,
                                                float(f.columns - x) - .5f, float(f.rows - y) - .5f});
            const float pulse = wave((h >> 16) + tick * (1 + ((h >> 8) & 1u)));
            const float drift = wave(h + tick);
            const bool shallow = depth <= s.spacing * 2;
            const auto stamp = [&](Image im, float dx, float w, float hh, uint32_t ink, float alpha) {
                if (alpha < 1) {
                    return;
                }
                if (stats.quads >= allowance) {
                    stats.limited = true;
                    return;
                }
                const auto rect = centered({p.x + dx, p.y}, w, hh);
                if (intersect(rect, visible).empty()) {
                    return;
                }
                ui.image(rect, im, rgb(ink, uint8_t(alpha)));
                ++stats.quads;
            };
            const float width = std::min(room * 1.5f, unit * (.58f + float((h >> 18) & 15u) * .034f));
            const float dx = width * (drift - .5f) * .28f;
            // Stones keep their anchor and size. Only the light above them moves.
            if (!low && b.stone.page && shallow && depth > 1 && (h & 0x300000u) == 0) {
                const auto span = width * (.28f + .028f * float((h >> 24) & 7u));
                stamp(b.stone, 0, span, span * .61f, s.night ? 0x83b4e3 : 0xaff4da, s.night ? 94.f : 156.f);
            }
            // Turn a spare crest along the coast. The local distance gradient
            // supplies the normal. Slide toward the bank as the wave breaks.
            if (!low && depth > 1 && depth <= s.spacing && x && y && x + 1 < f.columns &&
                y + 1 < f.rows && stats.quads < allowance) {
                const auto k = size_t(y) * f.columns + size_t(x);
                const int sx = f.depth[k + 1] - f.depth[k - 1],
                          sy = f.depth[k + f.columns] - f.depth[k - f.columns];
                if (sx || sy) {
                    const float inv = 1.f / float(std::max(std::abs(sx), std::abs(sy)));
                    const float nx = float(sx) * inv, ny = float(sy) * inv;
                    const float reach = cell * float(depth - 1) * (.58f + .32f * drift);
                    const Point q{p.x - nx * reach, p.y - ny * reach};
                    const auto clear = f.clearance(q);
                    const float half = std::min(half_span(clear, q) * .77f, unit * .38f);
                    const float w = (std::abs(ny) + .22f * std::abs(nx)) * half;
                    const float height = (std::abs(nx) + .22f * std::abs(ny)) * half;
                    if (half > .32f * cell &&
                        !intersect(visible, centered(q, w * 2, height * 2)).empty()) {
                        const float tx = ny * half, ty = -nx * half, a = nx * half * .22f,
                                    v = ny * half * .22f;
                        const auto ink = rgb(s.night ? 0x83c8ff : 0xd7fff5,
                                             uint8_t((.24f + .76f * pulse) * (s.night ? 112 : 207)));
                        ui.image_quad({{{q.x - tx - a, q.y - ty - v},
                                        {q.x + tx - a, q.y + ty - v},
                                        {q.x + tx + a, q.y + ty + v},
                                        {q.x - tx + a, q.y - ty + v}}},
                                      b.crest, ink, ink);
                        ++stats.quads;
                    }
                }
            }
            ++allowance;
            if (!low && shallow && depth > 2 && (h & 0x10000u)) {
                stamp(b.caustic, dx, width, width * .6f, s.night ? 0x86ddff : 0xa4fff6,
                      (.18f + .82f * pulse) * (s.night ? 74 : 130));
            } else {
                const float k = (.3f + .7f * pulse);
                stamp(b.crest, dx, width * k, width * .13f, s.night ? 0x99ddff : 0xc8fff9,
                      k * (shallow ? 135 : 89));
            }
            if (pulse > .67f && (h & 0x40000u) == 0 && room > unit * .16f) {
                const float t = (pulse - .67f) * (1.f / .33f);
                const float span = width * (.07f + .27f * t);
                stamp(b.glow, dx, span * 2.25f, span * 1.63f, 0xbbefff, t * 104);
                stamp(b.crest, dx, span, unit * .09f, s.night ? 0xe4fbff : 0xfffee0, t * 252);
                if (!low && t > .36f) {
                    if (b.spark.page) {
                        stamp(b.spark, dx, span * 1.13f, span * 1.32f, 0xffffee, (t - .36f) * 380);
                    } else {
                        stamp(b.glow, dx, unit * .055f, span, 0xffffff, (t - .36f) * 380);
                    }
                }
            }
        }
    }
    return stats;
}

void reflect(Ui& ui, Field f, Rect body, Image image, uint64_t time_ms, Color tint, bool flip_x) {
    if (!ui.validate_image(image)) {
        return;
    }
    if (!image.page) {
        return ui.reject(Error::texture);
    }
    if (!f.usable() || !valid(body)) {
        return ui.reject(Error::geometry);
    }
    const Point feet{body.center().x, body.bottom()};
    if (body.empty() || !f.wet(feet)) {
        return;
    }
    constexpr float edges[]{0, .24f, .46f, .65f, .83f, 1};
    const float length = body.h * .42f;
    const Rect uv = image.uv;
    for (size_t i = 0; i + 1 < std::size(edges); ++i) {
        const float a = edges[i], k = edges[i + 1];
        const auto y0 = feet.y + length * (a + .036f * a), y1 = feet.y + length * (k - .056f * a);
        const float x = feet.x + body.w * (wave(uint32_t(time_ms) + uint32_t(i) * 1209u) - .5f) *
                                     (.025f + .095f * a);
        const auto safe = f.clearance({x, (y0 + y1) * .5f});
        const auto box = intersect(safe, {x - body.w * .5f, y0, body.w, y1 - y0});
        if (box.empty()) {
            continue;
        }
        const float u =
            flip_x ? (x + body.w * .5f - box.right()) / body.w : (box.x - x + body.w * .5f) / body.w;
        const float dv = (k - a) / (y1 - y0);
        const float v = 1 - k + (y1 - box.bottom()) * dv;
        const float u0 = uv.x + std::max(0.f, u) * uv.w, v0 = uv.y + std::max(0.f, v) * uv.h;
        const float w = std::min(uv.right() - u0, uv.w * (box.w / body.w));
        const float h = std::min(uv.bottom() - v0, uv.h * (box.h * dv));
        if (!(w > 0 && h > 0)) {
            continue;
        }
        const float left = flip_x ? box.right() : box.x, right = flip_x ? box.x : box.right();
        auto near = tint, far = tint;
        near.a = uint8_t(tint.a * (1.f - a * .86f));
        far.a = uint8_t(tint.a * (1.f - k * .86f));
        ui.image_quad({{{left, box.bottom()}, {right, box.bottom()}, {right, box.y}, {left, box.y}}},
                      {image.page, {u0, v0, w, h}}, far, near);
    }
}
void waterline(Ui& ui, Field f, Brushes b, Point feet, float width, uint64_t time_ms) {
    if (!ui.validate_image(b.ripple) || !ui.validate_image(b.glow)) {
        return;
    }
    if (!f.usable() || !valid(feet) || !(width >= 0 && width <= coordinate_limit)) {
        return ui.reject(Error::geometry);
    }
    const auto safe = f.clearance(feet);
    if (safe.empty()) {
        return;
    }
    const float r = std::min(width * .5f, half_span(safe, feet));
    if (r <= 0) {
        return;
    }
    ui.image(centered(feet, 2 * r, r * .58f), b.glow, rgb(0x062c42, 152));
    const float d = r * (1.64f + .36f * wave(uint32_t(time_ms) * 2u));
    ui.image(centered(feet, d, d * .25f), b.ripple, rgb(0x9ff5ff, 160));
}
void Wake::track(uint64_t ms, Point p, bool wet) {
    if (!wet || !valid(p)) {
        return clear();
    }
    const float dx = p.x - last_.x, dy = p.y - last_.y, d = dx * dx + dy * dy;
    if (!tracking_ || ms < last_time_ || ms - last_time_ > lifetime || d > 64.f * 64.f) {
        clear();
        tracking_ = true;
    } else {
        if (ms - last_time_ < 100 || d < .25f) {
            return;
        }
        // Normalise only on accepted steps (at most ten times a second).
        const float inv = 1.f / std::sqrt(d);
        rings_[next_] = {last_, {dx * inv, dy * inv}, ms};
        next_ = (next_ + 1) % wake_limit;
        count_ = std::min(count_ + 1, wake_limit);
    }
    last_ = p;
    last_time_ = ms;
}
bool Wake::active(uint64_t ms) const {
    return count_ && ms >= last_time_ && ms - last_time_ < lifetime;
}
void Wake::draw(Ui& ui, Field field, Image ripple, uint64_t ms, Point origin, float scale,
                float radius) const {
    if (!ui.validate_image(ripple)) {
        return;
    }
    if (!field.usable() || !valid(origin) ||
        !(scale > 0 && scale <= coordinate_limit && radius >= 0 && radius <= coordinate_limit * .5f)) {
        return ui.reject(Error::geometry);
    }
    if (!active(ms)) {
        return;
    }
    for (size_t i = 0; i < count_; ++i) {
        const auto& ring = rings_[i];
        if (ms < ring.born || ms - ring.born >= lifetime) {
            continue;
        }
        const float t = float(ms - ring.born) / float(lifetime);
        const Point p{origin.x + ring.at.x * scale, origin.y + ring.at.y * scale};
        const auto safe = field.clearance(p);
        if (safe.empty()) {
            continue;
        }
        const float r = std::min(radius * (.15f + t * (1.47f - .62f * t)), half_span(safe, p));
        if (r > 0) {
            // The front half of one ripple forms a curved wake. Rotate it
            // with the accepted step, flatten the vertical axis, and keep
            // every corner inside the known square (.79² + .58² < 1).
            auto arc = ripple;
            arc.uv.h *= .5f;
            const auto dir = ring.direction;
            const auto point = [&](float cross, float along) {
                return Point{p.x + r * (dir.x * along - dir.y * cross),
                             p.y + r * .68f * (dir.y * along + dir.x * cross)};
            };
            const auto alpha = uint8_t(227 * (1 - t) * (1 - .33f * t));
            ui.image_quad(
                {{point(-.79f, .12f), point(.79f, .12f), point(.79f, -.58f), point(-.79f, -.58f)}}, arc,
                rgb(0xe1ffff, alpha), rgb(0x9ee5fe, uint8_t(alpha * 3 / 5)));
        }
    }
}
} // namespace rift::water
