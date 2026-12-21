# Build your first game

Build Waystone, a travel game on an island. Click the highlighted words
to play. Choose **Reef** and press **Travel**. A beacon lights up as you
cross the island in 750 ms. Pause **halfway** to inspect the fire.
Press **Rewind** to send both the marker and the flames back in time.

## Rewind a spell

Cast **Fire** at this heading. Stop at **318 ms** to see it hit or
**601 ms** to see the flames rise. Tap another word in this paragraph
to set it on fire. Press **Rewind** to restore the ink.

Try Frost to grow icicles under the letters, Bolt to send sparks between
them, or Void to pull them into an eclipse. Turn the clock or drag the
timeline. Watch the age change in the call to `lib::cast`.

The beacon and the heading use the same spell, Inferno. Give it the same
age and seed and you get the same marks. The reader also passes that age
to a [fragment shader](shaders.md) that reads each letter's shape. That's
how flames can follow the curve of an S and leave a charred edge behind.
This function samples the burst.

```cpp
#include <rift/fx/elemental.hpp>

namespace lib = rift::fx::library;

auto fire(std::span<rift::fx::Mark, lib::full_marks> marks, uint32_t age_ms) {
    auto cue = lib::cast(lib::Kind::inferno, age_ms, 42);
    return lib::elemental::sample(marks, cue);
}
```

The buffer holds up to 1,024 marks. The [FX guide](fx-library.md#render-within-a-fixed-budget)
shows how to draw them. You'll [add the beacon](#light-the-destination)
to the starter once you have the island running.

You need the tools from [Start here](../README.md#start-here). Run every
command from the Rift checkout.

## Create the project

```sh
./rift doctor
./rift new ../waystone --id dev.example.waystone
./rift play --project ../waystone
```

`./rift new` copies the [starter](../examples/starter/app.cpp) into a new
folder and writes your ID into `rift.json`. Choose a destination, then press
Travel. The marker crosses the island in 750 ms.

The project has four parts. [Build a Rift project](project.md) covers each one.

| File | Holds |
| --- | --- |
| `app.cpp` | The game model and one function that draws a frame. |
| `project.hpp` | The `project::App` class the hosts call. |
| `assets/` | The baked texture atlas and its licenses. |
| `traces/` | Scripted players that `./rift check` replays. |

## Draw one frame

`App::render` describes the whole screen every frame. `compose` runs it,
checks every quad and control against fixed limits, and only then publishes
the frame. A frame that fails keeps the previous one on screen and returns
the error. See [compose](api.md#compose) and the [failure model](design.md#failure-model).

The destination list draws only the rows that fit:

<!-- from: examples/starter/app.cpp -->
```cpp
visible_cells(ui, grid, [&](GridCell c) {
    const auto& stop = stops[c.index];
    widgets::button(ui, atlas::body, c.box, stop.id, stop.name, {}, !remaining,
                    c.index == selected, Role::item);
});
```

Each button has a stable ID such as `waypoint.6` and a label that says what
it does, such as Reef. Traces and agents use the ID. The browser exposes the
label to screen readers. Keep IDs unique and stable, and check the
[accessibility guide](accessibility.md) for platform support.

The Travel button is disabled while the marker moves or when you are already
at the selected stop:

<!-- from: examples/starter/app.cpp -->
```cpp
widgets::button(ui, atlas::body, travel, "travel", title, style,
                !remaining && origin != selected);
```

## Respond to the player

A tap, Enter and the controller's south button all reach the same function.
It receives the ID of the activated control:

<!-- from: examples/starter/app.cpp -->
```cpp
void App::intent(Name key) {
    if (remaining) {
        return;
    }
    if (key.view() == "travel" && origin != selected) {
        remaining = duration;
    }
    for (uint32_t i = 0; i < std::size(stops); ++i) {
        if (key.view() == stops[i].id) {
            selected = i;
        }
    }
}
```

Time is an input too. The host calls `advance` with elapsed milliseconds,
and tests pass exact values instead of waiting:

<!-- from: examples/starter/app.cpp -->
```cpp
void App::advance(uint32_t ms) {
    if (!remaining) {
        return;
    }
    remaining -= std::min(remaining, ms);
    if (!remaining) {
        origin = selected;
    }
}
```

## Light the destination

Add the fire from the [playable map](#build-your-first-game) to your game.
The map uses one clock for the journey and the beacon. Halfway through
a 750 ms trip, the marker has traveled for 375 ms. Inferno lasts 1380 ms,
so its halfway frame is 690 ms. Shorten the trip and the spell speeds up
with it.

Save this as `beacon.hpp` beside `app.cpp`. This is the function that
draws the fire in the guide.

<!-- from: site/reader/beacon.hpp -->
```cpp
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <rift/fx/draw.hpp>
#include <rift/fx/elemental.hpp>

namespace waystone {
inline void beacon(rift::Ui& ui, rift::Point target, float t, float scale) {
    namespace lib = rift::fx::library;
    constexpr auto fire = lib::Kind::inferno;
    constexpr auto end = lib::lookup(fire)->time.end_ms;
    std::array<rift::fx::Mark, lib::full_marks> marks;
    const auto cue = lib::cast(fire, uint32_t(t * end), 42);
    const auto frame = lib::elemental::sample(marks, cue);
    const int px = std::max(1, int(std::round(scale * .75f)));
    rift::fx::draw(ui, frame.marks, {target, px, scale});
}
} // namespace waystone
```

Add `#include "beacon.hpp"` at the top of `app.cpp`. Inside `App::render`,
add these lines just after the call to `island`. The variable `b` holds the
destination tile. The same projection as the island puts the fire on it.

<!-- snippet: waystone -->
```cpp
if (remaining) {
    const Isometric tiles{{map.x, map.y - 79}, 52, 26};
    waystone::beacon(ui, tiles.project(b), t, v.scale);
}
```

Run `./rift play --project ../waystone` again and travel to Reef.
The beacon burns out on arrival. The guide's Rewind control runs the
same calculation with decreasing values of `t`.

## Script a player

A trace plays the game through the same input path as a person and checks
the published controls after each step. The starter ships this one:

<!-- from: examples/starter/traces/tutorial.rift -->
```
# docs/tutorial.md walks through this trace. Waystone opens at Grove with
# Harbor selected, so Travel is ready.
expect selected waypoint.1
expect enabled travel
tap waypoint.6
expect selected waypoint.6
tap travel
# The journey takes 750 ms of model time. Nothing can be chosen on the way.
expect disabled waypoint.1
wait 749
expect disabled waypoint.1
wait 1
expect enabled waypoint.1
expect disabled travel
# Travel is disabled on arrival, so focus falls back to the first
# destination. The keyboard reaches the same controls as the pointer.
expect focus waypoint.1
key next
expect focus waypoint.2
key accept
expect selected waypoint.2
expect enabled travel
# Rows below the fold exist only once they scroll into view.
expect absent waypoint.9
wheel waypoint.2 1
expect visible waypoint.9
```

Replay it, read the final state as JSON and render the same moment to a PNG:

```sh
./rift replay --project ../waystone ../waystone/traces/tutorial.rift
./rift inspect --project ../waystone --trace ../waystone/traces/tutorial.rift
./rift capture --project ../waystone --trace ../waystone/traces/tutorial.rift out/waystone.png
```

![Waystone after the trace: the marker stands at Reef, Summit is selected and the list has scrolled one row](evidence/tutorial/waystone.webp)

The [trace grammar](agents.md#trace-grammar) lists every step.

## Change a rule while it runs

Start the development host. It rebuilds the game when you save and keeps
the selection, the journey and the scroll position:

```sh
./rift dev --project ../waystone
```

Make travel faster. In `app.cpp`, change this line from 750 to 400 and save:

<!-- from: examples/starter/app.cpp -->
```cpp
constexpr uint32_t duration = 750;
```

Try the change in the guide. Set the duration to 400 and press **Run check**.
The trace waits too long. Change `wait 749` to `wait 399`, then run it again.

The next journey takes 400 ms. `App::save` and `App::restore` carry the
state across the rebuild, and `restore` rejects values the new code cannot
accept. See the [state contract](hot-reload.md#state-contract).

## Check before you share

```sh
./rift check --project ../waystone
```

This builds the project, runs the invariant tests and replays every trace in
`traces/`. Each trace is its own test. After the change above,
`trace_tutorial` fails at the step that expected the marker to still be moving:

```
/path/to/waystone/traces/tutorial.rift:11: rejected step 'expect disabled waypoint.1' (focus waypoint.1)
```

The trace still describes the old rule. Change `wait 749` to `wait 399` and
run the check again. It passes, and the trace now records the new rule.

## Next steps

* Add shortcuts, focus rules and a virtual inventory with [Build a Rift project](project.md).
* Drive a running game from a script or an agent with [Agent commands](agents.md).
* Run the same project in a browser, on iOS Simulator or on Android with [Build targets](targets.md).
* Look up each type and limit in the [API reference](api.md).
