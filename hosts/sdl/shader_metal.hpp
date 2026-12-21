#pragma once
#include <rift/sdl.hpp>
#include <string_view>

namespace rift::sdl {
namespace {
// SDL's textured vertex shader exports tint at location 0 and UV at 1.
// Keep the uniform layout to complete vec4 registers on every backend.
constexpr std::string_view metal_header = R"(
#include <metal_stdlib>
using namespace metal;
using vec2 = float2;
using vec3 = float3;
using vec4 = float4;
struct Vertex {
    float4 tint [[user(locn0)]];
    float2 uv [[user(locn1)]];
    float4 position [[position]];
};
struct Uniforms { float4 frame; float4 values[8]; };
#define readPage(point) page.sample(pageSampler, (point))
)";
constexpr std::string_view metal_main = R"(
fragment float4 rift_fragment(Vertex input [[stage_in]],
                              constant Uniforms& data [[buffer(0)]],
                              texture2d<float> page [[texture(0)]],
                              sampler pageSampler [[sampler(0)]]) {
    const float2 uv = input.uv;
    const float4 tint = input.tint;
    const float2 pos = input.position.xy * data.frame.x;
    const float2 texel = 1.0f / float2(page.get_width(), page.get_height());
    constant float4* param = data.values;
)";
static_assert(parameter_count == 8);
struct Uniforms {
    std::array<float, 4> frame;
    Parameters values;
};
static_assert(sizeof(Uniforms) == 9 * 16);
} // namespace
} // namespace rift::sdl
