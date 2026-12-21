#pragma once
#include "shader_metal.hpp"
#include <string>
#ifdef RIFT_SHADERC
#include <shaderc/shaderc.h>
#endif

namespace rift::sdl {
namespace {
#ifdef RIFT_SHADERC
// SDL GPU reserves sets 2 and 3 for fragment textures and uniforms.
constexpr std::string_view vulkan_header = R"(#version 450
layout(location=0) in vec4 tint;
layout(location=1) in vec2 uv;
layout(location=0) out vec4 result;
layout(set=2, binding=0) uniform sampler2D page;
layout(set=3, binding=0, std140) uniform Uniforms { vec4 frame; vec4 param[8]; };
#define readPage(point) texture(page, (point))
)";
constexpr std::string_view vulkan_main = R"(
vec4 fragmentColor() {
    vec2 pos = gl_FragCoord.xy * frame.x;
    vec2 texel = frame.yz;
)";
struct Compiler {
    shaderc_compiler_t instance = nullptr;
    ~Compiler() {
        if (instance) {
            shaderc_compiler_release(instance);
        }
    }
    SDL_GPUShader* compile(SDL_GPUDevice* device, const FragmentShader& source,
                           SDL_GPUShaderCreateInfo info) {
        if (!instance) {
            instance = shaderc_compiler_initialize();
        }
        if (!instance) {
            SDL_SetError("Unable to initialize shaderc");
            return nullptr;
        }
        std::string code(vulkan_header);
        code.append(source.helpers).append(vulkan_main).append(source.body);
        code.append("\n}\nvoid main(){ result = fragmentColor(); }\n");
        const auto result = shaderc_compile_into_spv(
            instance, code.data(), code.size(), shaderc_fragment_shader, "rift.frag", "main", nullptr);
        if (!result) {
            SDL_SetError("Unable to compile SPIR-V");
            return nullptr;
        }
        SDL_GPUShader* shader = nullptr;
        if (shaderc_result_get_compilation_status(result) == shaderc_compilation_status_success) {
            info.format = SDL_GPU_SHADERFORMAT_SPIRV;
            info.entrypoint = "main";
            info.code = reinterpret_cast<const Uint8*>(shaderc_result_get_bytes(result));
            info.code_size = shaderc_result_get_length(result);
            shader = SDL_CreateGPUShader(device, &info);
        } else {
            SDL_SetError("%s", shaderc_result_get_error_message(result));
        }
        shaderc_result_release(result);
        return shader;
    }
};
#endif
} // namespace

struct Shaders::Data {
    SDL_Renderer* renderer = nullptr;
    SDL_GPUDevice* device = nullptr;
    size_t count = 0;
    bool accelerated = false;
    struct Program {
        SDL_GPUShader* shader = nullptr;
        // SDL flushes queued draws before overwriting their uniform storage.
        // Cache exact values including scale and texel size across texture changes.
        struct Binding {
            SDL_GPURenderState* state = nullptr;
            Uniforms value{};
        };
        std::array<Binding, 8> bindings{};
        size_t next = 0;
    };
    std::array<Program, shader_limit> programs{};

    ~Data() {
        for (auto& p : programs) {
            for (auto& binding : p.bindings) {
                if (binding.state) {
                    SDL_DestroyGPURenderState(binding.state);
                }
            }
            if (p.shader) {
                SDL_ReleaseGPUShader(device, p.shader);
            }
        }
    }

    bool compile(std::span<const FragmentShader> sources) {
        const char* name = SDL_GetRendererName(renderer);
        if (name && std::strcmp(name, "software") == 0) {
            return true; // Deliberate unshaded replay on the software renderer.
        }
        device = SDL_GetGPURendererDevice(renderer);
        if (!device) {
            return SDL_SetError("Rift: use an SDL GPU renderer for native shaders");
        }
        const auto formats = SDL_GetGPUShaderFormats(device);
        const bool metal = formats & SDL_GPU_SHADERFORMAT_MSL;
#ifdef RIFT_SHADERC
        Compiler compiler;
        if (!metal && !(formats & SDL_GPU_SHADERFORMAT_SPIRV)) {
            return SDL_SetError("Rift: select the Metal or Vulkan GPU driver");
        }
#else
        if (!metal) {
            return SDL_SetError("Rift: use Metal or rebuild with RIFT_SHADERC=ON for Vulkan");
        }
#endif
        for (size_t i = 0; i < count; ++i) {
            const auto& shader = sources[i];
            SDL_GPUShaderCreateInfo info{};
            info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
            info.num_samplers = 1;
            info.num_uniform_buffers = 1;
            auto& p = programs[i];
            if (metal) {
                std::string code(metal_header);
                code.append(shader.helpers).append(metal_main).append(shader.body).append("\n}\n");
                info.code = reinterpret_cast<const Uint8*>(code.data());
                info.code_size = code.size();
                info.entrypoint = "rift_fragment";
                info.format = SDL_GPU_SHADERFORMAT_MSL;
                p.shader = SDL_CreateGPUShader(device, &info);
            }
#ifdef RIFT_SHADERC
            else {
                p.shader = compiler.compile(device, shader, info);
            }
#endif
            if (!p.shader) {
                const std::string detail = SDL_GetError();
                return SDL_SetError("%s fragment %zu failed to compile. %s", metal ? "Metal" : "Vulkan",
                                    i + 1, detail.c_str());
            }
            SDL_GPURenderStateCreateInfo desc{};
            desc.fragment_shader = p.shader;
            for (auto& binding : p.bindings) {
                binding.state = SDL_CreateGPURenderState(renderer, &desc);
                if (!binding.state) {
                    return false;
                }
            }
        }
        accelerated = true;
        return true;
    }
};

bool Shaders::texture_ready(SDL_Texture* texture) const {
    if (SDL_GetRendererFromTexture(texture) != data_->renderer ||
        texture == SDL_GetRenderTarget(data_->renderer)) {
        return SDL_SetError("Rift: shader requires a separate source on the same renderer");
    }
    return true;
}

bool Shaders::bind(SDL_Texture* texture, const Material* material, float scale) const {
    if (!material) {
        return SDL_SetGPURenderState(data_->renderer, nullptr);
    }
    auto& program = data_->programs[material->shader - 1];
    const Uniforms uniforms{{1 / scale, 1 / float(texture->w), 1 / float(texture->h), 0},
                            material->params};
    // Zero-initialized entries cannot match a positive reciprocal scale.
    for (auto& binding : program.bindings) {
        if (std::memcmp(&binding.value, &uniforms, sizeof uniforms) == 0) {
            return SDL_SetGPURenderState(data_->renderer, binding.state);
        }
    }
    // On wrap, SDL flushes any queued draws still referencing this state.
    auto& binding = program.bindings[program.next];
    if (!SDL_SetGPURenderStateFragmentUniforms(binding.state, 0, &uniforms, sizeof uniforms)) {
        return false;
    }
    binding.value = uniforms;
    program.next = (program.next + 1) % program.bindings.size();
    return SDL_SetGPURenderState(data_->renderer, binding.state);
}
} // namespace rift::sdl
