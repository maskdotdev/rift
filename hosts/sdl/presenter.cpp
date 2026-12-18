#include <rift/sdl.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace rift::sdl {
namespace {
constexpr SDL_FColor linear_vertex(Color c) {
    constexpr float scale = 1.f / 255.f;
    return {c.r * scale, c.g * scale, c.b * scale, c.a * scale};
}
SDL_Rect scissor(Rect r, float scale) {
    const int left = int(std::floor(r.x * scale)), top = int(std::floor(r.y * scale));
    return {left, top, int(std::ceil(r.right() * scale)) - left,
            int(std::ceil(r.bottom() * scale)) - top};
}
void expand(SDL_Vertex* dst, const Quad& q, float scale, bool snap) {
    const auto top = linear_vertex(q.top), bottom = linear_vertex(q.bottom);
    const auto position = [&](size_t i) {
        const float x = q.xy[i].x * scale, y = q.xy[i].y * scale;
        // SDL's software rectangle path truncates origins and extents separately.
        // Round shared edges first so adjacent nine-slice tiles never leak.
        return snap ? SDL_FPoint{std::round(x), std::round(y)} : SDL_FPoint{x, y};
    };
    dst[0] = {position(0), top, {q.uv.x, q.uv.y}};
    dst[1] = {position(1), top, {q.uv.right(), q.uv.y}};
    dst[2] = {position(2), bottom, {q.uv.right(), q.uv.bottom()}};
    dst[3] = {position(3), bottom, {q.uv.x, q.uv.bottom()}};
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
            for (size_t i = 0; i < count; ++i) {
                expand(vertices_.data() + 4 * i, view.quads[batch.first + start + i], scale, snap);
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
