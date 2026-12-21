# Lantern Ford frame construction

The [crossing benchmark](../../../tests/shore/bench.cpp) built 442,368 timed
frames. In the 390 × 844 view, enabling day lighting and water added
5.96 µs to median trial p95. Low detail reduced that difference to 1.08 µs.
All 54 trials stayed at three batches and made zero calls to the tracked
C++ allocation operators during the loop.

## Results

Times are in microseconds. Each percentile is the median of three trials.
Quads and batches are whole-frame maxima. Probes and surface quads count
only the animated water surface. Contacts, reflections, the wake and the
interface are included in the whole-frame numbers.

| Pixels | Mode | p50 | p95 | p99 | Quads | Batches | Probes | Surface quads |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 390 × 844 | Original | 1.83 | 1.92 | 2.21 | 152 | 3 | 0 | 0 |
| 390 × 844 | Lighting | 2.38 | 2.50 | 2.63 | 194 | 3 | 0 | 0 |
| 390 × 844 | Water | 6.63 | 7.38 | 8.00 | 461 | 3 | 228 | 283 |
| 390 × 844 | Day | 7.13 | 7.88 | 8.54 | 493 | 3 | 228 | 283 |
| 390 × 844 | Night | 7.92 | 8.67 | 9.79 | 489 | 3 | 228 | 283 |
| 390 × 844 | Low | 2.83 | 3.00 | 3.17 | 208 | 3 | 80 | 42 |
| 1280 × 720 | Original | 3.08 | 3.17 | 3.21 | 322 | 3 | 0 | 0 |
| 1280 × 720 | Lighting | 4.63 | 4.75 | 4.83 | 454 | 3 | 0 | 0 |
| 1280 × 720 | Water | 9.33 | 9.63 | 10.17 | 676 | 3 | 589 | 311 |
| 1280 × 720 | Day | 10.92 | 11.21 | 11.42 | 806 | 3 | 589 | 311 |
| 1280 × 720 | Night | 12.42 | 12.75 | 14.71 | 806 | 3 | 589 | 311 |
| 1280 × 720 | Low | 4.67 | 4.79 | 4.88 | 427 | 3 | 160 | 44 |
| 1170 × 2532 | Original | 1.83 | 1.92 | 2.04 | 152 | 3 | 0 | 0 |
| 1170 × 2532 | Lighting | 2.38 | 2.50 | 2.63 | 194 | 3 | 0 | 0 |
| 1170 × 2532 | Water | 6.63 | 7.46 | 8.58 | 461 | 3 | 228 | 283 |
| 1170 × 2532 | Day | 7.13 | 7.92 | 8.88 | 493 | 3 | 228 | 283 |
| 1170 × 2532 | Night | 7.88 | 8.63 | 9.29 | 489 | 3 | 228 | 283 |
| 1170 × 2532 | Low | 2.79 | 3.00 | 3.21 | 208 | 3 | 80 | 42 |

The two portraits share a logical viewport. Pixel count still matters to
the renderer. Day and Night enable both effects. Low uses the daytime
scene with reduced detail. The longest sample was 76.833 µs in the wide
night scene. The [raw trials](ford.csv) include tail times and wet frames.

## Conditions

- Apple M5 Pro, 48 GiB unified memory, macOS 26.7.2, Apple Clang 21.0.0,
  CMake 3.31.3, native arm64 Release with `-O3 -DNDEBUG`, SDL disabled.
- Each trial starts with a fresh example, warms up for 256 frames, then
  times 8,192 frames crossing both ways. The clock advances by 16, 17,
  17 ms in sequence. Each trial covers 5,508 wet frames. Mode order
  rotates by two on each pass. Percentiles use nearest rank.
- Timing includes model advance, projection, scene and UI construction,
  culling, ordering, batching and frame publication. It excludes the
  command to turn around, app creation, mask generation, asset loading,
  input, rendering, GPU work, presentation and sleep.
- The sample app occupies 1,884,192 bytes, including 1,638,152 for
  `Ui`, 245,760 for the prepared grid and 232 for the wake. These are
  object sizes. The allocation counter observes ordinary `new` and
  `new[]` including warm-up. It does not measure RSS or driver memory.

For build commands see [Lighting and water](../../shore.md#reproduce).
This measures one example on one desktop CPU. Check pacing, heat and power
with the actual game on the intended devices before choosing defaults.
