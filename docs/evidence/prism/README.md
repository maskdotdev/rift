# Prism rendering cost

[Prism](../../../examples/prism/README.md) draws the sky with three
dynamic lights, an animated lake, a distorted reflection, one of six
sprite effects, the dial, particles and controls. At 1080p the shaders
added **0.117 ms** to median GPU time over matching unshaded draws.
All five layouts used six draws, one render pass and no forced uniform
flushes per frame. Each 600-frame shaded trial issued 1,596 uniform
writes.

## Paired GPU cost

Apple M5 Pro with 48 GiB, macOS 26.7.2, arm64 Release, Apple Clang 21,
SDL 3.4.20, offscreen Metal. Each side warmed up for 60 frames and ran
600 timed frames. The [workload](../../../tests/shaders/bench.cpp) advances
at 60 simulated steps per second, cycles through all six effects and
subjects in 100-frame segments, changes colors and casts five ripples.

| Size on Mac | Unshaded P50 / P95 / P99 ms | Shaded P50 / P95 / P99 ms | Paired P50 increase ms |
| --- | ---: | ---: | ---: |
| 1280 × 720 | 0.195 / 0.199 / 0.470 | 0.309 / 0.321 / 0.579 | 0.114 |
| 1920 × 1080 | 0.176 / 0.370 / 0.582 | 0.293 / 0.618 / 0.843 | 0.117 |
| 2560 × 1440 | 0.247 / 0.587 / 0.692 | 0.427 / 1.027 / 1.144 | 0.180 |
| 1206 × 2622 | 0.212 / 0.617 / 0.798 | 0.340 / 0.998 / 1.268 | 0.128 |
| 2622 × 1206 | 0.194 / 0.506 / 0.660 | 0.314 / 0.820 / 0.860 | 0.120 |

These are medians of [six paired trials per size](gpu.csv). Each pair
used the same target, renderer and pages. Draw order reversed every
frame. The unshaded variant cleared material slots in a copy of the
batches, preserving the vertices, UVs, clips and draw boundaries. Prism's
Original control also hides decorations, so it would change the workload.
The last column takes the median of differences within pairs. Compare
values within a row because host load and GPU clocks varied between runs.

The [Metal timing method](../moonwake/README.md#metal-command-buffers)
used a local instrumented SDL build. The interval between the start and
end of one Metal command buffer includes the clear, geometry, rendering
and a one-pixel copy. It excludes CPU work, queue wait before GPU
execution, resource loading, shader compilation and presentation.
Counters in the CSV are totals over each side's 600 measured frames.

## Stock release benchmark

The following [five runs per size](release.csv) used the regular release
binary with the effects on. Build time is the CPU time for input, model
and display list. Total time includes that work, submission, flush and
the wait for a one-pixel readback. Times are medians of the five trial
percentiles. RSS is the highest process peak reported by
`/usr/bin/time -l` in each group, including the host and driver.

| Size on Mac | Build P50 / P95 / P99 µs | Total P50 / P95 / P99 ms | Peak RSS MiB |
| --- | ---: | ---: | ---: |
| 1280 × 720 | 8.8 / 12.7 / 25.2 | 0.373 / 0.733 / 1.156 | 106.5 |
| 1920 × 1080 | 9.9 / 26.2 / 44.4 | 0.459 / 1.188 / 1.673 | 106.6 |
| 2560 × 1440 | 17.1 / 32.4 / 241.1 | 0.863 / 1.676 / 2.580 | 106.7 |
| 1206 × 2622 | 12.8 / 25.5 / 58.8 | 0.704 / 1.758 / 2.777 | 106.6 |
| 2622 × 1206 | 13.2 / 23.8 / 73.4 | 0.679 / 1.348 / 1.971 | 107.2 |

The two RGBA pages occupy 10,487,712 bytes before driver overhead.
The app including its UI occupies 1,646,672 bytes and the presenter
262,156 bytes on this build. The [allocation test](../../../tests/shaders/prism.cpp)
covers 5,000 model and paint iterations plus layout, input, and reload.
Driver allocations are outside that test.

Across the 15,000 stock samples, six exceeded 8.33 ms and none exceeded
16.67 ms. The benchmark serializes frames. The times exclude loading,
compilation, present, VSync and scanout. Phone dimensions here use the
Mac GPU. Neither these timings nor emulator interaction tests establish
physical phone FPS, power consumption or thermal behavior.

## Reproduce the stock workload

```sh
./rift check --project examples/prism
cmake --build examples/prism/out/native --target rift_prism_bench
examples/prism/out/native/app/rift_prism_bench full 1080p
examples/prism/out/native/app/rift_prism_bench unshaded 1080p
```

Also try `720p`, `1440p`, `portrait` or `landscape`. The command reports
CPU, submission and synchronized elapsed times in microseconds. For
isolated GPU times, use command buffer instrumentation as above.
