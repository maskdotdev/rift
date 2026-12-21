#pragma once
#include "quad_indices.hpp"
#include "scissor.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <rift/sdl.hpp>
#include <string>

namespace rift::sdl {
namespace {
constexpr const char* gles_vertex = R"(#version 300 es
layout(location=0) in vec2 point;
layout(location=1) in vec4 color;
layout(location=2) in vec2 coords;
uniform vec3 screen;
out vec2 uv;
out vec4 tint;
out vec2 pos;
void main() {
    gl_Position = vec4(point * screen.xy + vec2(-1.0, 1.0), 0.0, 1.0);
    pos = point * screen.z;
    uv = coords;
    tint = color;
}
)";
constexpr std::string_view gles_header = R"(#version 300 es
precision highp float;
in vec2 uv;
in vec4 tint;
in vec2 pos;
uniform sampler2D page;
uniform vec4 param[8];
out vec4 result;
#define readPage(point) texture(page, (point))
)";
constexpr std::string_view gles_main = R"(
vec4 fragmentColor() {
    vec2 texel = vec2(1.0) / vec2(textureSize(page, 0));
)";
static_assert(parameter_count == 8);

bool attach(GLuint program, GLenum stage, const char* text) {
    const auto shader = glCreateShader(stage);
    if (!shader) {
        return SDL_SetError("Rift: could not create GLES shader");
    }
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled) {
        glAttachShader(program, shader);
    } else {
        char message[2048]{};
        glGetShaderInfoLog(shader, sizeof message, nullptr, message);
        SDL_SetError("Rift: GLES compilation failed: %s", message);
    }
    glDeleteShader(shader);
    return compiled != 0;
}

GLuint page_name(SDL_Texture* texture) {
    return GLuint(SDL_GetNumberProperty(SDL_GetTextureProperties(texture),
                                        SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
}
} // namespace

struct Shaders::Data {
    SDL_Renderer* renderer = nullptr;
    SDL_GLContext context = nullptr;
    size_t count = 0;
    bool accelerated = false;
    struct Program {
        GLuint name = 0;
        int width = 0, height = 0;
        float scale = 0;
        GLint screen = -1, params = -1;
    };
    std::array<Program, shader_limit> programs{};
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLuint samplers[2]{};
    size_t next_quad = 0;
    ~Data() {
        // A device reset may have created a new context with reused object
        // names. The old context owns (and frees) its own GL resources.
        if (!context || context != SDL_GL_GetCurrentContext()) {
            return;
        }
        for (auto p : programs) {
            if (p.name) {
                glDeleteProgram(p.name);
            }
        }
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
        glDeleteSamplers(2, samplers);
    }
    bool compile(std::span<const FragmentShader> sources) {
        const auto* driver = SDL_GetRendererName(renderer);
        if (!driver || std::strcmp(driver, "opengles2") != 0 || !SDL_FlushRenderer(renderer)) {
            return SDL_SetError("Rift: shaders require an OpenGL ES 3 or WebGL 2 window");
        }
        context = SDL_GL_GetCurrentContext();
        if (!context) {
            return SDL_SetError("Rift: shaders require an OpenGL ES 3 or WebGL 2 window");
        }
        for (size_t i = 0; i < count; ++i) {
            auto& p = programs[i];
            p.name = glCreateProgram();
            std::string code(gles_header);
            code.append(sources[i].helpers).append(gles_main);
            code.append(sources[i].body).append("\n}\nvoid main(){ result = fragmentColor(); }\n");
            if (!p.name || !attach(p.name, GL_VERTEX_SHADER, gles_vertex) ||
                !attach(p.name, GL_FRAGMENT_SHADER, code.c_str())) {
                const std::string detail = SDL_GetError();
                return SDL_SetError("GLES fragment %zu failed to compile. %s", i + 1, detail.c_str());
            }
            glLinkProgram(p.name);
            GLint linked = 0;
            glGetProgramiv(p.name, GL_LINK_STATUS, &linked);
            if (!linked) {
                char message[2048]{};
                glGetProgramInfoLog(p.name, sizeof message, nullptr, message);
                return SDL_SetError("Rift: GLES link failed: %s", message);
            }
            p.screen = glGetUniformLocation(p.name, "screen");
            p.params = glGetUniformLocation(p.name, "param[0]");
        }
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glGenSamplers(2, samplers);
        if (!vao || !vbo || !ebo || !samplers[0] || !samplers[1]) {
            return SDL_SetError("Rift: GLES buffer allocation failed");
        }
        for (int i = 0; i < 2; ++i) {
            const int filter = i ? GL_LINEAR : GL_NEAREST;
            glSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, filter);
            glSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, filter);
            glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ARRAY_BUFFER, Presenter::chunk * 4 * sizeof(SDL_Vertex), nullptr,
                     GL_STREAM_DRAW);
        // Every quad has the same winding. Upload one immutable index buffer.
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof quad_indices, quad_indices.data(), GL_STATIC_DRAW);
        const auto input = [](GLuint index, int size, size_t offset) {
            glEnableVertexAttribArray(index);
            glVertexAttribPointer(index, size, GL_FLOAT, GL_FALSE, sizeof(SDL_Vertex),
                                  reinterpret_cast<const void*>(offset));
        };
        input(0, 2, offsetof(SDL_Vertex, position));
        input(1, 4, offsetof(SDL_Vertex, color));
        input(2, 2, offsetof(SDL_Vertex, tex_coord));
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (glGetError() != GL_NO_ERROR) {
            return SDL_SetError("Rift: GLES shader setup failed");
        }
        accelerated = true;
        return true;
    }
};

bool Shaders::texture_ready(SDL_Texture* texture) const {
    if (SDL_GL_GetCurrentContext() != data_->context || SDL_GetRenderTarget(data_->renderer) ||
        !page_name(texture) || SDL_GetRendererFromTexture(texture) != data_->renderer) {
        return SDL_SetError("Rift: custom GLES draws require a window and a resident GLES texture");
    }
    return true;
}

bool Shaders::submit(std::span<const Batch> batches, std::span<const Material> materials,
                     std::span<SDL_Texture* const> textures, float scale,
                     std::span<const SDL_Vertex> vertices) const {
    // Flush earlier geometry and invalidate SDL's GL state cache before touching
    // the shared context. Our VAO and samplers leave SDL's own objects untouched.
    int w = 0, h = 0;
    if (!SDL_GetRenderOutputSize(data_->renderer, &w, &h) || w <= 0 || h <= 0 ||
        !SDL_FlushRenderer(data_->renderer)) {
        return false;
    }
    glViewport(0, 0, w, h);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(data_->vao);
    glBindBuffer(GL_ARRAY_BUFFER, data_->vbo);
    // Append to the stream. On wrap, orphan the backing store instead of
    // rewriting the vertices that an earlier draw might still be reading.
    const size_t quads = vertices.size() / 4;
    if (data_->next_quad + quads > Presenter::chunk) {
        glBufferData(GL_ARRAY_BUFFER, Presenter::chunk * 4 * sizeof(SDL_Vertex), nullptr,
                     GL_STREAM_DRAW);
        data_->next_quad = 0;
    }
    size_t first = data_->next_quad;
    glBufferSubData(GL_ARRAY_BUFFER, GLintptr(first * 4 * sizeof(SDL_Vertex)),
                    GLsizeiptr(vertices.size_bytes()), vertices.data());
    data_->next_quad += quads;

    Rect clip{};
    uint16_t shader = 0, slot = 0;
    GLuint sampler = 0;
    SDL_Texture* bound = nullptr;
    bool ok = true;
    for (const auto& batch : batches) {
        const auto& material = materials[batch.material - 1];
        auto& p = data_->programs[material.shader - 1];
        auto* texture = textures[batch.page - 1];
        if (clip != batch.clip) {
            clip = batch.clip;
            const auto rect = scissor(clip, scale);
            glScissor(rect.x, h - rect.y - rect.h, rect.w, rect.h);
        }
        if (shader != material.shader) {
            shader = material.shader;
            glUseProgram(p.name);
            // Only Rift writes the uniforms of these private programs.
            if (p.width != w || p.height != h || p.scale != scale) {
                glUniform3f(p.screen, 2.f / float(w), -2.f / float(h), 1 / scale);
                p.width = w;
                p.height = h;
                p.scale = scale;
            }
        }
        if (slot != batch.material && p.params >= 0) {
            glUniform4fv(p.params, parameter_count, material.params.front().data());
        }
        slot = batch.material;
        // Context-wide bindings only belong to Rift within this submission.
        if (bound != texture) {
            SDL_ScaleMode mode{};
            if (!SDL_GetTextureScaleMode(texture, &mode)) {
                ok = false;
                break;
            }
            glBindTexture(GL_TEXTURE_2D, page_name(texture));
            bound = texture;
            const auto next = data_->samplers[mode == SDL_SCALEMODE_LINEAR ? 1 : 0];
            if (sampler != next) {
                glBindSampler(0, next);
                sampler = next;
            }
        }
        // A batch larger than the stream is always submitted alone, one chunk at a time.
        const size_t count = std::min<size_t>(batch.count, quads);
        glDrawElements(GL_TRIANGLES, GLsizei(count * 6), GL_UNSIGNED_SHORT,
                       reinterpret_cast<const void*>(first * 6 * sizeof(uint16_t)));
        first += count;
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindSampler(0, 0);
    glUseProgram(0);
    return ok;
}
bool Shaders::finish() const {
    return glGetError() == GL_NO_ERROR || SDL_SetError("Rift: GLES material draw failed");
}
} // namespace rift::sdl
