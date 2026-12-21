#include "scissor.hpp"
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
// SDL 3.4's software triangle sampler stores a source texel coordinate times
// the destination determinant in a signed int. Each axis has one fractional
// bit. Bound either triangle by its box, allowing for pixel snapping.
bool needs_untextured_fill(const Quad& quad, Rect white, const SDL_Texture& page, float scale) {
    if (quad.uv != white) {
        return false;
    }
    const auto& p = quad.xy;
    const auto [left, right] = std::minmax({p[0].x, p[1].x, p[2].x, p[3].x});
    const auto [top, bottom] = std::minmax({p[0].y, p[1].y, p[2].y, p[3].y});
    const double width = double(right * scale) - double(left * scale) + 1;
    const double height = double(bottom * scale) - double(top * scale) + 1;
    const double texel =
        std::ceil(std::max(white.right() * float(page.w), white.bottom() * float(page.h)));
    return 4 * width * height * texel > INT32_MAX;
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
                     float scale, const Shaders* shaders) {
    stats_ = {};
    if (!renderer || !(scale > 0 && scale <= 64) || !valid(view.bounds) || view.bounds.empty() ||
        view.batches.size() > batch_limit || view.quads.size() > quad_limit) {
        return SDL_SetError("Rift: invalid renderer, scale or frame");
    }
    if (!view.materials.empty()) {
        if (!shaders) {
            return SDL_SetError("Rift: missing shader table");
        }
        if (!shaders->validate(renderer, view.materials)) {
            return false;
        }
    }
    // Preflight all resources before issuing even the first draw.
    size_t next = 0;
    for (const Batch& batch : view.batches) {
        if (batch.first != next || batch.count == 0 || batch.count > view.quads.size() - next ||
            batch.page > textures.size() || (batch.page && !textures[batch.page - 1]) ||
            !valid(batch.clip) || batch.clip.empty() || batch.material > view.materials.size() ||
            (batch.material && !batch.page)) {
            return SDL_SetError("Rift: invalid batch or missing texture page %u", unsigned(batch.page));
        }
        if (batch.material && !shaders->texture_ready(textures[batch.page - 1])) {
            return false;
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
    const bool software = driver && std::strcmp(driver, "software") == 0;
    const bool unit_scale = scale == 1.f;
    Rect clip{};
#ifndef RIFT_SDL_DIRECT
    struct Restore {
        SDL_Renderer* renderer;
        bool bound = false;
        ~Restore() {
            if (bound) {
                SDL_SetGPURenderState(renderer, nullptr);
            }
        }
    } restore{renderer};
#endif
    auto remaining = view.batches;
    while (!remaining.empty()) {
        const Batch& batch = remaining.front();
        size_t draws = 1, total = batch.count;
        bool set_clip = clip != batch.clip;
#ifdef RIFT_SDL_DIRECT
        // One vertex upload can feed multiple draws, even across clip and
        // texture changes. Never combine an oversized batch with another one.
        if (batch.material && !software) {
            ++stats_.clips;
            while (draws < remaining.size()) {
                const Batch& next_batch = remaining[draws];
                if (!next_batch.material || total + next_batch.count > chunk) {
                    break;
                }
                stats_.clips += uint32_t(next_batch.clip != remaining[draws - 1].clip);
                total += next_batch.count;
                ++draws;
            }
            set_clip = false;
            clip = {}; // Reapply SDL's clip when returning from direct draws.
        }
#endif
        if (set_clip) {
            clip = batch.clip;
            const auto rect = scissor(clip, scale);
            if (!SDL_SetRenderClipRect(renderer, &rect)) {
                return false;
            }
            ++stats_.clips;
        }
        SDL_Texture* page = batch.page ? textures[batch.page - 1] : nullptr;
#ifndef RIFT_SDL_DIRECT
        const Material* material = batch.material ? &view.materials[batch.material - 1] : nullptr;
        if (!software && (material || restore.bound)) {
            if (!shaders->bind(page, material, scale)) {
                SDL_SetRenderClipRect(renderer, nullptr);
                return false;
            }
            restore.bound = material != nullptr;
        }
#endif
        auto quads = view.quads.subspan(batch.first, total);
        while (!quads.empty()) {
            SDL_Texture* texture = page;
            size_t count = std::min(chunk, quads.size());
            // Only split software batches around oversized white samples.
            // Real artwork keeps its texture, clip and paint order.
            if (software && page && batch.page == view.white.page) {
                const auto untextured = [&](size_t i) {
                    return needs_untextured_fill(quads[i], view.white.uv, *page, scale);
                };
                const bool solid = untextured(0);
                texture = solid ? nullptr : page;
                size_t run = 1;
                while (run < count && untextured(run) == solid) {
                    ++run;
                }
                count = run;
            }
            const Quad* const src = quads.data();
            if (!software) {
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
            bool submitted;
#ifdef RIFT_SDL_DIRECT
            if (batch.material && !software) {
                submitted = shaders->submit(remaining.first(draws), view.materials, textures, scale,
                                            {vertices_.data(), count * 4});
            } else
#endif
            {
                submitted = SDL_RenderGeometry(renderer, texture, vertices_.data(), int(count * 4),
                                               indices_.data(), int(count * 6));
            }
            if (!submitted) {
                SDL_SetRenderClipRect(renderer, nullptr);
                return false;
            }
            stats_.quads += uint32_t(count);
            stats_.draws += uint32_t(draws);
            quads = quads.subspan(count);
        }
        remaining = remaining.subspan(draws);
    }
    if (!SDL_SetRenderClipRect(renderer, nullptr)) {
        return false;
    }
#ifdef RIFT_SDL_GLES
    return view.materials.empty() || shaders->finish();
#else
    return true;
#endif
}
} // namespace rift::sdl
