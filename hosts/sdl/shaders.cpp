#include <rift/sdl.hpp>

#include <cstring>
#include <new>
#include <string>
#include <utility>

#ifdef RIFT_SDL_GLES
#include "shader_gles.hpp"
#elif defined(RIFT_SDL_SIMULATOR_METAL)
#include "shader_simulator.hpp"
#else
#include "shader_gpu.hpp"
#endif

namespace rift::sdl {
bool Shaders::load(SDL_Renderer* renderer, std::span<const FragmentShader> programs) {
    if (!renderer || programs.size() > shader_limit) {
        return SDL_SetError("Rift: invalid shader renderer or program count");
    }
    if (programs.empty()) {
        release();
        return true;
    }
    constexpr size_t source_limit = 64 * 1024;
    for (const auto& program : programs) {
        if (program.body.empty() || program.body.size() > source_limit ||
            program.helpers.size() > source_limit - program.body.size() ||
            program.body.find('\0') != std::string_view::npos ||
            program.helpers.find('\0') != std::string_view::npos) {
            return SDL_SetError("Rift: invalid fragment source (empty, embedded NUL or over 64 KiB)");
        }
    }
    Shaders next;
    next.data_ = new (std::nothrow) Data{};
    if (!next.data_) {
        return SDL_OutOfMemory();
    }
    auto& data = *next.data_;
    data.renderer = renderer;
    data.count = programs.size();
    if (!data.compile(programs)) {
        const std::string detail = SDL_GetError();
        next.release();
        return SDL_SetError("Rift: shader load failed. %s", detail.c_str());
    }
    swap(next);
    return true;
}

void Shaders::swap(Shaders& other) {
    std::swap(data_, other.data_);
}
void Shaders::release() {
    delete std::exchange(data_, nullptr);
}
bool Shaders::accelerated() const {
    return data_ && data_->accelerated;
}
bool Shaders::validate(SDL_Renderer* renderer, std::span<const Material> materials) const {
    if (!data_ || renderer != data_->renderer || materials.size() > material_limit) {
        return SDL_SetError("Rift: incompatible shader table");
    }
    for (const auto& material : materials) {
        if (!material.valid(data_->count)) {
            return SDL_SetError("Rift: invalid shader or uniform data");
        }
    }
    return true;
}
} // namespace rift::sdl
