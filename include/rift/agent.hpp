#pragma once
#include <rift/ui.hpp>

namespace rift::agent {

// Snapshot is an opt-in pull operation. No serialization work is done on draw.
// Output is a single NUL-terminated JSON object. Empty means failure, including
// insufficient space. No incomplete document is exposed on failure.
inline constexpr size_t snapshot_bytes = 1024 + control_limit * 560;
[[nodiscard]] std::string_view inspect(const Ui& ui, float scale, std::span<char> buffer);

// Default project snapshot. Projects can wrap this in their own versioned state.
struct Snapshot {
    std::array<char, snapshot_bytes> bytes{};
    template <class App> const char* read(const App& app, float scale) {
        const auto json = inspect(app.ui, scale, bytes);
        return json.empty() ? nullptr : json.data();
    }
};

// Why a tap did or did not activate. See docs/api.md#agent-inspection.
enum class Status : uint8_t { activated, busy, missing, disabled, occluded, rejected };
struct Tap {
    Status status;
    Intent action;
};
// Uses the center of the clipped hit area, just as a pointer would. The
// application still owns action execution and the next frame transaction.
[[nodiscard]] Tap tap(Ui& ui, std::string_view name);
} // namespace rift::agent
