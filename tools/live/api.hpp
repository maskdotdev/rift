#pragma once
// Private development boundary. Host and locally built module share the same
// compiler, core headers and standard library. Project types stay on their side.
#include <rift/client.hpp>
#include <rift/reload.hpp>

namespace rift::live {
inline constexpr uint32_t protocol = 7; // Fragment program table and material-aware display lists.
struct Api {
    uint32_t version;
    size_t size, ui_bytes, state_bytes;
    void* (*create)();
    void (*destroy)(void*);
    Ui& (*ui)(void*);
    std::span<const TexturePage> (*pages)();
    std::span<const FragmentShader> (*shaders)();
    Viewport (*viewport)(int, int, Insets, float);
    Error (*render)(void*, Viewport, bool measure);
    void (*presented)(void*, bool interrupted);
    bool (*input)(void*, Event);
    bool (*shortcut)(void*, Shortcut);
    bool (*accelerator)(void*, char);
    bool (*animating)(void*);
    void (*advance)(void*, uint32_t);
    bool (*save)(void*, reload::State&);
    bool (*restore)(void*, const reload::State&);
    bool (*tap)(void*, std::string_view);
    const char* (*inspect)(void*, float);
};
using Entry = const Api* (*)();
} // namespace rift::live
