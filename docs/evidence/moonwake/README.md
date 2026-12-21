# Moonwake performance

On an Apple M5 Pro at 1920 × 1080, the shaded scene took **0.94 ms**
at the median. Drawing the same geometry without custom shaders took
**0.36 ms**. The **0.58 ms** difference includes material validation,
program changes, GPU work and driver waits. It amounts to about 3.5% of
a 16.67 ms frame budget.

## Native Metal

Times are in milliseconds. Each percentile is the median of five trials.
Maximum time and peak resident memory are the highest values across all
five. Each trial ran in a fresh process. See [all 75 trials](metal.csv).

| Size | Mode | P50 | P95 | P99 | Max | Peak RSS (MiB) |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 720p | full | 0.94 | 1.70 | 1.98 | 2.57 | 118.5 |
| 720p | unshaded | 0.32 | 0.54 | 0.59 | 1.14 | 117.7 |
| 720p | original | 0.28 | 0.47 | 0.54 | 1.24 | 117.8 |
| 720p | still | 0.97 | 1.04 | 1.32 | 1.51 | 119.2 |
| 720p | unlit | 1.18 | 1.29 | 1.58 | 1.92 | 118.2 |
| 1080p | full | 0.94 | 1.41 | 1.68 | 2.77 | 118.6 |
| 1080p | unshaded | 0.36 | 0.77 | 0.80 | 1.26 | 117.4 |
| 1080p | original | 0.32 | 0.55 | 0.66 | 1.03 | 117.5 |
| 1080p | still | 0.85 | 1.56 | 1.71 | 2.16 | 118.2 |
| 1080p | unlit | 0.94 | 1.13 | 1.82 | 2.29 | 118.2 |
| 1440p | full | 1.23 | 1.94 | 2.36 | 4.77 | 118.5 |
| 1440p | unshaded | 0.43 | 0.64 | 0.70 | 1.28 | 117.7 |
| 1440p | original | 0.43 | 0.92 | 0.99 | 1.37 | 117.5 |
| 1440p | still | 1.19 | 1.66 | 2.32 | 2.78 | 118.3 |
| 1440p | unlit | 1.36 | 2.23 | 2.86 | 3.46 | 118.1 |

The full scene averaged 583 quads and 34 draw calls per frame. The
`unshaded` diagnostic uses identical geometry, order, textures and batches,
with all materials bypassed. The `original` control also removes reflected
sprites, particles and glows, leaving 354 quads and 22 draws. The `still`
and `unlit` modes turn off water motion and lighting respectively. Small
differences between individual switches vary across runs. For example,
full 720p trial medians ranged from 0.93 to 1.90 ms.

At 1080p, model updates and display list construction took 6.54 µs at
P50, 8.71 µs at P95 and 11.04 µs at P99. A separate 5,000-step
[model test](../../../tests/shaders/moonwake.cpp) counted zero calls to
ordinary C++ `new` and `new[]`. The application object occupied 1,646,672
bytes and the SDL presenter 311,308 bytes. The 16 source pages total
17.9 MiB as RGBA8 before any driver overhead. RSS includes startup and
other process memory. GPU allocations were not measured separately.

## Offline browser

Headless Chrome 159.0.8154.108 used WebGL 2 via ANGLE Metal on the same
M5 Pro. The page loaded from disk with networking disabled. Each run
observed 300 intervals between distinct display list revisions after 60
warmup frames. At 1080p an explicit SDL callback rate used a timer and
produced 43.9 updates/s. Letting SDL use `requestAnimationFrame` raised
that to 60.0 updates/s. The P99 interval fell from 33.4 to 16.8 ms.
The final full and original modes both reached 60.0 updates/s at all
three sizes. The [browser runs](web.csv) include the original timer,
the scheduling change by itself and the final build.

This measures browser scheduling and inspection at a 60 Hz refresh
cadence. It cannot establish GPU execution time or physical display rate.

## Method and limits

- Apple M5 Pro, 48 GiB unified memory, macOS 26.7.2, arm64 Release,
  Apple Clang 21.0.0 and SDL 3.4.20. Peak process RSS came from macOS
  `/usr/bin/time -l`.
- The [native benchmark](../../../tests/shaders/bench.cpp) advances an
  injected 60 Hz clock, changes companions and effects and casts five
  times in the measured sequence. It discards 60 warmup frames and
  measures 600 frames per trial. Mode and resolution order rotate.
- Native timing includes model and display list construction, offscreen
  submission, a flush and a synchronous one-pixel readback. It excludes
  initial loading, shader compilation, the diagnostic batch copy,
  presentation, VSync and display scanout. Flush time can include driver
  waits. The synchronized readback limits pipelining.
- These results describe this demo and host. They do not measure the
  production Fractara client, sustained battery use or phone performance.

See [Moonwake verification](../../../examples/moonwake/README.md#verification)
for native and browser commands.
