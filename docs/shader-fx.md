# Shader effects

Use `<rift/shader_fx.hpp>` to light a scene, distort a lake, or apply a
sprite effect. [Prism](../examples/prism/README.md) is a complete example
with redistributable art. It runs from a clean checkout.

The library is an optional C++20 header. It builds ordinary
[fragment programs and materials](shaders.md). A project chooses which
programs to compile, which materials to bind this frame, and exactly which
quads to shade. There is no clock, texture loader, new render pass or
persistent scene state in the library.

## Start with a hit flash and an outline

Choose your programs in the project header. Add the static `shaders`
member to your existing `App`.

```cpp
#include <rift/shader_fx.hpp>

namespace fx = rift::shader_fx;
using Kit = fx::Library<fx::Flash, fx::Outline, fx::Water>;

struct App {
    static constexpr auto shaders = Kit::programs;
    rift::Ui ui;
    // The rest of your project goes here.
};
```

During paint, bind once and select a slot for each group of draws.
Here the first slot uses the second program. Passing `hero.uv` keeps
the outline inside that sprite's atlas cell.

<!-- snippet: effects -->
```cpp
void paint(rift::Ui& ui, rift::Image hero, rift::Image enemy, float hit) {
    Kit::bind(ui, fx::Outline{hero.uv, rift::rgb(0x75eaff), 2},
                  fx::Flash{rift::rgb(0xffdf92), hit});
    {
        rift::MaterialScope selected(ui, 1);
        ui.image({40, 100, 96, 96}, hero);
    }
    {
        rift::MaterialScope struck(ui, 2);
        ui.image({196, 100, 96, 96}, enemy);
    }
}
```

Drive `hit` from 1 to 0 as damage feedback fades. Reuse a slot for every
sprite with the same parameters. Consecutive quads with a common page,
clip and material still batch. A `MaterialScope` restores the previous
selection. `ui.use_material(0)` returns to ordinary drawing.

## Choose effects at run time

Build a bounded table when optional effects change the number of slots.
The scene below shares a ripple between a lake and a reflected sprite.
The reflection is a second, flipped draw of the source image. Neither draw
needs a copy of the framebuffer.

<!-- snippet: effects -->
```cpp
void pool(rift::Ui& ui, rift::Image lake, rift::Image hero,
          uint32_t now_ms, uint32_t age_ms, bool reflect) {
    const fx::Ripple contact{{160, 220}, 115, age_ms};
    Kit::Table<2> table;
    const auto waves = table.add(fx::Water{
        .tile = lake.uv, .time_ms = now_ms, .ripple = contact});
    const auto mirror = reflect ? table.add(fx::Water{
        .tile = hero.uv, .time_ms = now_ms, .strength = .7f,
        .glint = rift::rgb(0, 0), .ripple = contact}) : uint16_t{0};
    table.bind(ui);
    {
        rift::MaterialScope water(ui, waves);
        ui.image({0, 180, 320, 120}, lake);
    }
    if (mirror) {
        rift::MaterialScope reflection(ui, mirror);
        ui.sprite({112, 192, 96, 42}, hero, {.flip_y = true},
                  rift::rgb(0xc0dbff, 105));
    }
}
```

- Each call to `add` reserves a new one-based slot. Keep that slot if
  several draws share the effect. A table with no entries binds nothing.
  Overflow returns zero and makes `bind` reject the frame.
- Call either `Kit::bind` or `table.bind` once for the whole shaded frame.
  The UI copies the active entries. A table is local to one paint.
- There are at most 16 distinct program slots, 32 material slots and
  eight `vec4` parameters per material. A library lists each type once.
  Using an unlisted type fails at compile time.
- Invalid settings or a bad shader index reject the candidate with
  `Error::material`. The last complete frame stays available and active
  pointer capture is cancelled. This includes nonfinite floats.
- For existing material tables, use `Kit::material(effect)`. If the host
  already defines the program order, use `fx::Flash::program` and
  `flash.material(program_id)`. A project type can join `Library` by
  providing the same static `FragmentShader program` and a
  `Material material(uint16_t id) const` function. `Kit::index<T>()`
  returns the program ID, independent of frame slots.

## Effects and cost

Colors are straight-alpha. All effects honor the vertex tint. The last
column is the maximum number of texture samples per shaded pixel.
It excludes arithmetic and blending.

| Effect | Settings and behavior | Reads |
| --- | --- | ---: |
| `Lighting` | Ambient color and up to three `rift::lighting::Light` values in logical screen units. Ambient alpha mixes from white. A light's alpha scales its intensity. A zero radius disables it. | 1 |
| `Water` | Animated flow, glint color, optional expanding `Ripple` and optional opaque `cover`. Strength 0–1. | 1 |
| `Aura` | Animated colored sheen and two-texel rim. Strength 0–1. | 5 |
| `Outline` | Exterior rim from four adjacent samples. Width 0–16 source texels. A width of zero preserves the sprite. | 5 |
| `Shine` | Diagonal band. Progress 0–1 moves from outside the left edge to beyond the right. Width 0.001–1 in tile units. | 1 |
| `Flash` | Mix toward the flash color. Amount 0–1, modulated by color alpha. | 1 |
| `Dissolve` | Stable noise and a colored edge. Progress 0 is intact and 1 is invisible. Use 1–256 noise cells. | 1 |
| `Duotone` | Map luminance between shadow and highlight colors. Amount 0–1, modulated by the interpolated color alpha. | 1 |

`time_ms` for water and aura is an injected unsigned clock. Their motion
loops every 12,000 ms. Time-only sine and cosine offsets are calculated
once per material. For a ripple, pass a positive radius in logical units
and set `age_ms` to 0 on contact. It expands and fades over 1,800 ms.
The default age and any later age disable the ripple. Light positions,
radii and ripple centers must fit Rift's coordinate range.

**Atlas sampling.** For water, aura, outline, shine and dissolve, pass
the full normalized source rectangle in `tile`. The default is the whole
page. A tile needs positive dimensions and must fit within the page.
Offset reads clamp to the first and last texel centers. Give outlines
and auras transparent padding inside the tile. The shader cannot draw
outside the quad. Lighting, flash and duotone use the original UV and
can be shared across tiles and pages. Use normal atlas gutters for
linear filtering on those draws.

**Fill cost.** Draw only the part of a surface that can be seen. Prism
ends its lake at the opaque dock. If geometry has to extend underneath a
panel, set `Water::cover` to a logical rectangle fully hidden by a later
opaque draw. The shader skips its inner pixels. Exclude translucent
borders, rounded corners and gaps. Empty rectangles disable the shortcut.

**Portability.** The [backend table](shaders.md#backends-and-verification)
covers Metal, Vulkan, GLES and WebGL 2. Software draws the original
geometry without fragment effects. Use `./rift capture --gpu` for a
visual check. A successful headless replay verifies input and the material
list, while GPU tests verify sampled pixels. The same program can serve
different sprites and pages. Each draw selects a single program.
