# Lighting and water

[Lantern Ford](../examples/shore/README.md) is a complete example. Its
terrain painter knows the shape of the river. The runtime receives that
shape as a small grid, plus a few atlas regions and the current time.
All drawing uses ordinary Rift quads. There is no scene copy, offscreen
shadow texture, extra depth buffer or required fragment program.

## Light a scene

1. Build a [lighting::Rig](../include/rift/lighting.hpp) in logical screen
   units. Set the near and far pairs of colours, focus and falloff radius.
   Set the top and bottom separately to keep the canopy sunny and the roots
   cool. A default rig preserves the original tint.
2. Add up to eight lights. Use a stable order. Each light blends toward its
   own colour, weighted by alpha and squared radial falloff. The CPU samples
   once per receiver at its feet. Draw the visible pools once with a white
   radial alpha sprite.
3. Draw soft contacts and flattened silhouettes under their owners. Pass
   the caster sprite to `lighting::cast` and provide the displacement of
   the projected top edge. Direction and length come from the application.
4. Paint each body once. Use `rig.image(..., false)` with an explicit
   base tint for actors that should receive only nearby light. Draw names,
   health bars, controls and other UI in their original colours afterward.

The light model suggests ambient occlusion at contact points. It does
not trace shadows between objects. The two colours on a sprite are
interpolated by the renderer. They add no extra quad. Keep artwork for
adjacent effects on a shared page where possible. A new texture or clip
can start a batch.

## Make the shore belong to the map

At map preparation time, paint the bed into ordinary terrain artwork.
Derive a mask from the same geometry, cutting out piers, roads and solid
ground. Use one byte per cell, zero on land and nonzero in the water.
Call `water::distance` once when the data changes. It checks dimensions
and exact storage length before writing, then makes two linear passes.
The result is distance to land in the chessboard metric, saturated at
255. A field edge does not invent a beach. A tile producer can prepare
an apron from neighbours and retain the central cells.

At draw time, project the north-west grid corner and one cell into logical
units. Use a stable seed for each map patch. The seed, cell and supplied
clock set the glints, stones, moving crests and caustics. A pan at fixed
zoom moves them with the map. `Field` borrows the prepared depth bytes.
Keep those bytes alive while calling the helpers. The published frame
stores only positions, colours, page numbers and UV rectangles.

```cpp
#include <rift/lighting.hpp>
#include <rift/water.hpp>

void draw_swimmer(rift::Ui& ui, rift::water::Field field,
                  rift::water::Brushes art, rift::Rect body,
                  rift::Image sprite, uint64_t time_ms) {
    using namespace rift;
    const Point feet{body.center().x, body.bottom()};
    if (field.wet(feet)) {
        water::reflect(ui, field, body, sprite, time_ms);
        water::waterline(ui, field, art, feet, body.w, time_ms);
    } else {
        lighting::contact(ui, art.glow, feet, body.w, body.h * .24f,
                          rgb(0x122030, 128));
    }
    ui.image(body, sprite);
}
```

Draw `water::paint` once per visible patch before the actors. Set the
spacing in map cells and divide a view-wide budget among the patches.
The example uses a single patch. A large crowd can draw contacts in
one pass and reuse the creature page for a capped reflection pass.
Draw the bodies in the original depth order. Never displace their hit
areas to match a moving reflection.

| Work | Limit per call |
| --- | --- |
| Coverage preparation | 1 to 2,048 cells per side, exactly one byte per cell |
| Surface | At most 768 site probes and 768 emitted quads, both bounded by the supplied budget |
| Low detail | Doubled base spacing, simpler wave marks, no stones, caustics or directional foam |
| Still or zero budget | Zero dynamic probes and quads after input validation |
| Reflection | Up to five broken, reversed strips compressed to 42% of body height |
| Waterline | At most two quads for a soft contact and a rim |
| Wake | Eight curved steps, at most one new step every 100 ms, each fading over 1,280 ms |
| Light pools | At most eight quads per rig |
| Ground contact or cast | One quad each |

The surface budget excludes actors, wakes and lights. Check the remaining
display-list capacity for the **entire** scene. `Stats::limited` reports
coarser sampling or skipped decoration. Invalid resources or geometry
reject the frame, including when the requested effect is offscreen.
A failed light insertion invalidates the rig. Its drawing methods reject
the frame. Do not reuse an invalid rig. See the [frame contract](design.md).

## Movement, motion preferences and idle time

Pass real world positions to `Wake::track`. A step must cover at least
half a world unit. Leaving water, a clock reversal, a long gap or a jump
over 64 units clears the trail. Clear explicitly on a map change or
teleport. Draw with the current projection. Keep history in the model
and never step it during a repeat paint. At reduced motion, keep the bed,
skip surface animation and wakes, and use a constant time for any
remaining details. Dry, static views can sleep.

An interactive SDL project can request a rate with `animation_hz()`.
Zero leaves callbacks uncapped by Rift. Positive rates are clamped to
10–120. The callback clock bounds the actual rate. Input and redraws
run immediately. The host retains fractional time between callbacks and
limits any single advance to 100 ms. Cancellation and pause reset the
accumulator. Deterministic traces and the manual live clock bypass pacing.
An optional `idle_hz()` lets an event-driven desktop client poll for
deadlines while otherwise idle. Polling does not request a draw.

`water::Pressure` reduces detail after eight consecutive work samples
above a caller-supplied budget. It restores detail after 90 consecutive
samples below three quarters of that budget. Lantern Ford measures frame
construction against 4 ms. Wall time between presentations includes sleep
and display changes, so it is unsuitable for this test. A construction
sample cannot detect GPU load, heat or battery use.

## Reproduce

```sh
./rift check --project examples/shore --sanitize
cmake -S . -B out/shore/core -DCMAKE_BUILD_TYPE=Release -DRIFT_TESTS=ON
cmake --build out/shore/core --target rift_shore_bench
out/shore/core/rift_shore_bench > out/shore/ford.csv
```

The [benchmark](../tests/shore/bench.cpp) records three rotations of
six settings at three sizes. Each trial includes 256 warm-up frames
and 8,192 timed frames crossing in both directions. Time covers advance,
scene and UI construction, culling, ordering, batching and publication.
The harness counts C++ allocations and maximum geometry separately.
Rendering, presentation, input devices, loading and the offline bake are
outside the timed interval. See the [measurement notes](evidence/shore/README.md).
