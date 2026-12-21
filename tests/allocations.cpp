#include "allocations.hpp"
#include <cstdlib>
#include <new>

#if defined(RIFT_TEST_THREAD_ALLOCATIONS)
thread_local size_t allocations = 0;
#else
size_t allocations = 0;
#endif
// Count C++ allocation requests, including those in release builds. Tests do
// not use exceptions. Abort on OOM just as a non-throwing target would.
void* operator new(size_t n) {
    ++allocations;
    if (auto* p = std::malloc(n ? n : 1)) {
        return p;
    }
    std::abort();
}
void* operator new[](size_t n) {
    return ::operator new(n);
}
void operator delete(void* p) noexcept {
    std::free(p);
}
void operator delete[](void* p) noexcept {
    std::free(p);
}
void operator delete(void* p, size_t) noexcept {
    std::free(p);
}
void operator delete[](void* p, size_t) noexcept {
    std::free(p);
}
