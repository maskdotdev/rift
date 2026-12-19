#include <rift/sdl.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace rift::sdl {
namespace {
constexpr std::array<float, 256> make_byte_lut() {
    std::array<float, 256> lut{};
    constexpr float scale = 1.f / 255.f;
    for (size_t i = 0; i < 256; ++i) {
        lut[i] = float(i) * scale;
    }
    return lut;
}
inline constexpr auto byte_lut = make_byte_lut();

inline SDL_FColor linear_vertex(Color c) {
    return {byte_lut[c.r], byte_lut[c.g], byte_lut[c.b], byte_lut[c.a]};
}
inline float snap_coord(float x) {
    if (std::fabs(x) < 8388608.f) [[likely]] {
        const double d = double(x);
        return float(int32_t(d + std::copysign(0.5, d)));
    }
    return x;
}
SDL_Rect scissor(Rect r, float scale) {
    const int left = int(std::floor(r.x * scale)), top = int(std::floor(r.y * scale));
    return {left, top, int(std::ceil(r.right() * scale)) - left,
            int(std::ceil(r.bottom() * scale)) - top};
}
template <bool Snap, bool UnitScale>
void expand_chunk(SDL_Vertex* dst, const Quad* src, size_t count, float scale) {
    for (size_t i = 0; i < count; ++i) {
        const Quad& q = src[i];
        const SDL_FColor top = linear_vertex(q.top);
        const SDL_FColor bottom = (q.top == q.bottom) ? top : linear_vertex(q.bottom);
        const float u0 = q.uv.x, v0 = q.uv.y;
        const float u1 = u0 + q.uv.w, v1 = v0 + q.uv.h;
        SDL_Vertex* const v = dst + 4 * i;
        auto pos = [scale](Point p) -> SDL_FPoint {
            const float x = UnitScale ? p.x : p.x * scale;
            const float y = UnitScale ? p.y : p.y * scale;
            // SDL's software rectangle path truncates origins and extents separately.
            // Round shared edges first so adjacent nine-slice tiles never leak.
            if constexpr (Snap) {
                return {snap_coord(x), snap_coord(y)};
            } else {
                return {x, y};
            }
        };
        v[0] = {pos(q.xy[0]), top, {u0, v0}};
        v[1] = {pos(q.xy[1]), top, {u1, v0}};
        v[2] = {pos(q.xy[2]), bottom, {u1, v1}};
        v[3] = {pos(q.xy[3]), bottom, {u0, v1}};
    }
}
} // namespace
Presenter::Presenter() {
    for (size_t i = 0; i < chunk; ++i) {
        const int start = int(i * 4);
        const int order[]{0, 1, 2, 0, 2, 3};
        for (size_t j = 0; j < 6; ++j) {
            indices_[6 * i + j] = start + order[j];
        }
    }
}
bool Presenter::draw(SDL_Renderer* renderer, View view, std::span<SDL_Texture* const> textures,
                     float scale) {
    stats_ = {};
    if (!renderer || !(scale > 0 && scale <= 64) || !valid(view.bounds) || view.bounds.empty() ||
        view.batches.size() > batch_limit || view.quads.size() > quad_limit) {
        return SDL_SetError("Rift: invalid renderer, scale or frame");
    }
    // Preflight all resources before issuing even the first draw.
    size_t next = 0;
    for (const Batch& batch : view.batches) {
        if (batch.first != next || batch.count == 0 || batch.count > view.quads.size() - next ||
            batch.page > textures.size() || (batch.page && !textures[batch.page - 1]) ||
            !valid(batch.clip) || batch.clip.empty()) {
            return SDL_SetError("Rift: invalid batch or missing texture page %u", unsigned(batch.page));
        }
        next += batch.count;
    }
    if (next != view.quads.size()) {
        return SDL_SetError("Rift: incomplete frame");
    }
    if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND)) {
        return false;
    }
    const char* driver = SDL_GetRendererName(renderer);
    const bool snap = driver && std::strcmp(driver, "software") == 0;
    const bool unit_scale = scale == 1.f;
    const Quad* const quads = view.quads.data();
    Rect clip{};
    for (const Batch& batch : view.batches) {
        if (clip != batch.clip) {
            clip = batch.clip;
            const auto rect = scissor(clip, scale);
            if (!SDL_SetRenderClipRect(renderer, &rect)) {
                return false;
            }
            ++stats_.clips;
        }
        SDL_Texture* texture = batch.page ? textures[batch.page - 1] : nullptr;
        for (size_t start = 0; start < batch.count; start += chunk) {
            const size_t count = std::min(chunk, batch.count - start);
            const Quad* const src = quads + batch.first + start;
            if (!snap) {
                if (unit_scale) {
                    expand_chunk<false, true>(vertices_.data(), src, count, scale);
                } else {
                    expand_chunk<false, false>(vertices_.data(), src, count, scale);
                }
            } else {
                if (unit_scale) {
                    expand_chunk<true, true>(vertices_.data(), src, count, scale);
                } else {
                    expand_chunk<true, false>(vertices_.data(), src, count, scale);
                }
            }
            if (!SDL_RenderGeometry(renderer, texture, vertices_.data(), int(count * 4),
                                    indices_.data(), int(count * 6))) {
                SDL_SetRenderClipRect(renderer, nullptr);
                return false;
            }
            stats_.quads += uint32_t(count);
            ++stats_.draws;
        }
    }
    return SDL_SetRenderClipRect(renderer, nullptr);
}
} // namespace rift::sdl
