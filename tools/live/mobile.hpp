#pragma once
// Simulator builds use a private data container selected by local developer tools.
// Exports do not compile this file.
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(SDL_PLATFORM_IOS)
#include <TargetConditionals.h>
#if !TARGET_OS_SIMULATOR
#error Rift native live development does not run on iOS devices.
#endif
#endif

namespace rift::live {
template <size_t capacity> bool session_root(char (&out)[capacity]) {
#if defined(__ANDROID__)
    const char* home = SDL_GetAndroidInternalStoragePath();
    constexpr auto subdir = "";
#else
    const char* home = std::getenv("HOME");
    constexpr auto subdir = "/Library/Caches";
#endif
    if (!home || *home != '/') {
        return SDL_SetError("Cannot open the development container");
    }
    const int size = std::snprintf(out, capacity, "%s%s/rift-session", home, subdir);
    if (size < 0 || size_t(size) >= capacity) {
        return SDL_SetError("Long development path");
    }
    auto* file = std::fopen(out, "rb");
    if (!file) {
        return SDL_SetError("Launch with the Rift development command");
    }
    char session[64]{};
    const auto n = std::fread(session, 1, sizeof session, file);
    std::fclose(file);
    if (n <= 4 || n == sizeof session || std::strncmp(session, "run-", 4) != 0 ||
        std::strspn(session + 4, "abcdefghijklmnopqrstuvwxyz0123456789_") != n - 4) {
        return SDL_SetError("Bad Rift development session");
    }
    const int count = std::snprintf(out, capacity, "%s%s/%s/", home, subdir, session);
    return (count > 0 && size_t(count) < capacity) || SDL_SetError("Long development directory");
}
} // namespace rift::live
