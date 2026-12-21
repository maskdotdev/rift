#pragma once
// iOS Simulator exposes a Metal device below SDL_GPU's required GPU family.
// The SDL Metal renderer can still lend us its encoder and texture storage.
#include "quad_indices.hpp"
#include "scissor.hpp"
#include "shader_metal.hpp"
#import <CoreVideo/CoreVideo.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <algorithm>

namespace rift::sdl {
namespace {
constexpr auto page_key = "rift.metal.page";
CAMetalLayer* layer(SDL_Renderer* renderer) {
    return (__bridge CAMetalLayer*)SDL_GetRenderMetalLayer(renderer);
}
id<MTLTexture> page_texture(SDL_Texture* texture) {
    return (__bridge id<MTLTexture>)SDL_GetPointerProperty(SDL_GetTextureProperties(texture), page_key,
                                                           nullptr);
}
constexpr std::string_view vertex_source = R"(
struct Input { packed_float2 xy; packed_float4 tint; packed_float2 uv; };
vertex Vertex rift_vertex(uint index [[vertex_id]],
                          const device Input* vertices [[buffer(0)]],
                          constant float2& screen [[buffer(1)]]) {
    const Input v = vertices[index];
    return Vertex{v.tint, v.uv, float4(float2(v.xy) * screen + float2(-1.0, 1.0), 0.0, 1.0)};
}
)";
static_assert(sizeof(SDL_Vertex) == 32 && offsetof(SDL_Vertex, position) == 0 &&
              offsetof(SDL_Vertex, color) == 8 && offsetof(SDL_Vertex, tex_coord) == 24);
// setVertexBytes copies up to 4 KiB into the command buffer.
constexpr size_t block = 4096 / (4 * sizeof(SDL_Vertex));
} // namespace

SDL_Texture* shader_texture(SDL_Renderer* renderer, SDL_Surface* image) {
    auto* target = layer(renderer);
    if (!target) {
        return SDL_CreateTextureFromSurface(renderer, image);
    }
    if (!image || image->format != SDL_PIXELFORMAT_RGBA32) {
        SDL_SetError("Rift: simulator shader textures require an RGBA32 surface");
        return nullptr;
    }
    // Both textures use the same IOSurface. Only the initial upload copies pixels.
    CVPixelBufferRef pixels = nullptr;
    NSDictionary* attributes = @{
        (__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey : @{},
        (__bridge NSString*)kCVPixelBufferMetalCompatibilityKey : @YES
    };
    if (CVPixelBufferCreate(nullptr, size_t(image->w), size_t(image->h), kCVPixelFormatType_32BGRA,
                            (__bridge CFDictionaryRef)attributes, &pixels) != kCVReturnSuccess) {
        SDL_SetError("Rift: could not allocate a simulator texture");
        return nullptr;
    }
    if (CVPixelBufferLockBaseAddress(pixels, 0) != kCVReturnSuccess) {
        CVPixelBufferRelease(pixels);
        SDL_SetError("Rift: could not lock a simulator texture");
        return nullptr;
    }
    const bool copied = SDL_ConvertPixels(
        image->w, image->h, image->format, image->pixels, image->pitch, SDL_PIXELFORMAT_BGRA32,
        CVPixelBufferGetBaseAddress(pixels), int(CVPixelBufferGetBytesPerRow(pixels)));
    CVPixelBufferUnlockBaseAddress(pixels, 0);
    if (!copied) {
        CVPixelBufferRelease(pixels);
        return nullptr;
    }
    auto* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                    width:size_t(image->w)
                                                                   height:size_t(image->h)
                                                                mipmapped:NO];
    desc.usage = MTLTextureUsageShaderRead;
    auto surface = CVPixelBufferGetIOSurface(pixels);
    id<MTLTexture> metal =
        surface ? [target.device newTextureWithDescriptor:desc iosurface:surface plane:0] : nil;
    auto props = SDL_CreateProperties();
    SDL_Texture* page = nullptr;
    if (metal && props &&
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_BGRA32) &&
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, image->w) &&
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, image->h) &&
        SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_METAL_PIXELBUFFER_POINTER, pixels)) {
        page = SDL_CreateTextureWithProperties(renderer, props);
    }
    SDL_DestroyProperties(props);
    CVPixelBufferRelease(pixels);
    if (!metal) {
        SDL_SetError("Rift: could not create a Metal view of the page");
        return nullptr;
    }
    if (page && !SDL_SetPointerPropertyWithCleanup(
                    SDL_GetTextureProperties(page), page_key, (__bridge_retained void*)metal,
                    [](void*, void* p) { CFRelease(p); }, nullptr)) {
        SDL_DestroyTexture(page);
        return nullptr;
    }
    return page;
}

struct Shaders::Data {
    SDL_Renderer* renderer = nullptr;
    size_t count = 0;
    bool accelerated = false;
    id<MTLRenderPipelineState> programs[shader_limit]{};
    id<MTLSamplerState> samplers[2]{};
    id<MTLBuffer> indices = nil;

    bool compile(std::span<const FragmentShader> sources) {
        const char* name = SDL_GetRendererName(renderer);
        if (name && std::strcmp(name, "software") == 0) {
            return true;
        }
        auto* target = layer(renderer);
        id<MTLDevice> device = target.device;
        if (!device) {
            return SDL_SetError("Rift: use the Metal renderer on iOS Simulator");
        }
        static_assert(block <= Presenter::chunk);
        indices = [device newBufferWithBytes:quad_indices.data()
                                      length:block * 6 * sizeof(uint16_t)
                                     options:MTLResourceStorageModeShared];
        auto* filter = [MTLSamplerDescriptor new];
        for (int i = 0; i < 2; ++i) {
            filter.minFilter = filter.magFilter =
                i ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
            samplers[i] = [device newSamplerStateWithDescriptor:filter];
        }
        if (!indices || !samplers[0] || !samplers[1]) {
            return SDL_SetError("Rift: Metal resource setup failed");
        }
        auto* desc = [MTLRenderPipelineDescriptor new];
        auto* color = desc.colorAttachments[0];
        color.pixelFormat = target.pixelFormat;
        color.blendingEnabled = YES;
        color.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
        color.sourceAlphaBlendFactor = MTLBlendFactorOne;
        color.destinationRGBBlendFactor = color.destinationAlphaBlendFactor =
            MTLBlendFactorOneMinusSourceAlpha;
        for (size_t i = 0; i < count; ++i) {
            const auto& shader = sources[i];
            std::string code(metal_header);
            code.append(vertex_source)
                .append(shader.helpers)
                .append(metal_main)
                .append(shader.body)
                .append("\n}\n");
            NSError* failure = nil;
            NSString* source = [NSString stringWithUTF8String:code.c_str()];
            id<MTLLibrary> lib =
                source ? [device newLibraryWithSource:source options:nil error:&failure] : nil;
            if (lib) {
                desc.vertexFunction = [lib newFunctionWithName:@"rift_vertex"];
                desc.fragmentFunction = [lib newFunctionWithName:@"rift_fragment"];
                programs[i] = [device newRenderPipelineStateWithDescriptor:desc error:&failure];
            }
            if (!programs[i]) {
                return SDL_SetError("Rift: Metal program %zu failed. %s", i + 1,
                                    failure ? failure.localizedDescription.UTF8String
                                            : "Invalid source");
            }
        }
        accelerated = true;
        return true;
    }
};

bool Shaders::texture_ready(SDL_Texture* texture) const {
    if (SDL_GetRendererFromTexture(texture) != data_->renderer ||
        (data_->accelerated && (SDL_GetRenderTarget(data_->renderer) || !page_texture(texture)))) {
        return SDL_SetError("Rift: simulator shaders require a window and a shared Metal texture");
    }
    return true;
}

bool Shaders::submit(std::span<const Batch> batches, std::span<const Material> materials,
                     std::span<SDL_Texture* const> textures, float scale,
                     std::span<const SDL_Vertex> vertices) const {
    int w = 0, h = 0;
    if (!SDL_GetRenderOutputSize(data_->renderer, &w, &h) || w <= 0 || h <= 0 ||
        !SDL_FlushRenderer(data_->renderer)) {
        return false;
    }
    id<MTLRenderCommandEncoder> encoder =
        (__bridge id<MTLRenderCommandEncoder>)SDL_GetRenderMetalCommandEncoder(data_->renderer);
    if (!encoder) {
        return SDL_SetError("Rift: missing Metal command encoder");
    }
    const float screen[]{2.f / float(w), -2.f / float(h)};
    [encoder setViewport:MTLViewport{0, 0, double(w), double(h), 0, 1}];
    [encoder setVertexBytes:screen length:sizeof screen atIndex:1];
    const SDL_Rect bounds{0, 0, w, h};
    uint16_t slot = 0, shader = 0;
    for (const auto& batch : batches) {
        const auto count = std::min<size_t>(batch.count, vertices.size() / 4);
        auto part = vertices.first(count * 4);
        vertices = vertices.subspan(part.size());
        const auto clip = scissor(batch.clip, scale);
        SDL_Rect r{};
        if (!SDL_GetRectIntersection(&bounds, &clip, &r)) {
            continue;
        }
        const auto& material = materials[batch.material - 1];
        auto* texture = textures[batch.page - 1];
        SDL_ScaleMode mode{};
        if (!SDL_GetTextureScaleMode(texture, &mode)) {
            return false;
        }
        [encoder setScissorRect:MTLScissorRect{size_t(r.x), size_t(r.y), size_t(r.w), size_t(r.h)}];
        if (shader != material.shader) {
            shader = material.shader;
            [encoder setRenderPipelineState:data_->programs[shader - 1]];
        }
        [encoder setFragmentSamplerState:data_->samplers[mode == SDL_SCALEMODE_LINEAR] atIndex:0];
        [encoder setFragmentTexture:page_texture(texture) atIndex:0];
        if (slot != batch.material) {
            slot = batch.material;
            const Uniforms uniforms{{1 / scale, 0, 0, 0}, material.params};
            [encoder setFragmentBytes:&uniforms length:sizeof uniforms atIndex:0];
        }
        while (!part.empty()) {
            const auto slice = part.first(std::min(block * 4, part.size()));
            [encoder setVertexBytes:slice.data() length:slice.size_bytes() atIndex:0];
            [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:slice.size() / 4 * 6
                                 indexType:MTLIndexTypeUInt16
                               indexBuffer:data_->indices
                         indexBufferOffset:0];
            part = part.subspan(slice.size());
        }
    }
    return true;
}
} // namespace rift::sdl
