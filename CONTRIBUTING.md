# Working on Rift

Use the smallest project that can show the change. The [starter](examples/starter)
is a good place to try a control. [The Amber Gate](examples/ruins) exercises
combat and inventory. The [Performance Lab](docs/performance-lab.md) makes
the cost of sorting, scrolling and batching visible.

## Get a clean baseline

The portable library builds offline with CMake 3.22+ and a C++20 compiler.

```sh
cmake -S . -B out/core -DCMAKE_BUILD_TYPE=Release -DRIFT_STRICT=ON
cmake --build out/core --config Release
ctest --test-dir out/core -C Release --output-on-failure
```

With Python 3.12+ and Ninja, `./rift check --core` also installs the SDK
into a temporary prefix and builds separate consumers. Use `./rift doctor`
to check your toolchain before working on a specific host.

## Change one behavior

1. Reproduce the failure with an invariant test or a [short trace](docs/agents.md).
   Keep application rules in the project and platform services in the host.
2. For a new control, give it a stable ID and an accessible label. Exercise
   focus, disabled state and cancelled input. Check both landscape and portrait.
3. Follow [.clang-format](.clang-format) for C++ and the surrounding Python style.
   Keep generated files in `out/`. Commit baked assets with their sources and
   attribution when the project needs them at runtime.
4. Explain the observable change and how to verify it. For a visual change, include
   a capture. For a performance change, include the machine, build, workload,
   sample count, percentiles and memory cost.

## Choose checks for the change

| Area | Local command |
| --- | --- |
| Core frame invariants and SDK | `./rift check --core --sanitize` |
| Desktop host, input, combat and inventory | `./rift check --sanitize` |
| Example or external game | `./rift check --project examples/starter` |
| Live desktop module replacement | `./rift check --live` |
| Lab scenarios, allocation checks and pixel comparisons | `./rift check --project examples/lab --sanitize` |
| Fault simulation | `./rift soak --steps 20000 --seed 104729` |

Read the [frame contract](docs/design.md) before changing a public invariant.
The [verification guide](docs/verification.md) covers browser and mobile tests.
The [CI workflow](.github/workflows/check.yml) checks portable builds, project
replays and native sanitizers. Compare timings on a quiet machine using a Release
build. Shared CI runners enforce correctness and allocation limits.
