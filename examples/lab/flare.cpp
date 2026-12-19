#include "scenery.hpp"
#include <array>

namespace project::paint {
namespace {
constexpr float waterline = .745f;

struct SinCos {
    float s, c;
};
constexpr size_t flare_table_size = 640;
const auto unit_phase = [] {
    std::array<SinCos, flare_table_size> t{};
    for (size_t i = 0; i < flare_table_size; ++i) {
        const float a = float(i);
        t[i] = {std::sin(a), std::cos(a)};
    }
    return t;
}();
const auto flicker_phase = [] {
    std::array<SinCos, flare_table_size> t{};
    for (size_t i = 0; i < flare_table_size; ++i) {
        const float a = 2.9f * float(i);
        t[i] = {std::sin(a), std::cos(a)};
    }
    return t;
}();
const auto ridge_v = [] {
    std::array<std::array<float, 89>, 3> out{};
    for (int ridge = 0; ridge < 3; ++ridge) {
        const float k = float(ridge);
        for (int index = 0; index <= 88; ++index) {
            const float u = float(index) / 88;
            const float h = .15f + .054f * std::sin(15 * u + 3 * k) + .027f * std::sin(31 * u + k) +
                            .025f * unit(scatter(uint32_t(index) + 143)) - .052f * k;
            out[size_t(ridge)][size_t(index)] = waterline - h * (.59f + std::abs(u - .5f));
        }
    }
    return out;
}();

void lake(Ui& ui, Rect f, float time) {
    const float size = std::min(f.w, f.h);
    const float shore = at(f, 0, waterline).y;
    ui.gradient({f.x, f.y, f.w, shore - f.y}, rgb(0x060c23), rgb(0x462758));
    ui.gradient({f.x, shore, f.w, f.bottom() - shore}, rgb(0x271e44), rgb(0x060f21));
    light(ui, at(f, .46f, .3f), size * 1.59f, rgb(0x243674, 118));
    float star_s, star_c;
    fast_sincos(time * tau * 45, star_s, star_c);
    for (uint32_t i = 0; i < 185; ++i) {
        const auto seed = scatter(700 + i);
        const auto p = at(f, unit(seed), unit(seed, 8) * .64f);
        const auto ph = unit_phase[i];
        const float shimmer = .62f + .33f * (ph.s * star_c + ph.c * star_s);
        const auto c = fade(rgb(0xbddfff), shimmer);
        dot(ui, p, .7f + 1.6f * unit(seed, 16), c);
        if (i % 21 == 0) {
            light(ui, p, 14, c);
        }
    }
    // A broken ridgeline and its reflection leave a dark edge behind the light.
    constexpr Color ridge_tops[]{rgb(0x372458), rgb(0x1b2042), rgb(0x070f23)};
    const float step_x = f.w / 88.f;
    for (int ridge = 0; ridge < 3; ++ridge) {
        const auto& rv = ridge_v[size_t(ridge)];
        const auto top = ridge_tops[ridge];
        Point a{f.x, f.y + rv[0] * f.h};
        for (int i = 0; i < 88; ++i) {
            const Point b{f.x + float(i + 1) * step_x, f.y + rv[size_t(i + 1)] * f.h};
            ui.polygon({a, b, {b.x, shore}, {a.x, shore}}, top, rgb(0x0b132d));
            if (ridge == 2) {
                ui.polygon({{{a.x, shore},
                             {b.x, shore},
                             {b.x, shore + (shore - b.y) * .42f},
                             {a.x, shore + (shore - a.y) * .42f}}},
                           rgb(0x081121), rgb(0x10172b, 92));
            }
            a = b;
        }
    }
    for (uint32_t i = 0; i < 87; ++i) {
        const auto seed = scatter(i + 312);
        const float x = f.x + unit(seed) * f.w;
        const float height = size * (.003f + .014f * unit(seed, 8));
        ui.fill({x, shore - height, height * .71f, height}, rgb(0x080e1c));
        const auto c = i % 3 ? rgb(0xffbb7b) : rgb(0xff6547);
        dot(ui, {x, shore - 2}, 1 + unit(seed, 16), c);
        ui.fill({x, shore + 2, 1, unit(seed, 8) * 12}, fade(c, .34f));
    }
    float water_s, water_c;
    fast_sincos(time * tau * 27, water_s, water_c);
    for (uint32_t i = 0; i < 165; ++i) {
        const auto seed = scatter(i + 4321);
        const auto ph = unit_phase[i];
        const auto p = at(f, unit(seed) + .013f * (ph.s * water_c + ph.c * water_s),
                          waterline + unit(seed, 8) * .25f);
        ui.image(centered(p, size * (.01f + .17f * unit(seed, 16)), 1.6f), disc, rgb(0x61bcff, 24));
    }
}

struct Burst {
    Point center;
    Color fire, core;
    float age, reach, strength, gravity;
};

void bloom(Ui& ui, Rect f, const Burst& shell, uint32_t n, uint32_t seed, float finale, float time) {
    const float u = shell.age;
    const float size = std::min(f.w, f.h);
    const float ground = at(f, 0, waterline).y;
    const float tail = std::max(0.f, u - .165f);
    // Radial drag slows the head as gravity bends each trail downward.
    const float radius = 1 - std::exp(-4.1f * u);
    const float previous = 1 - std::exp(-4.1f * tail);
    const float intensity = shell.strength;
    light(ui, shell.center, shell.reach * (1.3f + radius), fade(shell.fire, intensity * .55f));
    light(ui, shell.center, shell.reach * (.2f + radius * .52f), fade(shell.core, intensity * .77f));
    const float x = shell.center.x;
    const float lift = std::clamp((u - .85f) / .15f, 0.f, 1.f);
    if (lift > 0) {
        const float height = ground - shell.center.y;
        const float y = ground - height * lift * (2 - lift);
        const Point head{x, y};
        ui.line({x, y + std::min(54.f, ground - y)}, head, 1.3f, gold);
        light(ui, head, 31, shell.fire);
        dot(ui, head, 4, paper);
    }
    const float inv_n = 1.f / float(n);
    const float w_base = std::clamp(size * .0037f, .92f, 2.7f);
    const float reach_r = shell.reach * radius;
    const float reach_p = shell.reach * previous;
    const float head_y_base = shell.center.y + shell.gravity * u * u;
    const float tail_y_base = shell.center.y + shell.gravity * tail * tail;
    float flick_s, flick_c, ref_s, ref_c;
    fast_sincos(time * tau * 179, flick_s, flick_c);
    fast_sincos(time * tau * 69, ref_s, ref_c);
    auto emit_spark = [&](uint32_t i, float rnd, float still, Point p, Point q, Point side, float w) {
        const float flick = i < flare_table_size
                                ? (flicker_phase[i].s * flick_c + flicker_phase[i].c * flick_s)
                                : fast_sin(2.9f * float(i) + time * tau * 179);
        const float alpha = intensity * (.72f + .28f * flick) * still;
        const auto fire = i % 7 == 0 ? shell.core : shell.fire;
        const auto color = tint(fire, shell.core, .62f * rnd);
        ui.polygon({q, q, {p.x + side.x, p.y + side.y}, {p.x - side.x, p.y - side.y}},
                   fade(fire, .10f * alpha), fade(color, alpha));
        dot(ui, p, w * 1.5f, fade(shell.core, alpha * 1.53f));
        if ((i & 3u) == 0) {
            light(ui, p, w * 8, fade(fire, alpha * .87f));
        }
        if (i % 3 == 0) {
            const float y = ground + (ground - p.y) * .34f;
            const float wave_v = i < flare_table_size
                                     ? (unit_phase[i].s * ref_c + unit_phase[i].c * ref_s)
                                     : fast_sin(float(i) + time * tau * 69);
            const float shift = size * (.004f + .023f * rnd) * wave_v;
            const float width = size * (.006f + .04f * rnd);
            ui.image(centered({p.x + shift, y}, width, 1.1f + 1.1f * rnd), disc,
                     fade(color, alpha * .83f));
        }
    };
    uint32_t i = 0;
#if defined(__SSE2__)
    const __m128 v_one = _mm_set1_ps(1.f);
    const __m128 v_tau = _mm_set1_ps(tau);
    const __m128 v_inv_n = _mm_set1_ps(inv_n);
    const __m128 v_jit = _mm_set1_ps(.007f);
    const __m128 v_finale = _mm_set1_ps(finale);
    const __m128 v_x = _mm_set1_ps(x);
    const __m128 v_reach_r = _mm_set1_ps(reach_r);
    const __m128 v_reach_p = _mm_set1_ps(reach_p);
    const __m128 v_u = _mm_set1_ps(u);
    const __m128 v_tail = _mm_set1_ps(tail);
    const __m128 v_hy = _mm_set1_ps(head_y_base);
    const __m128 v_ty = _mm_set1_ps(tail_y_base);
    const __m128 v_wbase = _mm_set1_ps(w_base);
    const __m128 v_eps = _mm_set1_ps(.0001f);
    const __m128 v_055 = _mm_set1_ps(.55f);
    for (; i + 4 <= n; i += 4) {
        const uint32_t b0 = scatter(i + seed), b1 = scatter(i + 1 + seed);
        const uint32_t b2 = scatter(i + 2 + seed), b3 = scatter(i + 3 + seed);
        alignas(16) float rnd_a[4]{unit(b0, 16), unit(b1, 16), unit(b2, 16), unit(b3, 16)};
        alignas(16) float u8_a[4]{unit(b0, 8), unit(b1, 8), unit(b2, 8), unit(b3, 8)};
        alignas(16) float z_a[4]{unit(b0) * 2 - 1, unit(b1) * 2 - 1, unit(b2) * 2 - 1,
                                 unit(b3) * 2 - 1};
        alignas(16) float ring_a[4]{i % 3 == 0 ? .49f : .93f, (i + 1) % 3 == 0 ? .49f : .93f,
                                    (i + 2) % 3 == 0 ? .49f : .93f, (i + 3) % 3 == 0 ? .49f : .93f};
        alignas(16) float still_a[4]{.59f + .41f * unit(b0, 24), .59f + .41f * unit(b1, 24),
                                     .59f + .41f * unit(b2, 24), .59f + .41f * unit(b3, 24)};
        const __m128 v_i = _mm_set_ps(float(i + 3), float(i + 2), float(i + 1), float(i));
        const __m128 v_rnd = _mm_load_ps(rnd_a);
        const __m128 v_u8 = _mm_load_ps(u8_a);
        const __m128 v_z = _mm_load_ps(z_a);
        const __m128 v_ring = _mm_load_ps(ring_a);
        const __m128 v_angle =
            _mm_mul_ps(v_tau, _mm_add_ps(_mm_mul_ps(v_i, v_inv_n), _mm_mul_ps(v_jit, v_u8)));
        const __m128 v_sphere = _mm_mul_ps(
            _mm_sqrt_ps(_mm_sub_ps(v_one, _mm_mul_ps(v_z, v_z))),
            _mm_add_ps(_mm_set1_ps(.78f), _mm_mul_ps(_mm_set1_ps(.22f), v_rnd)));
        const __m128 v_speed =
            _mm_add_ps(v_sphere, _mm_mul_ps(_mm_sub_ps(v_ring, v_sphere), v_finale));
        __m128 v_sn, v_cs;
        fast_sincos4(v_angle, v_sn, v_cs);
        const __m128 v_vx = _mm_mul_ps(v_cs, v_speed);
        const __m128 v_vy = _mm_mul_ps(v_sn, v_speed);
        const __m128 v_drift = _mm_mul_ps(_mm_sub_ps(v_rnd, _mm_set1_ps(.5f)), _mm_set1_ps(.35f));
        const __m128 v_px = _mm_add_ps(v_x, _mm_mul_ps(v_reach_r, _mm_add_ps(v_vx, _mm_mul_ps(v_drift, v_u))));
        const __m128 v_py = _mm_add_ps(v_hy, _mm_mul_ps(v_reach_r, v_vy));
        const __m128 v_qx = _mm_add_ps(v_x, _mm_mul_ps(v_reach_p, _mm_add_ps(v_vx, _mm_mul_ps(v_drift, v_tail))));
        const __m128 v_qy = _mm_add_ps(v_ty, _mm_mul_ps(v_reach_p, v_vy));
        const __m128 v_w = _mm_mul_ps(v_wbase, _mm_add_ps(_mm_set1_ps(.54f), _mm_mul_ps(_mm_set1_ps(.64f), v_rnd)));
        const __m128 v_dx = _mm_sub_ps(v_px, v_qx);
        const __m128 v_dy = _mm_sub_ps(v_py, v_qy);
        const __m128 v_d2 = _mm_add_ps(v_eps, _mm_add_ps(_mm_mul_ps(v_dx, v_dx), _mm_mul_ps(v_dy, v_dy)));
        const __m128 v_inv = _mm_div_ps(_mm_mul_ps(v_055, v_w), _mm_sqrt_ps(v_d2));
        const __m128 v_sx = _mm_sub_ps(_mm_setzero_ps(), _mm_mul_ps(v_dy, v_inv));
        const __m128 v_sy = _mm_mul_ps(v_dx, v_inv);
        alignas(16) float px_a[4], py_a[4], qx_a[4], qy_a[4], sx_a[4], sy_a[4], w_a[4];
        _mm_store_ps(px_a, v_px);
        _mm_store_ps(py_a, v_py);
        _mm_store_ps(qx_a, v_qx);
        _mm_store_ps(qy_a, v_qy);
        _mm_store_ps(sx_a, v_sx);
        _mm_store_ps(sy_a, v_sy);
        _mm_store_ps(w_a, v_w);
        for (uint32_t k = 0; k < 4; ++k) {
            emit_spark(i + k, rnd_a[k], still_a[k], {px_a[k], py_a[k]}, {qx_a[k], qy_a[k]},
                       {sx_a[k], sy_a[k]}, w_a[k]);
        }
    }
#endif
    for (; i < n; ++i) {
        const auto bits = scatter(i + seed);
        const float rnd = unit(bits, 16);
        const float angle = tau * (float(i) * inv_n + .007f * unit(bits, 8));
        const float z = unit(bits) * 2 - 1;
        const float sphere = std::sqrt(1 - z * z) * (.78f + .22f * rnd);
        const float ring_radius = i % 3 == 0 ? .49f : .93f;
        const float speed = sphere + (ring_radius - sphere) * finale;
        float sn, cs;
        fast_sincos(angle, sn, cs);
        const float vx = cs * speed, vy = sn * speed;
        const float drift = (rnd - .5f) * .35f;
        const auto p = Point{x + reach_r * (vx + drift * u), head_y_base + reach_r * vy};
        const Point q{x + reach_p * (vx + drift * tail), tail_y_base + reach_p * vy};
        const float still = .59f + .41f * unit(bits, 24);
        const float w = w_base * (.54f + .64f * rnd);
        const float dx = p.x - q.x, dy = p.y - q.y;
        const float inv = .55f * w / std::sqrt(.0001f + dx * dx + dy * dy);
        emit_spark(i, rnd, still, p, q, {-dy * inv, dx * inv}, w);
    }
}

} // namespace

void flare(Ui& ui, const Model& m, Rect f) {
    const float time = float(m.time_ms) / float(cycle_ms);
    const float size = std::min(f.w, f.h);
    const float finale = m.blend();
    lake(ui, f, time);
    struct Shell {
        float x, y, offset, radius;
        uint32_t color, core;
    };
    constexpr Shell pattern[]{{.16f, .43f, .68f, .195f, 0x489cff, 0x99feff},
                              {.74f, .25f, .17f, .217f, 0xff325e, 0xffddaa},
                              {.82f, .51f, .85f, .17f, 0x905aff, 0xe3beff},
                              {.31f, .29f, .41f, .235f, 0x1dd5db, 0xf2ffff},
                              {.53f, .39f, .25f, .275f, 0xff8025, 0xfff3bd}};
    // Split the exact preset between five shells. The last shell receives
    // any remainder so changing the load never changes the launch sequence.
    const uint32_t each = m.workload() / uint32_t(std::size(pattern));
    for (uint32_t i = 0; i < std::size(pattern); ++i) {
        const auto& shape = pattern[i];
        const float u = fraction(time * 40 + shape.offset);
        const float gain = std::min(1.f, u * 13) * std::clamp((1 - u) * 1.88f, 0.f, 1.f);
        const float reach = size * shape.radius * (1 + .17f * finale);
        const Burst burst{
            at(f, shape.x, shape.y),       rgb(shape.color), rgb(shape.core), u, reach, gain,
            reach * (.81f - .61f * finale)};
        const auto count = i + 1 == std::size(pattern) ? m.workload() - each * i : each;
        bloom(ui, f, burst, count, 1501 * (i + 1), finale, time);
    }
}
} // namespace project::paint
