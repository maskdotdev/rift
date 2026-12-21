#pragma once
#include <cstddef>
// GPU benchmarks can run inside a process with unrelated driver workers.
// Opt in across the target so only the frame thread contributes to its count.
#if defined(RIFT_TEST_THREAD_ALLOCATIONS)
extern thread_local std::size_t allocations;
#else
extern std::size_t allocations;
#endif
