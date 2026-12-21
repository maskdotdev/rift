#pragma once
#include <cmath>
#include <rift/sdl.hpp>

namespace rift::sdl {
inline SDL_Rect scissor(Rect r, float scale) {
    const int left = int(std::floor(r.x * scale)), top = int(std::floor(r.y * scale));
    return {left, top, int(std::ceil(r.right() * scale)) - left,
            int(std::ceil(r.bottom() * scale)) - top};
}
} // namespace rift::sdl
