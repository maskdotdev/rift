# Lantern Ford

Walk the traveller across the ford, follow the wake, then turn back.
Switch between the two skies while the traveller is in the water. Each
sky remembers its own lighting switch. The example starts with lighting
and water on so the first frame shows the complete scene.

```sh
./rift play --project examples/shore
./rift check --project examples/shore
./rift replay --project examples/shore examples/shore/traces/tour.rift
./rift capture out/ford.png --project examples/shore --size 390x844 \
  --trace examples/shore/traces/cross-mid.rift
./rift export web --project examples/shore
python3 - <<'PY'
from pathlib import Path
from tools.lab.standalone import bundle
page = bundle(Path("examples/shore/out/packages/web"))
Path("examples/shore/out/Lantern-Ford.html").write_text(page, encoding="utf-8")
PY
```

Use touch, mouse or gamepad. The number keys follow this order.

| Keys | Action |
| --- | --- |
| 1, 2 | Day or night |
| 3 | Toggle the current sky's lighting |
| 4 | Toggle the water bed, waves, reflections and wake |
| 5 | Switch between full and low detail |
| 6 | Cross, turn back or return |
| 7 | Pause or resume |
| 8 | Hide the controls. Tap anywhere to bring them back. |

Walking requests 60 updates per second. Idle animation requests 24 or
12 at low detail. Pause stops time. Manual steps and recordings use the
time supplied by the caller. These rates describe the interactive host's
policy. Actual presentation depends on the display and device.

## Artwork

The painted bed, solid ground and props come from [the offline baker](../../tools/shore/bake.cpp).
The same integer bank and pier description drives the art and the depth
mask. See [credits](assets/credits.txt) for the traveller, type and licenses.
To rebuild the three art pages from the repository root with SDL3 installed,
run the following commands. The font page comes from the starter project.

```sh
cmake -S . -B out/shore/core -DCMAKE_BUILD_TYPE=Release
cmake --build out/shore/core --target rift
clang++ -std=c++20 -O2 -Iinclude tools/shore/bake.cpp out/shore/core/librift.a \
  $(pkg-config --cflags --libs sdl3) -o out/shore/bake
out/shore/bake examples/shore/assets
```

See [Lighting and water](../../docs/shore.md) for the rendering contract,
cost limits and a repeatable benchmark.
