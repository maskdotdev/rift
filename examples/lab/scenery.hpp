#pragma once
#include "paint.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace project::paint {
// The same index always describes the same object, independent of load,
// orientation, or how many intermediate frames the host displayed.
inline uint32_t scatter(uint32_t i) {
    i ^= i >> 16;
    i *= 0x7feb352du;
    i ^= i >> 15;
    i *= 0x846ca68bu;
    return i ^ (i >> 16);
}
inline float unit(uint32_t seed, unsigned shift = 0) {
    return float((seed >> shift) & 255) * (1.f / 255.f);
}
inline float fraction(float f) {
    if (std::fabs(f) < 8388608.f) [[likely]] {
        const int32_t i = int32_t(f);
        return f - float(i - int32_t(float(i) > f));
    }
    return f - std::floor(f);
}
// Branchless 1-ULP sin/cos over [-8192, 8192] radians (avoids libm PLT calls).
inline void fast_sincos(float x, float& sn, float& cs) {
    if (!(std::fabs(x) <= 8192.f)) [[unlikely]] {
        sn = std::sin(x);
        cs = std::cos(x);
        return;
    }
    constexpr float inv_pio2 = 0.636619772367581343f;
    constexpr float pio2_1 = 1.5703125f;
    constexpr float pio2_2 = 4.837512969970703125e-4f;
    constexpr float pio2_3 = 7.549789948768648e-8f;
    const float qf = x * inv_pio2;
    const int32_t q = int32_t(qf + std::copysign(0.5f, qf));
    const float fq = float(q);
    const float r = ((x - fq * pio2_1) - fq * pio2_2) - fq * pio2_3;
    const float r2 = r * r;
    const float r4 = r2 * r2;
    const float ps = (-0.16666667f + r2 * 0.0083333338f) +
                     r4 * (-0.00019841270f + r2 * 2.7557319e-6f);
    const float pc = (-0.5f + r2 * 0.041666668f) +
                     r4 * (-0.0013888889f + r2 * 2.4801587e-5f);
    const float s0 = r + (r * r2) * ps;
    const float c0 = 1.f + r2 * pc;
    const uint32_t sb = std::bit_cast<uint32_t>(s0);
    const uint32_t cb = std::bit_cast<uint32_t>(c0);
    const uint32_t swap_mask = 0u - uint32_t(q & 1);
    const uint32_t s1 = sb ^ ((sb ^ cb) & swap_mask);
    const uint32_t c1 = cb ^ ((sb ^ cb) & swap_mask);
    const uint32_t neg_s = uint32_t(q & 2) << 30;
    const uint32_t neg_c = uint32_t((q + 1) & 2) << 30;
    sn = std::bit_cast<float>(s1 ^ neg_s);
    cs = std::bit_cast<float>(c1 ^ neg_c);
}
inline float fast_sin(float x) {
    float s, c;
    fast_sincos(x, s, c);
    return s;
}
#if defined(__SSE2__)
inline void fast_sincos4(const __m128 vx, __m128& sn, __m128& cs) {
    const __m128 sign_mask = _mm_set1_ps(-0.0f);
    const __m128 qf = _mm_mul_ps(vx, _mm_set1_ps(0.636619772367581343f));
    const __m128 half = _mm_or_ps(_mm_and_ps(qf, sign_mask), _mm_set1_ps(0.5f));
    const __m128i qi = _mm_cvttps_epi32(_mm_add_ps(qf, half));
    const __m128 fq = _mm_cvtepi32_ps(qi);
    __m128 r = _mm_sub_ps(vx, _mm_mul_ps(fq, _mm_set1_ps(1.5703125f)));
    r = _mm_sub_ps(r, _mm_mul_ps(fq, _mm_set1_ps(4.837512969970703125e-4f)));
    r = _mm_sub_ps(r, _mm_mul_ps(fq, _mm_set1_ps(7.549789948768648e-8f)));
    const __m128 r2 = _mm_mul_ps(r, r);
    const __m128 r4 = _mm_mul_ps(r2, r2);
    const __m128 ps = _mm_add_ps(
        _mm_add_ps(_mm_set1_ps(-0.16666667f), _mm_mul_ps(r2, _mm_set1_ps(0.0083333338f))),
        _mm_mul_ps(r4, _mm_add_ps(_mm_set1_ps(-0.00019841270f),
                                  _mm_mul_ps(r2, _mm_set1_ps(2.7557319e-6f)))));
    const __m128 s0 = _mm_add_ps(r, _mm_mul_ps(_mm_mul_ps(r, r2), ps));
    const __m128 pc = _mm_add_ps(
        _mm_add_ps(_mm_set1_ps(-0.5f), _mm_mul_ps(r2, _mm_set1_ps(0.041666668f))),
        _mm_mul_ps(r4, _mm_add_ps(_mm_set1_ps(-0.0013888889f),
                                  _mm_mul_ps(r2, _mm_set1_ps(2.4801587e-5f)))));
    const __m128 c0 = _mm_add_ps(_mm_set1_ps(1.f), _mm_mul_ps(r2, pc));
    const __m128i one = _mm_set1_epi32(1);
    const __m128i two = _mm_set1_epi32(2);
    const __m128 swap_ps = _mm_castsi128_ps(_mm_cmpeq_epi32(_mm_and_si128(qi, one), one));
    const __m128 s1 = _mm_or_ps(_mm_and_ps(swap_ps, c0), _mm_andnot_ps(swap_ps, s0));
    const __m128 c1 = _mm_or_ps(_mm_and_ps(swap_ps, s0), _mm_andnot_ps(swap_ps, c0));
    const __m128 neg_s = _mm_castsi128_ps(_mm_slli_epi32(_mm_and_si128(qi, two), 30));
    const __m128 neg_c = _mm_castsi128_ps(_mm_slli_epi32(_mm_and_si128(_mm_add_epi32(qi, one), two), 30));
    sn = _mm_xor_ps(s1, neg_s);
    cs = _mm_xor_ps(c1, neg_c);
}
#endif
inline Color fade(Color c, float alpha) {
    c.a = uint8_t(float(c.a) * std::clamp(alpha, 0.f, 1.f));
    return c;
}
inline Color tint(Color a, Color b, float t) {
    const auto lerp = [t](int x, int y) { return uint8_t(float(x) + float(y - x) * t); };
    return {lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a)};
}
inline Point at(Rect r, float u, float v) {
    return {r.x + u * r.w, r.y + v * r.h};
}
inline Point polar(Point p, float angle, float length) {
    float s, c;
    fast_sincos(angle, s, c);
    return {p.x + c * length, p.y + s * length};
}
inline void spark(Ui& ui, Point p, float r, Color c) {
    ui.line({p.x - r, p.y}, {p.x + r, p.y}, r * .22f, c);
    ui.line({p.x, p.y - r}, {p.x, p.y + r}, r * .22f, c);
    dot(ui, p, r * .6f, paper);
}
} // namespace project::paint
