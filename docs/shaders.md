# Fragment shaders

A fragment shader computes the color of a pixel inside a textured quad.
Use one for a moving pool of light, a wave that bends a reflection or a rim
that follows the opaque pixels of a sprite. [Moonwake](../examples/moonwake/README.md)
uses three programs for all three effects. The normal text and button batches
can share the same display list.

For ready-made effects, start with the [shader effects library](shader-fx.md).
[Prism](../examples/prism/README.md) includes all of its artwork. Run
`./rift play --project examples/prism` to try lighting, water and six sprite
effects, or study how it binds only the materials used in each frame.

To try Moonwake, first [import its local Fractara artwork](../examples/moonwake/README.md).
The shader API and its core tests have no game asset dependencies.

## Add a shader

Declare a static program table on the project’s `App`. The example below
fades an image toward a tint while preserving its alpha.

<!-- snippet: shaders -->
```cpp
inline static constexpr std::array shaders{
    rift::FragmentShader{R"(
        vec4 ink = readPage(uv) * tint;
        vec4 dye = param[0];
        return vec4(mix(ink.rgb, dye.rgb, dye.a), ink.a);
    )"}
};
```

Inside the frame's paint callback, supply the parameters and select the
material for the drawing operations it should affect. Here `art` is a
`rift::Image` on a nonzero page and `area` is its destination.

<!-- snippet: materials -->
```cpp
rift::Material blue{1};
blue.params[0] = {0.08f, 0.65f, 1.0f, 0.45f};
const std::array table{blue};
ui.materials(shaders.size(), table);
{
    rift::MaterialScope shade(ui, 1);
    ui.image(area, art);
}
// The previous selection is restored here.
```

Programs and materials both start at **1**. A material picks one program and
provides eight four-component float parameters. Several materials can use one
program with different values. Use `ui.use_material(0)` for ordinary drawing.
A nonzero `Sprite::material` overrides the surrounding material for that
sprite. Zero inherits the surrounding material. Sorting still uses layer,
ground depth and submission order.

## Write a portable fragment

Give `FragmentShader` a function body returning `vec4` and optionally a second
string with pure helper functions. The host wraps this source in a full
fragment program. Keep the strings alive through host setup and reload. Use
trusted project source and keep the combined size within 64 KiB per program.
The host compiles it when loading resources. No shader files are read by
the core.

| Input | Meaning |
| --- | --- |
| `uv` | Interpolated coordinate on the full texture page. Atlas rectangles retain their page coordinates. |
| `readPage(point)` | Sample the current page with its configured filter. Clamp coordinates to the sprite's own tile when offsetting samples in an atlas. |
| `texel` | `vec2(1 / pageWidth, 1 / pageHeight)` in texture coordinates. |
| `tint` | Interpolated vertex color including opacity, from 0 to 1. Multiply it into the result to honor the draw tint. |
| `pos` | Logical screen position with the origin at the top left and Y increasing downward. |
| `param[0]` … `param[7]` | Per-material `vec4` values. Supply time, lights and other changing state explicitly. |

Return straight-alpha RGBA. Use the shared Metal and GLSL syntax such as
`float`, `vec2`, `vec3`, `vec4`, `mix`, `clamp`, `sin` and `smoothstep`. Use
decimal literals for floats and pass inputs explicitly to helper functions.
The host provides the entry point, texture, sampler, uniforms and vertex
stage. This API covers a single sampled page per fragment. Additional
texture bindings, compute kernels, custom vertex stages and reading the
current render target are outside this contract.

## Frame and resource lifetime

- Call `Ui::materials` once before selecting a nonzero slot. Rift validates
  the whole table before copying it into the inactive bank. A second call
  in the same frame, an empty table, more than 32 materials or a program
  count above 16 rejects the frame with `Error::material`.
- The same error applies to an invalid slot, a program index outside
  1 through the declared count, a nonfinite parameter or a shaded batch on
  texture page zero. To shade a solid shape, pass a white image from a
  nonzero page to `Ui::begin`.
- Adjacent quads can batch when page, clip and material all match.
  `View::materials` and `Batch::material` belong to the same published
  frame. A host must finish reading it before the next successful finish.
- The SDL host compiles the entire program table and loads all pages before
  replacing the old set. A rejected live shader edit leaves the last working
  program and game state in place. Start a shader project with a nonempty
  program table so the window opens on the appropriate renderer. Restart
  `rift dev` when adding the first shader to an ordinary project.
- The SDL GPU backend caches pipelines by shader address. Rift reuses
  identical fragment sources on the same renderer and keeps each compiled
  variant alive until that renderer is destroyed. Releasing a shader set
  frees its bindings. Animate parameters instead of generating new source
  strings. Restart the preview to reclaim all variants after a long series
  of distinct shader edits.
- A custom SDL host can call `sdl::Shaders::load(renderer, programs)` and pass
  `&shaders` as the last argument of `Presenter::draw`. Use RGBA,
  straight-alpha textures owned by the same renderer. The supplied
  `sdl::Textures` loader handles RGB and indexed PNG conversion. For custom
  pages, pass an `SDL_PIXELFORMAT_RGBA32` surface to
  `sdl::shader_texture(renderer, surface)`. On iOS Simulator this lets SDL and
  the shader sample the same storage. An ordinary SDL texture lacks the
  Metal view needed by simulator shaders. Release programs and textures on
  the renderer thread before destroying the renderer.

## Backends and verification

| Target | How to run |
| --- | --- |
| macOS and supported iOS devices | SDL GPU with Metal. No extra compiler dependency. |
| iOS Simulator | SDL Metal renderer with a shared command encoder. Uses the same fragment source as the device build. |
| Android | OpenGL ES 3 window using the SDL GLES renderer. |
| Browser | WebGL 2. Use `./rift build --project examples/moonwake --html out/Moonwake.html` with Emscripten and a new output path. |
| Desktop Vulkan | Install shaderc headers and the shared library. Set `RIFT_SHADERC=ON` and `SDL_GPU_DRIVER=vulkan` for the local CLI, or pass `-DRIFT_SHADERC=ON` to CMake. Make the shaderc library available at runtime. |
| Software and headless tools | Inspection and replay validate the display list. Software capture draws the same geometry and colors without evaluating the fragment code. |

The default desktop build has no shaderc dependency. The optional Vulkan path
compiles GLSL to SPIR-V. The Windows cross-export command does not bundle a
Vulkan compiler. Use a shaderc-enabled native build for that path. Direct3D
shader compilation is unsupported.

The native GPU renderer keeps eight sets of uniform values per program.
The shader reads the page dimensions from the bound texture. Pages of
different sizes can share a uniform set when their parameters and display
scale match exactly. When all slots are occupied, SDL submits pending draws that
still need a slot before Rift overwrites it. The limit controls reuse and
does not reduce the 32 materials available in a frame.

WebGL and Android upload consecutive shaded batches together, up to 2,048
quads at a time. Texture, material and clip changes still draw in order.
Unshaded geometry returns to SDL. The stream gets fresh storage on wrap
so the host avoids rewriting vertices still in use.

On iOS Simulator, SDL's GPU renderer can reject the simulated Metal device
and OpenGL ES can fall back to software. The simulator build uses the
Metal renderer's public encoder and an IOSurface shared by both views of
each page. This path is confined to the host. Android resource changes
that replace the entire activity restart the application. A normal
rotation or foreground transition keeps the running scene.

Use `--gpu` with `capture` or `record` for an actual offscreen SDL GPU
readback. Unsupported GPU configurations fail explicitly. Check the target
device separately for performance. The [demo checks](../examples/moonwake/README.md#verification)
include GPU readback, live replacement, and browser input tests.
